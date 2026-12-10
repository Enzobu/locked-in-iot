#pragma once

// Wi-Fi in station mode, without blocking: the doors keep being watched while
// the board (re)connects. The ESP8266 reconnects by itself after a loss.
void beginWifi();
bool wifiConnected();

// Wall-clock time from NTP, needed to check the wss certificate.
bool wallClockSet();

// Logs connection changes; call from loop().
void handleWifi();
