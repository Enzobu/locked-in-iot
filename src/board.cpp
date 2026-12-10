#include "board.h"

#include <Arduino.h>

#include "command_gate.h"
#include "command_signature.h"
#include "config/config.h"
#include "config/doors.h"
#include "door_logic.h"
#include "hardware/door.h"
#include "net/backend_link.h"
#include "server_clock.h"

namespace {

lockedin::Uptime gUptime;
lockedin::ServerClock gClock;
// Signing key derived once from the secret (#5).
const lockedin::CommandSigner gSigner(DEVICE_SECRET);
lockedin::CommandGate gGate(DEVICE_ID, gSigner, DOOR_COUNT);
lockedin::CommandQueue gQueue;

Door gDoors[DOOR_COUNT];
// Door being opened (index in gDoors), with the command it answers.
int gOpeningIndex = -1;
lockedin::PendingCommand gOpeningCommand;

unsigned long gLastHeartbeatAt = 0;
char gBuffer[512];

uint64_t now() {
    return gUptime.update(millis());
}

void sendError(const char* code, const char* correlationId) {
    size_t length = lockedin::writeError(gBuffer, sizeof(gBuffer), code, correlationId);
    sendToBackend(gBuffer, length);
}

void sendHeartbeat() {
    lockedin::DoorState states[DOOR_COUNT];
    for (size_t i = 0; i < DOOR_COUNT; i++) {
        states[i] = {gDoors[i].channel(), gDoors[i].isOpen()};
    }
    size_t length = lockedin::writeHeartbeat(gBuffer, sizeof(gBuffer), states, DOOR_COUNT);
    sendToBackend(gBuffer, length);
    gLastHeartbeatAt = millis();
}

void handleCommand(const lockedin::Command& command) {
    const char* refusal = gGate.check(command, gClock, now());
    if (refusal != nullptr) {
        Serial.printf("[BOARD] Commande refusee : %s\n", refusal);
        sendError(refusal, command.correlationId);
        return;
    }
    if (!gQueue.push(command.correlationId, command.channel, command.expiresAt)) {
        sendError(lockedin::errors::kBusy, command.correlationId);
    }
}

void watchDoors(uint64_t nowMs) {
    for (Door& door : gDoors) {
        if (!door.pollSensor(nowMs)) {
            continue;
        }
        Serial.printf("[DOOR %ld] %s\n", static_cast<long>(door.channel()), door.isOpen() ? "OUVERTE" : "FERMEE");
        // Lost while disconnected: the heartbeat after "welcome" catches up.
        if (backendReady()) {
            size_t length = lockedin::writeDoorEvent(gBuffer, sizeof(gBuffer), door.channel(), door.isOpen());
            sendToBackend(gBuffer, length);
        }
    }
}

void runOpenings(uint64_t nowMs) {
    if (gOpeningIndex >= 0) {
        Door& door = gDoors[gOpeningIndex];
        if (!door.tickOpen(nowMs)) {
            return;
        }
        lockedin::OpenStatus status = door.openStatus();
        Serial.printf("[DOOR %ld] Ouverture : %s\n", static_cast<long>(door.channel()), lockedin::openStatusName(status));
        size_t length = lockedin::writeCommandResult(
            gBuffer, sizeof(gBuffer), gOpeningCommand.correlationId, door.channel(), status,
            status == lockedin::OpenStatus::Failed ? lockedin::errors::kJammed : nullptr);
        sendToBackend(gBuffer, length);
        gOpeningIndex = -1;
    }

    lockedin::PendingCommand next;
    if (!gQueue.pop(next)) {
        return;
    }
    // Waited behind another opening: the API may have given up meanwhile.
    if (gClock.now(nowMs) > next.expiresAt) {
        sendError(lockedin::errors::kCommandExpired, next.correlationId);
        return;
    }
    gOpeningCommand = next;
    gOpeningIndex = next.channel - 1;
    gDoors[gOpeningIndex].startOpen(nowMs);
}

}  // namespace

void beginBoard() {
    uint64_t nowMs = now();
    for (size_t i = 0; i < DOOR_COUNT; i++) {
        gDoors[i].begin(DOOR_PINS[i].lockPin, DOOR_PINS[i].sensorPin, static_cast<int32_t>(i + 1), nowMs);
    }
    Serial.printf("[BOARD] %s, %u porte(s)\n", DEVICE_ID, static_cast<unsigned>(DOOR_COUNT));
}

void handleBoard() {
    uint64_t nowMs = now();
    watchDoors(nowMs);
    runOpenings(nowMs);

    if (backendReady() && millis() - gLastHeartbeatAt >= HEARTBEAT_INTERVAL_MS) {
        sendHeartbeat();
    }
}

void onServerMessage(const lockedin::ServerMessage& message) {
    switch (message.type) {
        case lockedin::MessageType::Welcome:
            if (message.serverTime > 0) {
                gClock.sync(message.serverTime, now());
            }
            // Current state of every door at each (re)connection (#6).
            sendHeartbeat();
            break;
        case lockedin::MessageType::Command:
            handleCommand(message.command);
            break;
        default:
            break;
    }
}
