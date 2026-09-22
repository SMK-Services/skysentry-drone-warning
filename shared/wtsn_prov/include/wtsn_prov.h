#ifndef WTSN_PROV_H
#define WTSN_PROV_H

/* Zero-touch provisioning portal for SKYSENTRY ESP32 nodes.
 *
 * On first boot (no WiFi creds stored) the node starts a SoftAP:
 *   SSID : WTSN-Setup-<id>
 *   IP   : 192.168.4.1
 *   URL  : http://192.168.4.1/
 *
 * The portal lets a phone/PC enter WiFi credentials + broker address; on
 * submit the node saves them to NVS, reboots and joins the network.
 */
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

/* True if no WiFi credentials are stored (first boot). */
bool wtsn_prov_needs_setup(void);

/* Start the SoftAP + provisioning HTTP server (blocking until provisioned).
 * Returns when the node has been configured (then caller should reboot). */
void wtsn_prov_start_portal(void);

/* Store WiFi + broker config straight into NVS (used by the portal and by
 * the MQTT "wifi" command path). reboot_after: 1 to reboot when done. */
bool wtsn_prov_store(bool reboot_after);

#ifdef __cplusplus
}
#endif

#endif /* WTSN_PROV_H */
