#include <Arduino.h>
#include <ESP8266WiFi.h>
#include "wifi_manager.h"
#include "secrets.h"

void connectWifi() {
    Serial.println();
    Serial.println("[WIFI] Connexion au Wi-Fi...");
    Serial.print("[WIFI] SSID : ");
    Serial.println(WIFI_SSID);

    WiFi.mode(WIFI_STA);
    WiFi.begin(WIFI_SSID, WIFI_PASSWORD);

    int attempts = 0;

    while (WiFi.status() != WL_CONNECTED) {
        delay(500);
        Serial.print(".");
        attempts++;

        if (attempts % 20 == 0) {
            Serial.println();
            Serial.println("[WIFI] Toujours en attente de connexion...");
        }
    }

    Serial.println();
    Serial.println("[WIFI] Connecte");
    Serial.print("[WIFI] IP : ");
    Serial.println(WiFi.localIP());
    Serial.print("[WIFI] RSSI : ");
    Serial.println(WiFi.RSSI());
}