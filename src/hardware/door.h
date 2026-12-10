#pragma once

#include <Arduino.h>

#include "door_logic.h"
#include "protocol.h"

// One door of the board: lock coil and hall sensor, driven without delay()
// from loop() (lockedin::OpenSequence, lockedin::DoorSensor).
class Door {
public:
    Door() = default;

    void begin(uint8_t lockPin, uint8_t sensorPin, int32_t channel, uint64_t nowMs);

    // Reads the sensor; true when the debounced state has just changed.
    bool pollSensor(uint64_t nowMs);
    bool isOpen() const { return _sensor.isOpen(); }

    // Opening: start, then tick from loop() until it returns true.
    bool startOpen(uint64_t nowMs);
    bool tickOpen(uint64_t nowMs);
    bool opening() const { return _sequence.running(); }
    lockedin::OpenStatus openStatus() const { return _sequence.status(); }

    int32_t channel() const { return _channel; }

private:
    bool readRawOpen() const;
    void applyCoil();

    uint8_t _lockPin = 0;
    uint8_t _sensorPin = 0;
    int32_t _channel = 0;
    lockedin::DoorSensor _sensor;
    lockedin::OpenSequence _sequence;
    uint8_t _loggedAttempt = 0;
};
