/*
 * SKYSENTRY acoustic node - ESP32 (WROOM devkit).
 *
 * Captures audio from an electret mic (MAX4466 / MAX9814 breakout) on an ADC
 * channel, computes band-power + RMS + peak every window, and publishes a
 * telemetry envelope on MQTT (sky/telemetry/<id>). The Raspberry Pi fuses
 * these values with the sniffer + handheld nodes.
 *
 * Roles:
 *   - ADC capture task (FreeRTOS, on core 1)
 *   - band-power analysis (same task, every window)
 *   - MQTT publish (main task / periodic)
 *   - actor: siren/strobe on sky/cmd/<id>/actor (legal countermeasure)
 *
 * Wiring (typical):
 *   mic OUT -> ADC1_CH0 (GPIO36/VP) with 10k-100k pull-down
 *   mic VCC -> 3.3V, GND -> GND
 *   siren IN -> GPIO13 (transistor/MOSFET to a 12V buzzer+strobe, use a relay)
 *   strobe IN -> GPIO14
 */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_netif.h"
#include "esp_event.h"
#include "nvs_flash.h"
#include "nvs.h"
#include "esp_adc/adc_oneshot.h"
#include "driver/gpio.h"
#include "mqtt_client.h"

#include "band_power.h"
#include "app_mqtt.h"

#include "skysentry_version.h"
#include "wtsn_wifi.h"

static const char *TAG = "sky_acoustic";

/* ---- node identity (from NVS, set by the provisioning portal) ---- */
#define NVS_NS          "wtsn"
#define NVS_KEY_ID      "node_id"
#define NVS_KEY_NAME    "node_name"
#define NVS_KEY_MQTT    "mqtt_host"
#define NVS_KEY_AP_PASS "ap_pass"

#define NODE_KIND       "acoustic"
#define FW_VERSION      SKYSENTRY_FW_VERSION ""

#ifndef ACOUSTIC_ADC_CHANNEL
#define ACOUSTIC_ADC_CHANNEL ADC_CHANNEL_0   /* GPIO36 / VP */
#endif
#ifndef ACOUSTIC_SAMPLE_RATE
#define ACOUSTIC_SAMPLE_RATE 4000u
#endif
#ifndef ACOUSTIC_BAND_LO
#define ACOUSTIC_BAND_LO 100u
#endif
#ifndef ACOUSTIC_BAND_HI
#define ACOUSTIC_BAND_HI 600u
#endif

#define WINDOW_SAMPLES (ACOUSTIC_SAMPLE_RATE) /* 1 s analysis window */
#define TELEMETRY_INTERVAL_MS 1000

/* ---- actor GPIOs (siren + strobe = legal deterrence output) ---- */
#define SIREN_GPIO   GPIO_NUM_13
#define STROBE_GPIO  GPIO_NUM_14
#define LED_GPIO     GPIO_NUM_2  /* onboard LED for state */

static char node_id[16] = "acoustic-01";
static char node_name[32] = "acoustic";
static char mqtt_host[64] = "mqtt://sky-pi.local:1883";
static adc_oneshot_unit_handle_t adc_unit = NULL;
static int16_t s_window[WINDOW_SAMPLES];
static volatile bool s_armed = false;

/* ---- small NVS helpers (provisioning portal stores these) ---- */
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

/* ---- ADC ----
 *  1 s window of samples at ACOUSTIC_SAMPLE_RATE. On ESP32 the ADC is only
 *  8-bit fast in oneshot; for a real 4 kHz stream you'd use I2S/DMA or the
 *  adc_continuous API. This minimal version samples at best-effort and
 *  fills the window; analysis runs on whatever we captured.
 */
