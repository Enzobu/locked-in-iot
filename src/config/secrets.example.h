#pragma once

// Per-board configuration. Copy this file to src/config/secrets.h (ignored by
// git) and fill it in; see README.md, "Enrôler une carte".
//
// Without secrets.h the firmware still builds with these values, which target
// a backend running locally (docker compose) and its fixture board
// "dev-device", with a build warning. Never flash them on a production board.

// Wi-Fi network of the locker bay.
#define WIFI_SSID "my-wifi"
#define WIFI_PASSWORD "my-wifi-password"

// Backend WebSocket server.
// Production: wss://<api domain>/locker-ws through Caddy.
//   #define WS_HOST "api.example.com"
//   #define WS_PORT 443
//   #define WS_PATH "/locker-ws"
//   #define WS_USE_TLS 1
// Local development: ws://<machine IP>:<LOCKER_WS_PORT>/ (15437 by default,
// with DEV_BIND_ADDRESS=0.0.0.0 on the backend side).
#define WS_HOST "192.168.1.100"
#define WS_PORT 15437
#define WS_PATH "/"
#define WS_USE_TLS 0

// Board identity, from POST /api/admin/locker-devices on the backend:
// DEVICE_ID is the board "identifier", DEVICE_SECRET the "secret" shown once
// in the answer (or by rotate-secret). The values below are the public
// fixtures of the backend dev database, not a real secret.
#define DEVICE_ID "dev-device"
#define DEVICE_SECRET "dev-device-fixture-secret"

// Optional: trusted root CAs (PEM) for wss, instead of Let's Encrypt's.
// #define WS_CA_CERTS "-----BEGIN CERTIFICATE-----\n...\n-----END CERTIFICATE-----\n"
