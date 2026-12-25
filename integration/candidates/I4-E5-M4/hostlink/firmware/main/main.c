// I4-E5 r18 image hostlink-0.4.0 (host links + vehicle link). NOT a release; not hardware-verified.
// Two independent host links into one UI/API: USB CDC-NCM on J1 through the U13 isolator (link B) and Wi-Fi SoftAP (link A).
// The vehicle side boots in the hardware-default safe state and stays there until a PAIRED client starts a session that
// the supervisor (core/vl_session.c, firmware vehicle.c) accepts for the detected adapter and this unit's acceptance
// level. lwIP forwarding/NAT stay compiled out: the vehicle Ethernet bridge is layer 2 (core/vl_bridge.c), not routing.
// Debug console stays on USB Serial/JTAG (TP8/TP9 pogo pins), which is NOT the J1 product USB-C.
#include "board.h"
#include "hostlink.h"
#include "vl_core.h"
#include "vl_policy.h"
#include "vl_vehicle.h"
#include "esp_sleep.h"
#include "esp_wifi.h"
#include "bootloader_random.h"
#include "driver/gpio.h"
#include "esp_adc/adc_cali.h"
#include "esp_adc/adc_cali_scheme.h"
#include "esp_adc/adc_oneshot.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_random.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "sdkconfig.h"
#include <fcntl.h>
#include <string.h>
#include <unistd.h>

#if !CONFIG_IDF_TARGET_ESP32S31
#error I4-E5 uses ESP32-S31 only
#endif
#if CONFIG_LWIP_IP_FORWARD || CONFIG_LWIP_IPV4_NAPT
#error Host links must not forward to any other interface in this build
#endif
#ifndef VL_BUILD_ID
#define VL_BUILD_ID "unknown"
#endif

static const char *TAG = "vci";
hl_state g_hl;
vl_ctx g_core;
SemaphoreHandle_t g_core_lock;
nvs_handle_t g_vcid;
static char s_dev[16];
static const char *const s_hosts[] = {USB_IP, AP_IP, NULL};
static adc_oneshot_unit_handle_t s_adc;
static adc_cali_handle_t s_cali;

// ---------- vehicle side safe state at boot (the supervisor owns these pins afterwards, vehicle.c) ----------
static const struct { int pin, level; } SAFE[] = {
    {PIN_INHIBIT, 1}, {PIN_K_BLOCK, 1}, {PIN_STB_A, 1}, {PIN_STB_B, 1}, {PIN_PHY_RESET_N, 0}, {PIN_WD_KICK, 0}, {PIN_ACT_EN, 0}};
static vl_pwr_out s_pwr = {true, VL_WIFI_DBM_USB, "boot"};
extern vl_veh g_veh;

static void safe_state(void) {
    for (size_t i = 0; i < sizeof SAFE / sizeof SAFE[0]; i++) {
        ESP_ERROR_CHECK(gpio_set_level(SAFE[i].pin, SAFE[i].level)); // level first, then enable the driver
        ESP_ERROR_CHECK(gpio_set_direction(SAFE[i].pin, GPIO_MODE_INPUT_OUTPUT));
    }
}
static bool safe_readback(void) {
    for (size_t i = 0; i < sizeof SAFE / sizeof SAFE[0]; i++)
        if (gpio_get_level(SAFE[i].pin) != SAFE[i].level) return false;
    return true;
}

