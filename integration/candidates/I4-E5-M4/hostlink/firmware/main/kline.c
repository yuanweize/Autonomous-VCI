// K-Line (ISO 9141-2 / ISO 14230) on UART1, 10400 baud, through U9 (K_TX | INHIBIT | K_BLOCK) and L9637 U5.
// Wake-up: fast init (25 ms low / 25 ms high + StartCommunication) or 5-baud address init, bit-banged on K_TX.
// Request framing, checksums and echo removal are in core/vl_elm.c. Transmit only works while the session supervisor has
// INHIBIT and K_BLOCK low (U9 gate); otherwise the line simply stays recessive. NOT HARDWARE-VERIFIED.
#include "board.h"
#include "hostlink.h"
#include "driver/gpio.h"
#include "driver/uart.h"
#include "esp_log.h"
#include "esp_rom_gpio.h"
#include "freertos/task.h"
#include <string.h>

static const char *TAG = "kline";
#define KU UART_NUM_1
static TaskHandle_t s_task;
static volatile uint8_t s_kind, s_addr;
static volatile int s_result;           // 1 ok, -1 failed, 0 pending/none
static volatile bool s_busy;

static void tx_gpio(bool gpio_mode) {
    if (gpio_mode) {
        esp_rom_gpio_pad_select_gpio(PIN_K_TX);
        gpio_set_level(PIN_K_TX, 1);
        gpio_set_direction(PIN_K_TX, GPIO_MODE_OUTPUT);
    } else {
        uart_set_pin(KU, PIN_K_TX, PIN_K_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE);
    }
}
static int rd(uint8_t *b, size_t n, int ms) { return uart_read_bytes(KU, b, n, pdMS_TO_TICKS(ms)); }

static bool fast_init(void) {
    tx_gpio(true);
    gpio_set_level(PIN_K_TX, 1); vTaskDelay(pdMS_TO_TICKS(300));    // W5 idle >= 300 ms
    gpio_set_level(PIN_K_TX, 0); vTaskDelay(pdMS_TO_TICKS(25));     // TiniL
    gpio_set_level(PIN_K_TX, 1); vTaskDelay(pdMS_TO_TICKS(25));     // TWuP - TiniL
    tx_gpio(false);
    uart_flush_input(KU);
    const uint8_t sc[5] = {0xC1, 0x33, 0xF1, 0x81, 0x66};           // StartCommunication, functional OBD address
    uart_write_bytes(KU, sc, sizeof sc);
    uint8_t r[16];
    int n = rd(r, sizeof r, 300);
    // echo (5 bytes) followed by a positive response containing 0xC1
    for (int i = 5; i < n; i++) if (r[i] == 0xC1) return true;
    return false;
}

static bool slow_init(uint8_t addr) {
    tx_gpio(true);
    gpio_set_level(PIN_K_TX, 1); vTaskDelay(pdMS_TO_TICKS(300));
    // start bit, 8 data bits LSB first, stop bit; 200 ms per bit (5 baud)
    gpio_set_level(PIN_K_TX, 0); vTaskDelay(pdMS_TO_TICKS(200));
    for (int i = 0; i < 8; i++) { gpio_set_level(PIN_K_TX, (addr >> i) & 1); vTaskDelay(pdMS_TO_TICKS(200)); }
    gpio_set_level(PIN_K_TX, 1);
    tx_gpio(false);
    uart_flush_input(KU);
    vTaskDelay(pdMS_TO_TICKS(200));
    uint8_t s[3];
    if (rd(s, 3, 600) != 3 || s[0] != 0x55) return false;            // sync + KB1 + KB2
    vTaskDelay(pdMS_TO_TICKS(30));                                   // W4 25..50 ms
    uint8_t inv = (uint8_t)~s[2];
    uart_write_bytes(KU, &inv, 1);
    uint8_t r[2];
    int n = rd(r, 2, 100);                                           // echo of ~KB2, then ~address
    return n == 2 && r[1] == (uint8_t)~addr;
}

static void task(void *a) {
    (void)a;
    for (;;) {
        ulTaskNotifyTake(pdTRUE, portMAX_DELAY);
        bool ok = s_kind == 1 ? fast_init() : slow_init(s_addr);
        ESP_LOGI(TAG, "%s init %s", s_kind == 1 ? "fast" : "5-baud", ok ? "ok" : "failed");
        s_result = ok ? 1 : -1;
        s_busy = false;
    }
}

esp_err_t kline_init(void) {
    const uart_config_t c = {.baud_rate = 10400, .data_bits = UART_DATA_8_BITS, .parity = UART_PARITY_DISABLE,
                             .stop_bits = UART_STOP_BITS_1, .flow_ctrl = UART_HW_FLOWCTRL_DISABLE, .source_clk = UART_SCLK_DEFAULT};
    esp_err_t e = uart_driver_install(KU, 512, 256, 0, NULL, 0);
    if (e != ESP_OK) return e;
    if ((e = uart_param_config(KU, &c)) != ESP_OK) return e;
    if ((e = uart_set_pin(KU, PIN_K_TX, PIN_K_RX, UART_PIN_NO_CHANGE, UART_PIN_NO_CHANGE)) != ESP_OK) return e;
    return xTaskCreate(task, "kline", 3072, NULL, 6, &s_task) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM;
}

bool kline_start_init(uint8_t kind, uint8_t addr) {
    if (s_busy) return false;
    s_busy = true; s_kind = kind; s_addr = addr; s_result = 0;
    xTaskNotifyGive(s_task);
    return true;
}
bool kline_send(const uint8_t *b, size_t n) { return !s_busy && uart_write_bytes(KU, b, n) == (int)n; }
int kline_poll(uint8_t *b, size_t cap, int *init_result) {
    *init_result = 0;
    if (s_busy) return 0;
    if (s_result) { *init_result = s_result; s_result = 0; }
    int n = uart_read_bytes(KU, b, cap, 0);
    return n > 0 ? n : 0;
}
