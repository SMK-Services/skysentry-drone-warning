#ifndef SKYSENTRY_VERSION_H
#define SKYSENTRY_VERSION_H

/* Shared firmware version for SKYSENTRY ESP32 nodes.
 * Bump on any firmware change; used by OTA + status reporting.
 */
#define SKYSENTRY_FW_VERSION "0.1.0"

/* Node kinds understood by the fusion engine on the Pi. */
#define SKY_KIND_ACOUSTIC "acoustic"
#define SKY_KIND_SNIFFER  "sniffer"
#define SKY_KIND_HANDHELD "handheld"

#endif /* SKYSENTRY_VERSION_H */
