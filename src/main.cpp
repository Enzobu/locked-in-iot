#include <Arduino.h>
#include "config/pins.h"
#include "hardware/locker.h"
#include "wifi/wifi_manager.h"
#include "web/http_server.h"

Locker locker1(LOCKER_1_LOCK_PIN, LOCKER_1_SENSOR_PIN, 1);
Locker locker2(LOCKER_2_LOCK_PIN, LOCKER_2_SENSOR_PIN, 2);

void setup() {
    Serial.begin(115200);
    delay(500);

    Serial.println();
    Serial.println("=================================");
    Serial.println("Boot ESP casiers");
    Serial.println("Initialisation du materiel...");
    Serial.println("=================================");

    locker1.begin();
    locker2.begin();

    connectWifi();
    setupHttpServer(locker1, locker2);

    Serial.println("Serveur HTTP demarre");
    Serial.println("Pret a recevoir des requetes");
}

void loop() {
    handleHttpClient();
}
