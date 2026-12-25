// TCP 35000 (ELM327-compatible) and TCP 3333 (SLCAN) on both host links. A connection is accepted only while a
// session of that mode is running; such a session can only be started by a PAIRED client through the HTTP API, so an
// unpaired device on the SoftAP cannot reach the vehicle through these ports. One client per port.
#include "hostlink.h"
#include "vl_vehicle.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "lwip/sockets.h"
#include <string.h>

static const char *TAG = "tcp";
extern vl_veh g_veh;
volatile bool g_elm_client, g_slcan_client;

typedef struct { int port, l, c; uint8_t mode; volatile bool *flag; } svc;

static int listen_on(int port) {
    int fd = socket(AF_INET, SOCK_STREAM, IPPROTO_TCP);
    if (fd < 0) return -1;
    int one = 1;
    setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    struct sockaddr_in a = {.sin_family = AF_INET, .sin_port = htons(port), .sin_addr.s_addr = htonl(INADDR_ANY)};
    if (bind(fd, (struct sockaddr *)&a, sizeof a) || listen(fd, 1)) { close(fd); return -1; }
    fcntl(fd, F_SETFL, O_NONBLOCK);
    return fd;
}

static bool mode_running(uint8_t m) {
    xSemaphoreTake(g_core_lock, portMAX_DELAY);
    bool r = g_veh.sess.active && g_veh.sess.req.mode == m;
    xSemaphoreGive(g_core_lock);
    return r;
}

static void serve(svc *s) {
    if (s->c < 0) {
        int fd = accept(s->l, NULL, NULL);
        if (fd < 0) return;
        if (!mode_running(s->mode)) { close(fd); return; }   // no session of this mode: refuse
        fcntl(fd, F_SETFL, O_NONBLOCK);
        int one = 1;
        setsockopt(fd, IPPROTO_TCP, TCP_NODELAY, &one, sizeof one);
        s->c = fd; *s->flag = true;
        ESP_LOGI(TAG, "%s client on :%d", vl_mode_name(s->mode), s->port);
        return;
    }
    if (!mode_running(s->mode)) { close(s->c); s->c = -1; *s->flag = false; return; }
    char b[512];
    int k = recv(s->c, b, sizeof b, 0);
    if (k == 0 || (k < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) { close(s->c); s->c = -1; *s->flag = false; return; }
    xSemaphoreTake(g_core_lock, portMAX_DELAY);
    if (k > 0) { if (s->mode == VL_M_ELM) vl_veh_elm_in(&g_veh, b, (size_t)k); else vl_veh_slcan_in(&g_veh, b, (size_t)k); }
    size_t n = s->mode == VL_M_ELM ? vl_veh_elm_out(&g_veh, b, sizeof b) : vl_veh_slcan_out(&g_veh, b, sizeof b);
    xSemaphoreGive(g_core_lock);
    for (size_t o = 0; o < n;) {
        int w = send(s->c, b + o, n - o, 0);
        if (w <= 0) { if (errno == EAGAIN) { vTaskDelay(1); continue; } close(s->c); s->c = -1; *s->flag = false; return; }
        o += (size_t)w;
    }
}

static void task(void *a) {
    (void)a;
    svc s[2] = {{VL_ELM_PORT, -1, -1, VL_M_ELM, &g_elm_client}, {VL_SLCAN_PORT, -1, -1, VL_M_SLCAN, &g_slcan_client}};
    for (int i = 0; i < 2; i++) { s[i].l = listen_on(s[i].port); if (s[i].l < 0) ESP_LOGE(TAG, "listen :%d failed", s[i].port); }
    for (;;) {
        for (int i = 0; i < 2; i++) if (s[i].l >= 0) serve(&s[i]);
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}

esp_err_t tcp_ports_start(void) { return xTaskCreate(task, "tcp_ports", 4096, NULL, 4, NULL) == pdPASS ? ESP_OK : ESP_ERR_NO_MEM; }
