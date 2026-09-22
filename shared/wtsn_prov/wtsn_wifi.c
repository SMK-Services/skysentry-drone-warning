#include "wtsn_wifi.h"

#include <string.h>

#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "freertos/FreeRTOS.h"
#include "freertos/event_groups.h"
#include "freertos/task.h"

#include "wtsn_prov.h"

static const char *TAG = "wtsn_wifi";

#define NVS_NS   "wtsn"
#define KEY_SSID "wifi_ssid"
#define KEY_PASS "wifi_pass"

#define WIFI_CONNECTED_BIT BIT0
#define WIFI_FAIL_BIT      BIT1

static EventGroupHandle_t s_wifi_events = NULL;

static void wifi_event_handler(void *arg, esp_event_base_t base,
                               int32_t id, void *data) {
  if (base == WIFI_EVENT && id == WIFI_EVENT_STA_START) {
    esp_wifi_connect();
  } else if (base == WIFI_EVENT && id == WIFI_EVENT_STA_DISCONNECTED) {
    ESP_LOGW(TAG, "disconnected - retrying");
    esp_wifi_connect();
  } else if (base == IP_EVENT && id == IP_EVENT_STA_GOT_IP) {
    ip_event_got_ip_t *e = (ip_event_got_ip_t *)data;
    ESP_LOGI(TAG, "got IP " IPSTR, IP2STR(&e->ip_info.ip));
    xEventGroupSetBits(s_wifi_events, WIFI_CONNECTED_BIT);
  }
}

static void wifi_init(void) {
  ESP_ERROR_CHECK(esp_netif_init());
  ESP_ERROR_CHECK(esp_event_loop_create_default());
  esp_netif_create_default_wifi_sta();
  wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
  ESP_ERROR_CHECK(esp_wifi_init(&cfg));
  ESP_ERROR_CHECK(esp_wifi_set_storage(WIFI_STORAGE_FLASH));
  ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID,
                                             &wifi_event_handler, NULL));
  ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP,
                                             &wifi_event_handler, NULL));
  ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
}

static char get_nvs_str(const char *key, char *out, size_t len) {
  nvs_handle_t h;
  if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
    size_t sz = len;
    nvs_get_str(h, key, out, &sz);
    nvs_close(h);
  }
  return out[0];
}

bool wtsn_wifi_has_ip(void) {
  return s_wifi_events &&
         (xEventGroupGetBits(s_wifi_events) & WIFI_CONNECTED_BIT);
}

bool wtsn_wifi_boot(void) {
  /* 1) first boot -> provisioning portal (blocks until provisioned & reboot) */
  if (wtsn_prov_needs_setup()) {
    ESP_LOGI(TAG, "no wifi stored - starting provisioning portal");
    ESP_ERROR_CHECK(nvs_flash_init());
    wtsn_prov_start_portal();
    /* never reached: portal reboots on save */
    return false;
  }

  /* 2) normal: join the stored network */
  char ssid[64] = {0}, pass[64] = {0};
  if (!get_nvs_str(KEY_SSID, ssid, sizeof(ssid))) {
    ESP_LOGE(TAG, "no ssid stored");
    return false;
  }
  get_nvs_str(KEY_PASS, pass, sizeof(pass));

  s_wifi_events = xEventGroupCreate();
  wifi_init();

  wifi_config_t st = {0};
  strncpy((char *)st.sta.ssid, ssid, sizeof(st.sta.ssid) - 1);
  strncpy((char *)st.sta.password, pass, sizeof(st.sta.password) - 1);
  st.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;
  st.sta.pmf_cfg.capable = true;
  st.sta.pmf_cfg.required = false;
  ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &st));
  ESP_ERROR_CHECK(esp_wifi_start());

  EventBits_t bits = xEventGroupWaitBits(s_wifi_events,
                                         WIFI_CONNECTED_BIT | WIFI_FAIL_BIT,
                                         pdFALSE, pdFALSE, pdMS_TO_TICKS(20000));
  return (bits & WIFI_CONNECTED_BIT) != 0;
}
