#include "app_mqtt.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "mqtt_client.h"
#include "cJSON.h"

static const char *TAG = "sky_mqtt";
static esp_mqtt_client_handle_t s_client = NULL;
static char s_node_id[16] = {0};
static char s_node_name[32] = {0};
static char s_fw[16] = {0};
static char s_kind[16] = {0};

static void mqtt_event_handler(void *handler_args, esp_event_base_t base,
                               int32_t event_id, void *event_data) {
  esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)event_data;
  switch ((esp_mqtt_event_id_t)event_id) {
  case MQTT_EVENT_CONNECTED:
    ESP_LOGI(TAG, "MQTT connected");
    // send discover announcement
    app_mqtt_publish_status(s_node_id, s_node_name, s_kind, s_fw, 0);
    break;
  case MQTT_EVENT_DISCONNECTED:
    ESP_LOGW(TAG, "MQTT disconnected - reconnecting");
    break;
  case MQTT_EVENT_ERROR:
    ESP_LOGE(TAG, "MQTT error");
    break;
  default:
    break;
  }
}

bool app_mqtt_start(const char *broker_uri, const char *node_id,
                    const char *node_name, const char *fw_version,
                    const char *kind) {
  if (broker_uri == NULL || node_id == NULL)
    return false;

  snprintf(s_node_id, sizeof(s_node_id), "%s", node_id);
  snprintf(s_node_name, sizeof(s_node_name), "%s", node_name ? node_name : node_id);
  snprintf(s_fw, sizeof(s_fw), "%s", fw_version ? fw_version : "0.0.0");
  snprintf(s_kind, sizeof(s_kind), "%s", kind ? kind : "acoustic");

  esp_mqtt_client_config_t cfg = {
      .broker = {
          .address.uri = broker_uri,
      },
      .session = {
          .keepalive = 30,
      },
      .network = {
          .reconnect_timeout_ms = 4000,
      },
      .credentials = {
          .username = NULL,
          .client_id = s_node_id,
      },
  };

  s_client = esp_mqtt_client_init(&cfg);
  if (!s_client)
    return false;
  esp_mqtt_client_register_event(s_client, ESP_EVENT_ANY_ID, mqtt_event_handler,
                                 NULL);
  esp_mqtt_client_start(s_client);
  return true;
}

bool app_mqtt_is_connected(void) {
  return s_client != NULL && esp_mqtt_client_is_connected(s_client);
}

void app_mqtt_publish_telemetry(const char *node_id, const char *node_name,
                                const char *kind, const char *fw,
                                const char **names, const float *values,
                                uint32_t count, int8_t rssi) {
  if (!s_client || !esp_mqtt_client_is_connected(s_client))
    return;

  cJSON *root = cJSON_CreateObject();
  if (!root)
    return;
  cJSON_AddStringToObject(root, "id", node_id);
  cJSON_AddStringToObject(root, "name", node_name);
  cJSON_AddStringToObject(root, "kind", kind);
  cJSON_AddStringToObject(root, "fw", fw);
  cJSON_AddNumberToObject(root, "ts", (double)esp_timer_get_time() / 1e6);
  cJSON_AddNumberToObject(root, "rssi", rssi);

  cJSON *arr = cJSON_AddArrayToObject(root, "sensors");
  for (uint32_t i = 0; i < count; ++i) {
    cJSON *m = cJSON_CreateObject();
    cJSON_AddStringToObject(m, "sensor_id", names[i]);
    cJSON_AddNumberToObject(m, "value", values[i]);
    cJSON_AddItemToArray(arr, m);
  }

  char *out = cJSON_PrintUnformatted(root);
  char topic[64];
  snprintf(topic, sizeof(topic), "sky/telemetry/%s", node_id);
  esp_mqtt_client_publish(s_client, topic, out, 0, 0, 0);
  free(out);
  cJSON_Delete(root);
}

void app_mqtt_publish_status(const char *node_id, const char *node_name,
                             const char *kind, const char *fw, int8_t rssi) {
  if (!s_client || !esp_mqtt_client_is_connected(s_client))
    return;
  // simple status string is enough for heartbeat
  cJSON *root = cJSON_CreateObject();
  cJSON_AddStringToObject(root, "id", node_id);
  cJSON_AddStringToObject(root, "name", node_name);
  cJSON_AddStringToObject(root, "kind", kind);
  cJSON_AddStringToObject(root, "fw", fw);
  cJSON_AddNumberToObject(root, "rssi", rssi);
  cJSON_AddNumberToObject(root, "ts", (double)esp_timer_get_time() / 1e6);
  char *out = cJSON_PrintUnformatted(root);
  char topic[64];
  snprintf(topic, sizeof(topic), "sky/status/%s", node_id);
  esp_mqtt_client_publish(s_client, topic, out, 0, 0, 0);
  free(out);
  cJSON_Delete(root);
}

void app_mqtt_publish_ack(const char *node_id, bool ok, const char *note) {
  if (!s_client || !esp_mqtt_client_is_connected(s_client))
    return;
  cJSON *root = cJSON_CreateObject();
  cJSON_AddStringToObject(root, "id", node_id);
  cJSON_AddBoolToObject(root, "ok", ok);
  if (note)
    cJSON_AddStringToObject(root, "note", note);
  char *out = cJSON_PrintUnformatted(root);
  char topic[64];
  snprintf(topic, sizeof(topic), "sky/ack/%s", node_id);
  esp_mqtt_client_publish(s_client, topic, out, 0, 0, 0);
  free(out);
  cJSON_Delete(root);
}
