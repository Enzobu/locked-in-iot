#pragma once

#include <Arduino.h>

// Doors wired on this board. The channel sent by the backend is the position
// in this table, starting at 1 (channel 1 = first line). To add a door, add a
// line: the channel count follows. Wiring: see README.md.
//
// lockPin: TIP120 base (through its resistor), HIGH powers the lock coil.
// sensorPin: hall sensor, INPUT_PULLUP, HIGH = magnet away = door open.
struct DoorPins {
    uint8_t lockPin;
    uint8_t sensorPin;
};

static const DoorPins DOOR_PINS[] = {
    {D1, D5},  // channel 1
    {D2, D6},  // channel 2
};

constexpr size_t DOOR_COUNT = sizeof(DOOR_PINS) / sizeof(DOOR_PINS[0]);
