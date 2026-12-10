#include "wifi_manager.h"

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <time.h>

#include "../config/config.h"

namespace {
bool gWasConnected = false;
bool gClockLogged = false;
}  // namespace

void beginWifi() {
    Serial.printf("[WIFI] Connexion a %s...\n", WIFI_SSID);
    WiFi.persistent(false);
    WiFi.mode(WIFI_STA);
    WiFi.setAutoReconnect(true);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
    // UTC: only used to check certificate dates.
    configTime(0, 0, NTP_SERVER_1, NTP_SERVER_2);
}

bool wifiConnected() {
    return WiFi.status() == WL_CONNECTED;
}

bool wallClockSet() {
    // Any date after 2024-01-01 means NTP has answered.
    return time(nullptr) > 1704067200;
}

void handleWifi() {
    bool connected = wifiConnected();
    if (connected != gWasConnected) {
        gWasConnected = connected;
        if (connected) {
            Serial.printf("[WIFI] Connecte, IP %s, RSSI %d dBm\n", WiFi.localIP().toString().c_str(), WiFi.RSSI());
        } else {
            Serial.println("[WIFI] Deconnecte, reconnexion automatique");
        }
    }
    if (!gClockLogged && wallClockSet()) {
        gClockLogged = true;
        Serial.printf("[TIME] Heure NTP recue : %lld\n", static_cast<long long>(time(nullptr)));
    }
}
