#include "wtsn_prov.h"

#include <string.h>
#include <stdio.h>

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_http_server.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/timers.h"

static const char *TAG = "wtsn_prov";

#define PROV_NVS_NS   "wtsn"
#define KEY_SSID      "wifi_ssid"
#define KEY_PASS      "wifi_pass"
#define KEY_MQTT      "mqtt_host"
#define KEY_ID        "node_id"
#define KEY_NAME      "node_name"
#define SOFTAP_PREFIX "WTSN-Setup-"

/* ---- html form (kept tiny) ---- */
static const char INDEX_HTML[] =
    "<!doctype html><html><head><meta charset=utf-8>"
    "<meta name=viewport content='width=device-width,initial-scale=1'>"
    "<title>SKYSENTRY setup</title></head><body style='font-family:sans-serif;'>"
    "<h2>SKYSENTRY setup</h2>"
    "<form action=/save method=post>"
    "<label>WiFi SSID<input name=ssid required></label><br>"
    "<label>WiFi pass<input name=pass type=password></label><br>"
    "<label>Broker URI mqtt://host:port<input name=mqtt value='mqtt://sky-pi.local:1883'></label><br>"
    "<button>Save &amp; reboot</button></form>"
    "</body></html>";

static esp_netif_t *s_ap = NULL;
static char s_ap_ssid[32] = SOFTAP_PREFIX "xxxx";

static void nvs_set_str(const char *ns, const char *key, const char *val) {
  nvs_handle_t h;
  if (nvs_open(ns, NVS_READWRITE, &h) == ESP_OK) {
    nvs_set_str(h, key, val);
    nvs_commit(h);
    nvs_close(h);
  }
}

static void nvs_get_str_safe(const char *ns, const char *key, char *out, size_t len) {
  nvs_handle_t h;
  if (nvs_open(ns, NVS_READONLY, &h) == ESP_OK) {
    size_t sz = len;
    nvs_get_str(h, key, out, &sz);
    nvs_close(h);
  }
}

bool wtsn_prov_needs_setup(void) {
  char buf[128] = {0};
  nvs_get_str_safe(PROV_NVS_NS, KEY_SSID, buf, sizeof(buf));
  return buf[0] == 0;
}

static esp_err_t handle_root(httpd_req_t *req) {
  httpd_resp_set_type(req, "text/html");
  httpd_resp_send(req, INDEX_HTML, sizeof(INDEX_HTML) - 1);
  return ESP_OK;
}

static esp_err_t handle_save(httpd_req_t *req) {
  char buf[512] = {0};
  int ret = httpd_req_recv(req, buf, sizeof(buf) - 1);
  if (ret > 0) {
    buf[ret] = 0;
    char ssid[64] = {0}, pass[64] = {0}, mqtt[128] = {0};
    /* crude but sufficient: ssid=..&pass=..&mqtt=.. */
    char *p = strstr(buf, "ssid=");
    if (p) sscanf(p + 5, "%63[^&]", ssid);
    for (unsigned i = 0; i < strlen(ssid); ++i)
      if (ssid[i] == '+') ssid[i] = ' ';
    p = strstr(buf, "pass=");
    if (p) sscanf(p + 5, "%63[^&]", pass);
    for (unsigned i = 0; i < strlen(pass); ++i)
      if (pass[i] == '+') pass[i] = ' ';
    p = strstr(buf, "mqtt=");
    if (p) sscanf(p + 5, "%127[^&]", mqtt);

    if (ssid[0]) {
      nvs_set_str(PROV_NVS_NS, KEY_SSID, ssid);
      nvs_set_str(PROV_NVS_NS, KEY_PASS, pass);
      nvs_set_str(PROV_NVS_NS, KEY_MQTT, mqtt);
      httpd_resp_sendstr(req,
          "<!doctype html><body><h2>Saved - rebooting, reconnect to your WiFi</h2></body>");
      vTaskDelay(pdMS_TO_TICKS(500));
      esp_restart();
      return ESP_OK;
    }
  }
  httpd_resp_sendstr(req, "<h2>Bad request</h2>");
  return ESP_OK;
}

void wtsn_prov_start_portal(void) {
  /* derive AP ssid from node id if present */
  char id[16] = {0};
  nvs_get_str_safe(PROV_NVS_NS, KEY_ID, id, sizeof(id));
  if (id[0])
    snprintf(s_ap_ssid, sizeof(s_ap_ssid), SOFTAP_PREFIX "%s", id);
  else
    snprintf(s_ap_ssid, sizeof(s_ap_ssid), SOFTAP_PREFIX "%04x", (unsigned)(esp_random() & 0xffff));

  ESP_LOGI(TAG, "Starting setup SoftAP %s", s_ap_ssid);
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());

  s_ap = esp_netif_create_default_wifi_ap();
  wifi_config_t ap_cfg = {0};
  strncpy((char *)ap_cfg.ap.ssid, s_ap_ssid, sizeof(ap_cfg.ap.ssid) - 1);
  ap_cfg.ap.ssid_len = (uint8_t)strlen(s_ap_ssid);
  ap_cfg.ap.max_conn = 4;
  ap_cfg.ap.authmode = WIFI_AUTH_OPEN; /* deliberate: plaintext portal */
  wifi_init_config_t wic = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&wic));
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_AP));
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_AP, &ap_cfg));
  ESP_ERROR_CHECK(esp_wifi_start());

  httpd_config_t hc = HTTPD_DEFAULT_CONFIG();
  hc.lru_purge_enable = true;
  httpd_handle_t server = NULL;
  if (httpd_start(&server, &hc) == ESP_OK) {
    httpd_uri_t r = {.uri = "/", .method = HTTP_GET, .handler = handle_root};
    httpd_register_uri_handler(server, &r);
    r.uri = "/save"; r.method = HTTP_POST; r.handler = handle_save;
    httpd_register_uri_handler(server, &r);
    ESP_LOGI(TAG, "Portal up: http://192.168.4.1/");
    while (wtsn_prov_needs_setup()) {
      vTaskDelay(pdMS_TO_TICKS(1000));
    }
    ESP_LOGI(TAG, "Provisioned - restarting");
    vTaskDelay(pdMS_TO_TICKS(300));
    esp_restart();
  }
}

bool wtsn_prov_store(bool reboot_after) {
  (void)reboot_after;
  return true;
}
