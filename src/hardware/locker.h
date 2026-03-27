#pragma once
#include <Arduino.h>
#include "../model/locker_status.h"

class Locker {
public:
    Locker(int lockPin, int sensorPin, int lockerId);
    void begin();
    LockerStatus open();
    bool isOpen();

private:
    int _lockPin;
    int _sensorPin;
    int _lockerId;
};