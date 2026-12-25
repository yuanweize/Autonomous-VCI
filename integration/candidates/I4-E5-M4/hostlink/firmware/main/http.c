// One HTTP server for both links. The link is decided by the local address the socket was accepted on
// (USB_IP vs AP_IP), never by anything the client sends.
#include "hostlink.h"
#include "vl_core.h"
#include "esp_check.h"
#include "esp_http_server.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"
#include "lwip/inet.h"
#include "lwip/sockets.h"
#include <string.h>

extern vl_ctx g_core;
extern SemaphoreHandle_t g_core_lock;
extern const char ui_start[] asm("_binary_index_html_start");
extern const char ui_end[] asm("_binary_index_html_end");
static const char *TAG = "http";
static vl_resp s_resp;           // serialised by g_core_lock; esp_http_server runs one task
static vl_resp s_send;           // copy sent after the lock is released (the vehicle supervisor must never wait on a socket)
static char s_body[4097];

static vl_link link_of(httpd_req_t *r, bool *known) {
    struct sockaddr_storage a;
    socklen_t n = sizeof a;
    *known = false;
    if (getsockname(httpd_req_to_sockfd(r), (struct sockaddr *)&a, &n) != 0 || a.ss_family != AF_INET) return VL_LINK_WIFI;
    uint32_t ip = ((struct sockaddr_in *)&a)->sin_addr.s_addr;
    if (ip == ipaddr_addr(USB_IP)) { *known = true; return VL_LINK_USB; }
    if (ip == ipaddr_addr(AP_IP)) { *known = true; return VL_LINK_WIFI; }
    return VL_LINK_WIFI;
}

static const char *status_line(int s) {
    switch (s) {
    case 200: return "200 OK"; case 400: return "400 Bad Request"; case 401: return "401 Unauthorized";
    case 403: return "403 Forbidden"; case 404: return "404 Not Found"; case 405: return "405 Method Not Allowed";
    case 410: return "410 Gone"; case 413: return "413 Payload Too Large"; case 429: return "429 Too Many Requests";
    default: return "500 Internal Server Error";
    }
}

static esp_err_t reply_http(httpd_req_t *r, int status, const char *type, const char *body, size_t len) {
    httpd_resp_set_status(r, status_line(status));
    httpd_resp_set_type(r, type);
    httpd_resp_set_hdr(r, "Cache-Control", "no-store");
    httpd_resp_set_hdr(r, "X-Content-Type-Options", "nosniff");
    httpd_resp_set_hdr(r, "X-Frame-Options", "DENY");
    httpd_resp_set_hdr(r, "Referrer-Policy", "no-referrer");
    httpd_resp_set_hdr(r, "Content-Security-Policy",
                       "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; connect-src 'self'; img-src data:");
    return httpd_resp_send(r, body, (ssize_t)len);
}

static bool hdr(httpd_req_t *r, const char *name, char *buf, size_t cap) {
    return httpd_req_get_hdr_value_str(r, name, buf, cap) == ESP_OK;
}

static esp_err_t ui(httpd_req_t *r) {
    char host[64];
    bool known;
    link_of(r, &known);
    xSemaphoreTake(g_core_lock, portMAX_DELAY);
    bool ok = known && hdr(r, "Host", host, sizeof host) && vl_host_allowed(&g_core, host);
    xSemaphoreGive(g_core_lock);
    if (!ok) return reply_http(r, 403, "text/plain", "bad host", 8);
    return reply_http(r, 200, "text/html; charset=utf-8", ui_start, (size_t)(ui_end - ui_start));
}

static esp_err_t api(httpd_req_t *r) {
    char host[64], auth[128];
    bool known;
    vl_link link = link_of(r, &known);
    if (!known) return reply_http(r, 403, "application/json", "{\"error\":\"unknown_link\"}", 24);
    if (r->content_len > sizeof s_body - 1) return reply_http(r, 413, "application/json", "{\"error\":\"too_large\"}", 21);
    size_t got = 0;
    while (got < r->content_len) {
        int k = httpd_req_recv(r, s_body + got, r->content_len - got);
        if (k == HTTPD_SOCK_ERR_TIMEOUT) continue;
        if (k <= 0) return ESP_FAIL;
        got += (size_t)k;
    }
    s_body[got] = 0;
    char path[96];
    strlcpy(path, r->uri, sizeof path);
    char *q = strchr(path, '?');
    if (q) *q = 0;
    bool hh = hdr(r, "Host", host, sizeof host), ha = hdr(r, "Authorization", auth, sizeof auth);
    vl_req rq = {.method = r->method == HTTP_POST ? "POST" : "GET", .path = path, .host = hh ? host : NULL,
                 .auth = ha ? auth : NULL, .body = s_body, .body_len = got, .link = link};
    xSemaphoreTake(g_core_lock, portMAX_DELAY);
    vl_handle(&g_core, &rq, &s_resp);
    s_send.status = s_resp.status; s_send.type = s_resp.type; s_send.len = s_resp.len;
    memcpy(s_send.body, s_resp.body, s_resp.len);
    xSemaphoreGive(g_core_lock);
    esp_err_t e = reply_http(r, s_send.status, s_send.type, s_send.body, s_send.len);
    ESP_LOGD(TAG, "%s %s %s -> %d", vl_link_name(link), rq.method, path, s_send.status);
    return e;
}

esp_err_t http_start(void) {
    httpd_config_t c = HTTPD_DEFAULT_CONFIG();
    c.uri_match_fn = httpd_uri_match_wildcard;
    c.lru_purge_enable = true;   // a client that vanished (cable pulled, phone left) must not hold a socket forever
    c.keep_alive_enable = true;
    c.keep_alive_idle = 5;
    c.keep_alive_interval = 2;
    c.keep_alive_count = 3;
    c.recv_wait_timeout = 3;
    c.send_wait_timeout = 3;
    c.max_uri_handlers = 8;
    c.stack_size = 8192;
    httpd_handle_t h;
    ESP_RETURN_ON_ERROR(httpd_start(&h, &c), TAG, "start");
    const httpd_uri_t u[] = {
        {.uri = "/", .method = HTTP_GET, .handler = ui},
        {.uri = "/index.html", .method = HTTP_GET, .handler = ui},
        {.uri = "/api/*", .method = HTTP_GET, .handler = api},
        {.uri = "/api/*", .method = HTTP_POST, .handler = api},
    };
    for (size_t i = 0; i < sizeof u / sizeof u[0]; i++) ESP_RETURN_ON_ERROR(httpd_register_uri_handler(h, &u[i]), TAG, "uri");
    ESP_LOGI(TAG, "listening on :80 for " USB_IP " (USB-NCM) and " AP_IP " (Wi-Fi)");
    return ESP_OK;
}
