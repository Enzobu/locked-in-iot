#pragma once

#include <stddef.h>

#include "protocol.h"

// WebSocket connection to the backend (ws:// or wss://), identification and
// reconnection. Messages are handed to the handler once parsed, except the
// application ping, answered here.
using ServerMessageHandler = void (*)(const lockedin::ServerMessage& message);

void beginBackendLink(ServerMessageHandler handler);
void handleBackendLink();

// true between "welcome" and the next disconnection: only then may the board
// send events.
bool backendReady();

// Sends one JSON message; false if not connected or not sent.
bool sendToBackend(const char* json, size_t length);
