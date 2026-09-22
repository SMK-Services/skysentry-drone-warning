#ifndef APP_MQTT_H
#define APP_MQTT_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Starts the MQTT client. Connects to broker_uri (mqtt://host[:port]),
 * publishes on topics built from node_id. The caller is responsible for a
 * joined STA network first. Returns true if the client was created.
 */
bool app_mqtt_start(const char *broker_uri, const char *node_id,
                    const char *node_name, const char *fw_version,
                    const char *kind);

/* Publish a telemetry envelope on sky/telemetry/<node_id>:
 *   {"id","name","kind","fw","ts","rssi","sensors":[{"sensor_id","value",...}]}
 * sensors is a pre-built JSON module (from ArduinoJson/JSMN or manual). Here
 * we accept a list of (name, float) pairs to keep the API tiny.
 */
void app_mqtt_publish_telemetry(const char *node_id, const char *node_name,
                                const char *kind, const char *fw,
                                const char **names, const float *values,
                                uint32_t count, int8_t rssi);

/* Publish status/heartbeat */
void app_mqtt_publish_status(const char *node_id, const char *node_name,
                             const char *kind, const char *fw, int8_t rssi);

/* For the siren/strobe actor: publish sky/cmd/<id>/actor response on ack */
void app_mqtt_publish_ack(const char *node_id, bool ok, const char *note);

bool app_mqtt_is_connected(void);

#ifdef __cplusplus
}
#endif

#endif /* APP_MQTT_H */
