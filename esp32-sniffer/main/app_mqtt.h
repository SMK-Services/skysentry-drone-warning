#ifndef APP_MQTT_H
#define APP_MQTT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

bool app_mqtt_start(const char *broker_uri, const char *node_id,
                    const char *node_name, const char *fw_version,
                    const char *kind);
void app_mqtt_publish_telemetry(const char *node_id, const char *node_name,
                                const char *kind, const char *fw,
                                const char **names, const float *values,
                                uint32_t count, int8_t rssi);
void app_mqtt_publish_status(const char *node_id, const char *node_name,
                             const char *kind, const char *fw, int8_t rssi);
void app_mqtt_publish_ack(const char *node_id, bool ok, const char *note);
bool app_mqtt_is_connected(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_MQTT_H */
