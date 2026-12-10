#include "protocol.h"

#include <ArduinoJson.h>
#include <string.h>

namespace lockedin {

namespace {

// Copies a JSON string into `out` if it is a string no longer than
// `maxLength`; false otherwise.
bool copyString(JsonVariantConst value, char* out, size_t maxLength) {
    if (!value.is<const char*>()) {
        return false;
    }
    const char* text = value.as<const char*>();
    size_t length = strlen(text);
    if (length > maxLength) {
        return false;
    }
    memcpy(out, text, length + 1);
    return true;
}

void parseCommand(JsonObjectConst object, Command& command) {
    bool ok = copyString(object["correlationId"], command.correlationId, kMaxCorrelationIdLength) &&
              command.correlationId[0] != '\0';
    if (!ok) {
        command.correlationId[0] = '\0';
    }

    ok = copyString(object["action"], command.action, kMaxActionLength) && ok;
    // A missing or malformed signature is a bad signature, not a bad message:
    // the check that follows refuses it with invalid_signature.
    if (!copyString(object["signature"], command.signature, sizeof(command.signature) - 1)) {
        command.signature[0] = '\0';
    }

    // Integers only, as the backend sends them (2.0 or "2" are refused): the
    // signed string uses their decimal form.
    JsonVariantConst channel = object["channel"];
    if (channel.is<int32_t>()) {
        command.channel = channel.as<int32_t>();
    } else {
        ok = false;
    }
    JsonVariantConst expiresAt = object["expiresAt"];
    if (expiresAt.is<int64_t>()) {
        command.expiresAt = expiresAt.as<int64_t>();
    } else {
        ok = false;
    }

    command.wellFormed = ok;
}

size_t finish(const JsonDocument& doc, char* out, size_t capacity) {
    if (doc.overflowed() || measureJson(doc) + 1 > capacity) {
        if (capacity > 0) {
            out[0] = '\0';
        }
        return 0;
    }
    return serializeJson(doc, out, capacity);
}

}  // namespace

ServerMessage parseServerMessage(const char* json, size_t length) {
    ServerMessage message;
    memset(&message, 0, sizeof(message));
    message.type = MessageType::Invalid;

    JsonDocument doc;
    if (deserializeJson(doc, json, length) != DeserializationError::Ok || !doc.is<JsonObjectConst>()) {
        return message;
    }
    JsonObjectConst object = doc.as<JsonObjectConst>();
    JsonVariantConst type = object["type"];
    if (!type.is<const char*>()) {
        return message;
    }

    const char* name = type.as<const char*>();
    if (strcmp(name, "welcome") == 0) {
        message.type = MessageType::Welcome;
        JsonVariantConst serverTime = object["serverTime"];
        message.serverTime = serverTime.is<int64_t>() ? serverTime.as<int64_t>() : 0;
    } else if (strcmp(name, "ping") == 0) {
        message.type = MessageType::Ping;
    } else if (strcmp(name, "command") == 0) {
        message.type = MessageType::Command;
        parseCommand(object, message.command);
    } else if (strcmp(name, "error") == 0) {
        message.type = MessageType::Error;
        if (!copyString(object["error"], message.error, kMaxErrorCodeLength)) {
            message.error[0] = '\0';
        }
    } else {
        message.type = MessageType::Other;
    }
    return message;
}

const char* openStatusName(OpenStatus status) {
    switch (status) {
        case OpenStatus::Opened:
            return "opened";
        case OpenStatus::AlreadyOpen:
            return "already_open";
        case OpenStatus::Failed:
            return "failed";
    }
    return "failed";
}

size_t writeIdentify(char* out, size_t capacity, const char* deviceId, const char* secret,
                     const char* firmware) {
    JsonDocument doc;
    doc["type"] = "identify";
    doc["deviceId"] = deviceId;
    doc["secret"] = secret;
    if (firmware != nullptr && firmware[0] != '\0') {
        doc["firmware"] = firmware;
    }
    return finish(doc, out, capacity);
}

size_t writePong(char* out, size_t capacity) {
    JsonDocument doc;
    doc["type"] = "pong";
    return finish(doc, out, capacity);
}

size_t writeCommandResult(char* out, size_t capacity, const char* correlationId, int32_t channel,
                          OpenStatus status, const char* error) {
    JsonDocument doc;
    doc["type"] = "command_result";
    doc["channel"] = channel;
    doc["status"] = openStatusName(status);
    if (error != nullptr && error[0] != '\0') {
        doc["error"] = error;
    }
    doc["correlationId"] = correlationId;
    return finish(doc, out, capacity);
}

size_t writeError(char* out, size_t capacity, const char* error, const char* correlationId) {
    JsonDocument doc;
    doc["type"] = "error";
    doc["error"] = error;
    if (correlationId != nullptr && correlationId[0] != '\0') {
        doc["correlationId"] = correlationId;
    }
    return finish(doc, out, capacity);
}

size_t writeDoorEvent(char* out, size_t capacity, int32_t channel, bool open) {
    JsonDocument doc;
    doc["type"] = open ? "door_opened" : "door_closed";
    doc["channel"] = channel;
    return finish(doc, out, capacity);
}

size_t writeHeartbeat(char* out, size_t capacity, const DoorState* doors, size_t count) {
    JsonDocument doc;
    doc["type"] = "heartbeat";
    JsonArray list = doc["doors"].to<JsonArray>();
    for (size_t i = 0; i < count; i++) {
        JsonObject door = list.add<JsonObject>();
        door["channel"] = doors[i].channel;
        door["state"] = doors[i].open ? "open" : "closed";
    }
    return finish(doc, out, capacity);
}

}  // namespace lockedin