// ---------- vl_core platform ----------
static uint64_t now_ms(void *c) { (void)c; return (uint64_t)(esp_timer_get_time() / 1000); }
static void rnd(void *c, uint8_t *o, size_t n) { (void)c; esp_fill_random(o, n); }
static bool save(void *c, const vl_store *s) {
    (void)c;
    return nvs_set_blob(g_vcid, "store", s, sizeof *s) == ESP_OK && nvs_commit(g_vcid) == ESP_OK;
}
static void live(void *c, vl_live *L) {
    (void)c;
    L->usb_vbus = g_hl.vbus;
    L->usb_vbus_mv = 0;            // E5: no VBUS measurement across the barrier; presence comes from V1OK
    L->usb_mounted = g_hl.mounted;
    L->usb_net_up = g_hl.net_up;
    L->wifi_ap_up = g_hl.ap_up;
    L->wifi_clients = g_hl.ap_clients;
    L->wifi_ssid = g_hl.ssid;
    L->prot_mv = g_hl.prot_mv;
    bool car = g_hl.pwr_car;        // E5: TPS2121 ST, high while CAR5 powers the board
    L->power_source = car && g_hl.vbus ? "both (vehicle priority)" : car ? "vehicle" : g_hl.vbus ? "usb (isolated)" : "unknown";
    L->boot_count = g_hl.boot_count;
    L->vehicle_isolated = g_hl.vehicle_isolated;
    L->power_policy = s_pwr.reason;
    L->softap_allowed = s_pwr.softap_allowed;
    L->wifi_max_dbm = s_pwr.wifi_max_dbm < CONFIG_ESP_PHY_MAX_WIFI_TX_POWER ? s_pwr.wifi_max_dbm : CONFIG_ESP_PHY_MAX_WIFI_TX_POWER;
    L->pin8_mv = (int)g_veh.s.pin8_mv;            // called with g_core_lock held (vl_handle)
    L->act_state = vl_act_state_name(g_veh.act.st);
    L->act_fault = vl_act_fault_name(g_veh.act.fault);
}

unsigned adc_mv(int ch) {
    int raw = 0, mv = 0;
    if (adc_oneshot_read(s_adc, (adc_channel_t)ch, &raw) != ESP_OK) return 0;
    if (s_cali && adc_cali_raw_to_voltage(s_cali, raw, &mv) == ESP_OK) return (unsigned)mv;
    return (unsigned)(raw * 3100 / 4095); // uncalibrated fallback, flagged in the log
}

static void adc_start(void) {
    const adc_oneshot_unit_init_cfg_t u = {.unit_id = ADC_UNIT_1};
    const adc_oneshot_chan_cfg_t ch = {.bitwidth = ADC_BITWIDTH_DEFAULT, .atten = ADC_ATTEN_DB_12};
    ESP_ERROR_CHECK(adc_oneshot_new_unit(&u, &s_adc));
    const int used[] = {ADC_CH_PROT, ADC_CH_ID, ADC_CH_ACT};
    for (int i = 0; i < 3; i++) ESP_ERROR_CHECK(adc_oneshot_config_channel(s_adc, (adc_channel_t)used[i], &ch));
    const adc_cali_line_fitting_config_t cc = {.unit_id = ADC_UNIT_1, .atten = ADC_ATTEN_DB_12, .bitwidth = ADC_BITWIDTH_DEFAULT};
    if (adc_cali_create_scheme_line_fitting(&cc, &s_cali) != ESP_OK) {
        s_cali = NULL;
        ESP_LOGW(TAG, "ADC calibration unavailable: PROT/ID/pin-8 values are uncalibrated estimates");
    }
}

