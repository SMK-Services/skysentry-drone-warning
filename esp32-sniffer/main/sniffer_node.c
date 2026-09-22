/*
 * SKYSENTRY sniffer node - ESP32 (WROOM devkit) passive RF probe.
 *
 * Runs WiFi in promiscuous (monitor) mode and counts frames as a lightweight,
 * passive indicator of RF activity (e.g. a drone controller link). It logs
 * ONLY packet rates + RSSI - never decrypted payloads.
 *
 * Publishes sky/telemetry/<id> every second:
 *   pkt_rate, rssi, chan
 *
 * The Pi fuses this with the acoustic node (RSSI difference -> coarse
 * bearing, packet rate -> RF-activity vote).
 */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "esp_log.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "esp_timer.h"
#include "nvs_flash.h"
#include "nvs.h"

#include "app_mqtt.h"
#include "skysentry_version.h"
#include "wtsn_wifi.h"

static const char *TAG = "sky_sniffer";

#define NVS_NS       "wtsn"
#define NVS_KEY_ID   "node_id"
#define NVS_KEY_NAME "node_name"
#define NVS_KEY_MQTT "mqtt_host"

#define NODE_KIND    "sniffer"
#define FW_VERSION   SKYSENTRY_FW_VERSION ""

#define SNAPSHOT_INTERVAL_MS 1000
#define SNIFF_CHANNEL_MAX 13

static char node_id[16] = "sniffer-01";
static char node_name[32] = "sniffer";
static char mqtt_host[64] = "mqtt://sky-pi.local:1883";

static volatile uint32_t s_pkt_count = 0;
static volatile int8_t s_last_rssi = -100;
static volatile int s_channel = 1;

static void load_identity(void) {
  nvs_handle_t h;
  if (nvs_open(NVS_NS, NVS_READONLY, &h) == ESP_OK) {
    size_t len = sizeof(node_id);
    nvs_get_str(h, NVS_KEY_ID, node_id, &len);
    len = sizeof(node_name);
    nvs_get_str(h, NVS_KEY_NAME, node_name, &len);
    len = sizeof(mqtt_host);
    nvs_get_str(h, NVS_KEY_MQTT, mqtt_host, &len);
    nvs_close(h);
  }
  ESP_LOGI(TAG, "identity: id=%s name=%s mqtt=%s", node_id, node_name, mqtt_host);
}

static void promisc_cb(void *buf, wifi_promiscuous_pkt_type_t type) {
  const wifi_promiscuous_pkt_t *pkt = (const wifi_promiscuous_pkt_t *)buf;
  if (type != WIFI_PKT_MGMT && type != WIFI_PKT_DATA && type != WIFI_PKT_MISC)
    return;
  s_pkt_count++;
  s_last_rssi = pkt->rx_ctrl.rssi;
}

static void sniff_task(void *arg) {
  int ch = 1;
  while (1) {
    esp_wifi_set_channel((uint8_t)ch, WIFI_SECOND_CHAN_NONE);
    s_channel = ch;
    vTaskDelay(pdMS_TO_TICKS(500));
    ch = (ch % SNIFF_CHANNEL_MAX) + 1;
  }
}

static void telemetry_task(void *arg) {
  while (1) {
    const char *names[3] = {"pkt_rate", "rssi", "chan"};
    float values[3] = {(float)s_pkt_count, (float)s_last_rssi, (float)s_channel};
    app_mqtt_publish_telemetry(node_id, node_name, NODE_KIND, FW_VERSION,
                               names, values, 3, s_last_rssi);
    s_pkt_count = 0;
    vTaskDelay(pdMS_TO_TICKS(SNAPSHOT_INTERVAL_MS));
  }
}

void app_main(void) {
  ESP_ERROR_CHECK(nvs_flash_init());
  load_identity();

  /* wifi: portal on first boot, else join stored network */
  if (!wtsn_wifi_boot()) {
    ESP_LOGE(TAG, "wifi unavailable");
    vTaskDelay(pdMS_TO_TICKS(5000));
    esp_restart();
  }

  /* promiscuous sniffing: works in STA mode; set monitor behaviour */
  ESP_ERROR_CHECK(esp_wifi_set_promiscuous(true));
  ESP_ERROR_CHECK(esp_wifi_set_promiscuous_filter(
      &(wifi_promiscuous_filter_t){.filter_mask = WIFI_PROMIS_FILTER_MASK_ALL}));
  ESP_ERROR_CHECK(esp_wifi_set_promiscuous_rx_cb(promisc_cb));

  xTaskCreatePinnedToCore(sniff_task, "sniff", 4096, NULL, 5, NULL, 1);
  if (!app_mqtt_start(mqtt_host, node_id, node_name, FW_VERSION, NODE_KIND))
    ESP_LOGE(TAG, "MQTT start failed");
  xTaskCreatePinnedToCore(telemetry_task, "tele", 4096, NULL, 5, NULL, 1);

  ESP_LOGI(TAG, "sniffer up (fw %s)", FW_VERSION);
}