static void adc_task(void *arg) {
  adc_oneshot_chan_cfg_t chan = {
      .atten = ADC_ATTEN_DB_12,
      .bitwidth = ADC_BITWIDTH_12,
  };
  adc_oneshot_config_channel(adc_unit, ACOUSTIC_ADC_CHANNEL, &chan);

  uint32_t i = 0;
  int64_t last = esp_timer_get_time();
  while (1) {
    int raw = 0;
    if (adc_oneshot_read(adc_unit, ACOUSTIC_ADC_CHANNEL, &raw) == ESP_OK) {
      // centre around 2048 (12-bit), scale to int16
      s_window[i] = (int16_t)(raw - 2048);
      i = (i + 1) % WINDOW_SAMPLES;
    }
    // publish every second from the last full window
    if (i == 0 &&
        (esp_timer_get_time() - last) >= TELEMETRY_INTERVAL_MS * 1000) {
      // analysis runs on the fill order; use window as captured
      float band = band_power_estimate(s_window, WINDOW_SAMPLES,
                                       ACOUSTIC_SAMPLE_RATE,
                                       ACOUSTIC_BAND_LO, ACOUSTIC_BAND_HI);
      float rms = window_rms(s_window, WINDOW_SAMPLES);
      float var = window_variance(s_window, WINDOW_SAMPLES);
      int16_t pk = window_peak(s_window, WINDOW_SAMPLES);

      wifi_ap_record_t ap;
      int8_t rssi = 0;
      if (esp_wifi_sta_get_ap_info(&ap) == ESP_OK)
        rssi = ap.rssi;

      const char *names[4] = {"band_power", "loudness", "variance", "peak"};
      const float values[4] = {band / 100000.0f,
                               rms / 32000.0f,
                               (var / 100000.0f > 1.0f) ? 1.0f : (var / 100000.0f),
                               pk / 32000.0f};
      app_mqtt_publish_telemetry(node_id, node_name, NODE_KIND, FW_VERSION,
                                 names, values, 4, rssi);
      last = esp_timer_get_time();
    }
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}

/* ---- actor handling: sky/cmd/<id>/actor ---- */
#include "cJSON.h"
#include "mqtt_client.h"

static void actor_apply_gpio(bool siren, bool strobe) {
  gpio_set_level(SIREN_GPIO, siren ? 1 : 0);
  gpio_set_level(STROBE_GPIO, strobe ? 1 : 0);
}

/* Handle MQTT data on sky/cmd/<id>/actor: legal countermeasure command. */
static void mqtt_evt(void *handler_args, esp_event_base_t base,
                     int32_t event_id, void *event_data) {
  esp_mqtt_event_handle_t ev = (esp_mqtt_event_handle_t)event_data;
  if (event_id == MQTT_EVENT_DATA) {
    char topic[128];
    size_t tlen = ev->topic_len;
    if (tlen > sizeof(topic) - 1)
      tlen = sizeof(topic) - 1;
    memcpy(topic, ev->topic, tlen);
    topic[tlen] = 0;
    /* accept sky/cmd/<id>/actor or sky/cmd/<id> */
    if (strstr(topic, "/actor") || strstr(topic, "actor")) {
      cJSON *root = cJSON_ParseWithLength(ev->data, ev->data_len);
      if (root) {
        cJSON *v = cJSON_GetObjectItem(root, "actor");
        bool is_siren = false;
        if (v && cJSON_IsString(v) && strcmp(v->valuestring, "siren") == 0)
          is_siren = true;
        v = cJSON_GetObjectItem(root, "on");
        bool on = v && cJSON_IsTrue(v);
        if (is_siren)
          actor_apply_gpio(on, on);
        app_mqtt_publish_ack(node_id, true, "actor ok");
        cJSON_Delete(root);
      }
    }
  }
}

void app_main(void) {
  ESP_ERROR_CHECK(nvs_flash_init());

  // identity from NVS (provisioning portal fills these)
  load_identity();

  /* ---- wifi: portal on first boot, else join stored network ---- */
  if (!wtsn_wifi_boot()) {
    ESP_LOGE(TAG, "wifi unavailable");
    vTaskDelay(pdMS_TO_TICKS(5000));
    esp_restart();
  }

  /* ---- ADC init ---- */
  adc_oneshot_unit_init_cfg_t unit_cfg = {
      .unit_id = ADC_UNIT_1,
  };
  adc_oneshot_new_unit(&unit_cfg, &adc_unit);

  /* ---- GPIO for siren/strobe/LED ---- */
  gpio_config_t io = {
      .pin_bit_mask = (1ULL << SIREN_GPIO) | (1ULL << STROBE_GPIO) | (1ULL << LED_GPIO),
      .mode = GPIO_MODE_OUTPUT,
      .pull_up_en = GPIO_PULLUP_DISABLE,
      .pull_down_en = GPIO_PULLDOWN_ENABLE,
      .intr_type = GPIO_INTR_DISABLE,
  };
  gpio_config(&io);

  /* ---- start MQTT (NVS-stored broker URI) ---- */
  if (!app_mqtt_start(mqtt_host, node_id, node_name, FW_VERSION, NODE_KIND)) {
    ESP_LOGE(TAG, "MQTT start failed; check provisioning portal");
  }

  /* ---- start ADC capture task ---- */
  xTaskCreatePinnedToCore(adc_task, "adc", 4096, NULL, 5, NULL, 1);

  ESP_LOGI(TAG, "acoustic node up (fw %s)", FW_VERSION);
}
