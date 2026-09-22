#ifndef WTSN_WIFI_H
#define WTSN_WIFI_H

/* Wraps the SKYSENTRY boot flow: on first boot (no WiFi creds in NVS) start
 * the provisioning SoftAP portal; otherwise join the stored network and wait
 * for an IP. Call once at app_main.
 *
 * This keeps the two firmware variants (acoustic/sniffer) tiny: they only
 * need to start MQTT afterwards.
 */
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Blocks until either the node is provisioned+rebooted, or (normal case) an
 * IP has been obtained. Returns true if WiFi is up with an IP. */
bool wtsn_wifi_boot(void);

/* True while a valid IP has been acquired (call after wtsn_wifi_boot). */
bool wtsn_wifi_has_ip(void);

#ifdef __cplusplus
}
#endif

#endif /* WTSN_WIFI_H */
