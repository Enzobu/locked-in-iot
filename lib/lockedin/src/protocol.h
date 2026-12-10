#pragma once

// Messages exchanged with the backend WebSocket server (protocol 1, see
// docs/protocol.md and, for the reference, docs/locker-websocket.md in
// Enzobu/locked-in-backend). JSON text frames, parsed and written with
// ArduinoJson: no dependency on Arduino, so it is tested on the host.

#include <stddef.h>
#include <stdint.h>

namespace lockedin {

constexpr int kProtocolVersion = 1;

// Longest correlation id kept (the backend sends UUIDs, 36 characters).
constexpr size_t kMaxCorrelationIdLength = 64;
constexpr size_t kMaxErrorCodeLength = 64;
constexpr size_t kMaxActionLength = 16;
constexpr size_t kMaxDeviceIdLength = 100;

// Error codes sent by the board in {"type":"error"} or command_result.error.
namespace errors {
constexpr const char* kInvalidMessage = "invalid_message";
constexpr const char* kInvalidSignature = "invalid_signature";
constexpr const char* kCommandExpired = "command_expired";
constexpr const char* kCommandReplayed = "command_replayed";
constexpr const char* kUnsupportedAction = "unsupported_action";
constexpr const char* kInvalidChannel = "invalid_channel";
constexpr const char* kBusy = "busy";
constexpr const char* kJammed = "jammed";
}  // namespace errors

enum class MessageType {
    Invalid,   // not JSON, or no string "type"
    Welcome,   // identification accepted
    Ping,      // application ping, answered with pong
    Command,   // command to run (see Command)
    Error,     // error sent by the server
    Other,     // valid message we do not handle
};

struct Command {
    char correlationId[kMaxCorrelationIdLength + 1];
    char action[kMaxActionLength + 1];
    int32_t channel;
    int64_t expiresAt;
    char signature[65];
    // false when a field is missing, has the wrong type or is too long:
    // the command is refused with invalid_message.
    bool wellFormed;
};

struct ServerMessage {
    MessageType type;
    int64_t serverTime;                     // Welcome
    char error[kMaxErrorCodeLength + 1];    // Error
    Command command;                        // Command
};

// Never fails: a bad frame gives MessageType::Invalid. A command with a
// usable correlationId keeps it even when not well formed, so the refusal
// can be matched by the backend.
ServerMessage parseServerMessage(const char* json, size_t length);

enum class OpenStatus { Opened, AlreadyOpen, Failed };

const char* openStatusName(OpenStatus status);

struct DoorState {
    int32_t channel;
    bool open;
};

// Writers: return the length written (without the final '\0'), 0 if `out`
// is too small. Every message is a single JSON object.
size_t writeIdentify(char* out, size_t capacity, const char* deviceId, const char* secret,
                     const char* firmware);
size_t writePong(char* out, size_t capacity);
size_t writeCommandResult(char* out, size_t capacity, const char* correlationId, int32_t channel,
                          OpenStatus status, const char* error);
size_t writeError(char* out, size_t capacity, const char* error, const char* correlationId);
size_t writeDoorEvent(char* out, size_t capacity, int32_t channel, bool open);
size_t writeHeartbeat(char* out, size_t capacity, const DoorState* doors, size_t count);

}  // namespace lockedin