// ---------- identity (vcid partition: PIN, salt, pairings, Wi-Fi passphrase) ----------
static bool identity(char *psk, size_t cap) {
    static vl_store st;
    size_t n = sizeof st;
    bool have = nvs_get_blob(g_vcid, "store", &st, &n) == ESP_OK && n == sizeof st;
    uint8_t mac[6];
    ESP_ERROR_CHECK(esp_read_mac(mac, ESP_MAC_BASE));
    snprintf(s_dev, sizeof s_dev, "VCI-%02X%02X%02X", mac[3], mac[4], mac[5]);
    static const vl_platform P = {now_ms, rnd, save, live, NULL, s_dev, FW_VERSION, VL_BUILD_ID, PCB_SHA, s_hosts};
    bool fresh = vl_init(&g_core, &P, have ? &st : NULL);
    size_t pl = cap;
    if (nvs_get_str(g_vcid, "psk", psk, &pl) != ESP_OK || strlen(psk) != 16) {
        static const char A[] = "abcdefghjkmnpqrstuvwxyz23456789"; // 31 symbols, no 0/1/i/l/o
        for (int i = 0; i < 16;) {
            uint8_t b;
            esp_fill_random(&b, 1);
            if (b < 248) psk[i++] = A[b % 31];
        }
        psk[16] = 0;
        ESP_ERROR_CHECK(nvs_set_str(g_vcid, "psk", psk));
        ESP_ERROR_CHECK(nvs_commit(g_vcid));
        fresh = true;
    }
    return fresh;
}

static void monitor(void *arg) {
    (void)arg;
    int up = 0, down = 0;
    bool present = false;
    char line[32];
    size_t ln = 0;
    fcntl(STDIN_FILENO, F_SETFL, fcntl(STDIN_FILENO, F_GETFL, 0) | O_NONBLOCK); // never stall host-presence monitoring
    bool ap_wanted = true;
    for (unsigned tick = 0;; tick++) {
        // E5: V1OK is a 3.3 V logic output of U13 (side 2). 3 x 20 ms high = attach, 2 x 20 ms low = detach.
        bool v1 = gpio_get_level(PIN_V1OK);
        g_hl.pwr_car = gpio_get_level(PIN_PWR_ST);
        if (!present) { up = v1 ? up + 1 : 0; down = 0; }
        else { down = v1 ? 0 : down + 1; up = 0; }
        if (!present && up >= 3) { present = true; g_hl.vbus = true; usb_ncm_vbus(true); }
        if (present && down >= 2) { present = false; g_hl.vbus = false; usb_ncm_vbus(false); }
        // r15 supply policy (core/vl_policy.h): a configured USB link turns the SoftAP off, whatever the source
        // supply policy (core/vl_policy.h): a configured USB link turns the SoftAP off; vehicle PHY active caps Wi-Fi TX
        s_pwr = vl_power_policy((vl_pwr_in){g_hl.vbus, g_hl.mounted, g_hl.pwr_car, g_hl.phy_active});
        if (s_pwr.softap_allowed != ap_wanted) { ap_wanted = s_pwr.softap_allowed; wifi_ap_set(ap_wanted); }
        static int dbm = 15;
        if (ap_wanted && s_pwr.wifi_max_dbm != dbm) { dbm = s_pwr.wifi_max_dbm; esp_wifi_set_max_tx_power((int8_t)((dbm < 15 ? dbm : 15) * 4)); }
        (void)tick;
        // Debug console (TP8/TP9 only): "revoke-all", "bench on", "accept <0|1|2> <device-id>", "status".
        uint8_t c;
        while (read(STDIN_FILENO, &c, 1) == 1) {
            if (c == '\n' || c == '\r') {
                line[ln] = 0;
                if (!strcmp(line, "revoke-all")) {
                    xSemaphoreTake(g_core_lock, portMAX_DELAY);
                    vl_revoke_all(&g_core);
                    xSemaphoreGive(g_core_lock);
                    ESP_LOGW(TAG, "all pairings revoked from debug console");
                } else vehicle_console(line);
                ln = 0;
            } else if (ln + 1 < sizeof line) line[ln++] = (char)c;
        }
        vTaskDelay(pdMS_TO_TICKS(20));
    }
}

