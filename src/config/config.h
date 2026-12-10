#pragma once

#if __has_include("secrets.h")
#include "secrets.h"
#else
// Warned about once, in main.cpp.
#define LOCKEDIN_EXAMPLE_SECRETS 1
#include "secrets.example.h"
#endif

#if !defined(WIFI_SSID) || !defined(WIFI_PASSWORD) || !defined(WS_HOST) || !defined(WS_PORT) || \
    !defined(WS_PATH) || !defined(WS_USE_TLS) || !defined(DEVICE_ID) || !defined(DEVICE_SECRET)
#error "secrets.h must define WIFI_SSID, WIFI_PASSWORD, WS_HOST, WS_PORT, WS_PATH, WS_USE_TLS, DEVICE_ID and DEVICE_SECRET (see secrets.example.h)"
#endif

#ifndef FIRMWARE_VERSION
#define FIRMWARE_VERSION "0.2.0"
#endif

// Heartbeat with the state of every door, right after "welcome" then
// periodically (the server closes a connection silent for 90 s).
constexpr unsigned long HEARTBEAT_INTERVAL_MS = 30000;

// Reconnection delay, and the longer one after the server refused the
// identification (wrong or revoked secret): no point hammering it.
constexpr unsigned long WS_RECONNECT_MS = 5000;
constexpr unsigned long WS_REJECTED_RECONNECT_MS = 60000;

// WebSocket-level ping, to notice a dead connection (pong timeout).
constexpr unsigned long WS_PING_INTERVAL_MS = 15000;
constexpr unsigned long WS_PONG_TIMEOUT_MS = 5000;
constexpr uint8_t WS_MISSED_PONGS = 2;

// NTP servers: the wss certificate check needs the current date.
#define NTP_SERVER_1 "pool.ntp.org"
#define NTP_SERVER_2 "time.cloudflare.com"
