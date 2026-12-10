#include "door.h"

void Door::begin(uint8_t lockPin, uint8_t sensorPin, int32_t channel, uint64_t nowMs) {
    _lockPin = lockPin;
    _sensorPin = sensorPin;
    _channel = channel;

    pinMode(_lockPin, OUTPUT);
    digitalWrite(_lockPin, LOW);
    pinMode(_sensorPin, INPUT_PULLUP);

    _sensor.begin(readRawOpen(), nowMs);
    Serial.printf("[DOOR %ld] Pret, porte %s\n", static_cast<long>(_channel), isOpen() ? "OUVERTE" : "FERMEE");
}

bool Door::readRawOpen() const {
    return digitalRead(_sensorPin) == HIGH;
}

bool Door::pollSensor(uint64_t nowMs) {
    return _sensor.update(readRawOpen(), nowMs);
}

void Door::applyCoil() {
    digitalWrite(_lockPin, _sequence.coilOn() ? HIGH : LOW);
    if (_sequence.coilOn() && _sequence.attempt() != _loggedAttempt) {
        _loggedAttempt = _sequence.attempt();
        Serial.printf("[DOOR %ld] Impulsion, tentative %u\n", static_cast<long>(_channel), _loggedAttempt);
    }
}

bool Door::startOpen(uint64_t nowMs) {
    _loggedAttempt = 0;
    // The sequence reads the raw sensor, like the original firmware: the
    // opening is checked once, 300 ms after the pulse.
    bool started = _sequence.start(readRawOpen(), nowMs);
    applyCoil();
    return started;
}

bool Door::tickOpen(uint64_t nowMs) {
    bool finished = _sequence.tick(readRawOpen(), nowMs);
    applyCoil();
    return finished;
}