// Timer wake from deep sleep: decide in ~100 ms, without radio, whether to stay up (USB host or alternator running).
static void timer_wake_probe(void) {
    uint32_t c = esp_sleep_get_wakeup_causes();
    if (!(c & (1u << ESP_SLEEP_WAKEUP_TIMER)) || (c & (1u << ESP_SLEEP_WAKEUP_EXT1))) return;
    adc_start();
    gpio_set_direction(PIN_V1OK, GPIO_MODE_INPUT);
    unsigned prot = adc_mv(ADC_CH_PROT) * DIV_PROT_NUM / DIV_PROT_DEN;
    if (gpio_get_level(PIN_V1OK) || prot >= VL_SLEEP_CHARGING_MV) { ESP_LOGI(TAG, "timer wake: staying up (usb=%d prot=%u mV)", gpio_get_level(PIN_V1OK), prot); return; }
    esp_sleep_enable_ext1_wakeup_io((1ULL << PIN_TWAI0_RX) | (1ULL << PIN_TWAI1_RX), ESP_EXT1_WAKEUP_ANY_LOW);
    esp_sleep_enable_timer_wakeup((uint64_t)VL_SLEEP_TIMER_S * 1000000ULL);
    esp_deep_sleep_start();
}

void app_main(void) {
    safe_state();
    g_hl.vehicle_isolated = safe_readback();
    timer_wake_probe();
    ESP_LOGI(TAG, "%s " FW_VERSION " build=%s board=%s vehicle_isolated=%d", BOARD_REV, VL_BUILD_ID, PCB_SHA, g_hl.vehicle_isolated);
    esp_err_t e = nvs_flash_init();
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) { ESP_ERROR_CHECK(nvs_flash_erase()); e = nvs_flash_init(); }
    ESP_ERROR_CHECK(e);
    e = nvs_flash_init_partition("vcid");
    if (e == ESP_ERR_NVS_NO_FREE_PAGES || e == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        // Only on a blank/foreign vcid partition. Production units are provisioned before first boot.
        ESP_LOGW(TAG, "vcid partition unreadable (%s): erasing, a new identity will be created", esp_err_to_name(e));
        ESP_ERROR_CHECK(nvs_flash_erase_partition("vcid"));
        e = nvs_flash_init_partition("vcid");
    }
    ESP_ERROR_CHECK(e);
    ESP_ERROR_CHECK(nvs_open_from_partition("vcid", "vl", NVS_READWRITE, &g_vcid));
    uint32_t boots = 0;
    nvs_get_u32(g_vcid, "boot", &boots);
    g_hl.boot_count = ++boots;
    nvs_set_u32(g_vcid, "boot", boots);
    nvs_commit(g_vcid);
    g_core_lock = xSemaphoreCreateMutex();
    char psk[24];
    bootloader_random_enable(); // true entropy before RF/ADC are up (bootloader_random.h)
    bool fresh = identity(psk, sizeof psk);
    bootloader_random_disable();
    char ssid[24];
    snprintf(ssid, sizeof ssid, "%s", s_dev);
    ESP_LOGI(TAG, "device %s ssid %s boot %u", s_dev, ssid, g_hl.boot_count);
#if CONFIG_VCI_BENCH_PRINT_SECRETS
    if (fresh) ESP_LOGW(TAG, "BENCH ONLY (TP8/TP9 console): pairing PIN %s  Wi-Fi passphrase %s", g_core.st.pin, psk);
#else
    (void)fresh;
#endif
    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    if (!s_adc) adc_start();
    ESP_ERROR_CHECK(gpio_set_direction(PIN_LED, GPIO_MODE_OUTPUT));
    ESP_ERROR_CHECK(gpio_set_direction(PIN_V1OK, GPIO_MODE_INPUT));   // driven by U13, no pull
    ESP_ERROR_CHECK(gpio_set_direction(PIN_PWR_ST, GPIO_MODE_INPUT)); // open drain, R121 10k pull-up
    ESP_ERROR_CHECK(usb_ncm_start());
    ESP_ERROR_CHECK(wifi_ap_start(ssid, psk));
    ESP_ERROR_CHECK(http_start());
    ESP_ERROR_CHECK(vehicle_start());
    xTaskCreate(monitor, "monitor", 4096, NULL, 5, NULL);
}
