#include <Arduino.h>

#include "board.h"
#include "config/config.h"
#include "net/backend_link.h"
#include "net/wifi_manager.h"

#ifdef LOCKEDIN_EXAMPLE_SECRETS
#warning "src/config/secrets.h is missing: built with secrets.example.h (local dev values, never flash them in production)"
#endif
#if !WS_USE_TLS
#warning "WS_USE_TLS is 0: the link to the backend is not encrypted (local development only)"
#endif

void setup() {
    Serial.begin(115200);
    delay(200);
    Serial.println();
    Serial.printf("[BOOT] Locked-In firmware %s, carte %s\n", FIRMWARE_VERSION, DEVICE_ID);

    beginBoard();
    beginWifi();
    beginBackendLink(onServerMessage);
}

void loop() {
    handleWifi();
    handleBackendLink();
    handleBoard();
}
