#include "locker.h"

Locker::Locker(int lockPin, int sensorPin, int lockerId)
    : _lockPin(lockPin), _sensorPin(sensorPin), _lockerId(lockerId) {}

void Locker::begin() {
    pinMode(_lockPin, OUTPUT);
    pinMode(_sensorPin, INPUT_PULLUP);
    digitalWrite(_lockPin, LOW);

    Serial.print("[LOCKER ");
    Serial.print(_lockerId);
    Serial.println("] Initialisation terminee");

    Serial.print("[LOCKER ");
    Serial.print(_lockerId);
    Serial.print("] Etat initial capteur : ");
    Serial.println(isOpen() ? "OUVERT" : "FERME");
}

bool Locker::isOpen() {
    return digitalRead(_sensorPin) == HIGH;
}

LockerStatus Locker::open() {
    if (isOpen()) {
        return LockerStatus::AlreadyOpen;
    }

    for (int attempt = 1; attempt <= 2; attempt++) {

        Serial.print("[LOCKER ");
        Serial.print(_lockerId);
        Serial.print("] Tentative ");
        Serial.println(attempt);

        digitalWrite(_lockPin, HIGH);
        delay(500);
        digitalWrite(_lockPin, LOW);

        delay(300);

        if (isOpen()) {
            Serial.println("[LOCKER] Ouverture OK");
            return LockerStatus::Opened;
        }

        if (attempt < 2) {
            Serial.println("[LOCKER] Retry dans 1s...");
            delay(1000);
        }
    }

    return LockerStatus::Failed;
}