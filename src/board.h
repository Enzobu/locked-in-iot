#pragma once

#include "protocol.h"

// Locker board logic: doors, checked commands, door events and heartbeat.
void beginBoard();
void handleBoard();

// Called by the backend link for every message received (except ping).
void onServerMessage(const lockedin::ServerMessage& message);
