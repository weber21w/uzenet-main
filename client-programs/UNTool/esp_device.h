#ifndef ESP_DEVICE_H
#define ESP_DEVICE_H
#include "uzebox.h"
typedef enum {
    ESP_DEVICE_OK=0, ESP_DEVICE_HOST, ESP_DEVICE_AT, ESP_DEVICE_STATE,
    ESP_DEVICE_CONFIG, ESP_DEVICE_TLS, ESP_DEVICE_SEND, ESP_DEVICE_REPLY,
    ESP_DEVICE_RESTORE
} EspDeviceResult;
/* Temporary verified mutual TLS. Returns the peer-certificate SPKI fingerprint
 * reported by authenticated Room, with exact nonce echo. Never reads a key. */
u8 EspDeviceTransientBegin(u8* old_store);
u8 EspDeviceTransientEnd(u8 old_store);
EspDeviceResult EspDeviceIdentity(const char* host,const u8 nonce[8],u8 fingerprint[32]);
void EspDeviceDiagnostics(const char* host);
#endif
