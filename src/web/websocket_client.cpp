#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WebSocketsClient.h>
#include "websocket_client.h"
#include "../model/locker_status.h"
#include "../wifi/secrets.h"

static WebSocketsClient webSocket;
static Locker* gLocker1 = nullptr;
static Locker* gLocker2 = nullptr;
static bool socketConnected = false;

static String statusToString(LockerStatus status) {
    switch (status) {
        case LockerStatus::Opened: return "opened";
        case LockerStatus::AlreadyOpen: return "already_open";
        case LockerStatus::Failed: return "failed";
    }

    return "unknown";
}

static void sendText(const String& payload) {
    if (!socketConnected) {
        Serial.println("[WS] Impossible d'envoyer : socket non connectee");
        return;
    }

    String message = payload;
    bool sent = webSocket.sendTXT(message);

    Serial.print("[WS] >>> ");
    Serial.println(payload);

    if (!sent) {
        Serial.println("[WS] Echec d'envoi");
    }
}

static int extractLockerId(const String& payload) {
    int lockerIndex = payload.indexOf("\"locker\"");
    if (lockerIndex == -1) {
        return -1;
    }

    int colonIndex = payload.indexOf(':', lockerIndex);
    if (colonIndex == -1) {
        return -1;
    }

    size_t valueStart = static_cast<size_t>(colonIndex + 1);
    while (valueStart < payload.length() && (payload[valueStart] == ' ' || payload[valueStart] == '"')) {
        valueStart++;
    }

    size_t valueEnd = valueStart;
    while (valueEnd < payload.length() && isDigit(payload[valueEnd])) {
        valueEnd++;
    }

    if (valueStart == valueEnd) {
        return -1;
    }

    return payload.substring(valueStart, valueEnd).toInt();
}

static String extractCorrelationId(const String& payload) {
    int keyIndex = payload.indexOf("\"correlationId\"");
    if (keyIndex == -1) {
        return "";
    }

    int colonIndex = payload.indexOf(':', keyIndex);
    if (colonIndex == -1) {
        return "";
    }

    int firstQuote = payload.indexOf('"', colonIndex + 1);
    if (firstQuote == -1) {
        return "";
    }

    int secondQuote = payload.indexOf('"', firstQuote + 1);
    if (secondQuote == -1) {
        return "";
    }

    return payload.substring(firstQuote + 1, secondQuote);
}

static bool payloadContains(const String& payload, const char* needle) {
    return payload.indexOf(needle) != -1;
}

static LockerStatus openLockerById(int lockerId) {
    if (lockerId == 1 && gLocker1 != nullptr) {
        return gLocker1->open();
    }

    if (lockerId == 2 && gLocker2 != nullptr) {
        return gLocker2->open();
    }

    return LockerStatus::Failed;
}

static void sendIdentify() {
    String payload =
        "{\"type\":\"identify\",\"deviceId\":\"" WS_DEVICE_ID "\",\"ip\":\"" +
        WiFi.localIP().toString() +
        "\"}";

    sendText(payload);
}

static void sendPong() {
    sendText("{\"type\":\"pong\"}");
}

static void sendCommandResult(int lockerId, LockerStatus status, const String& correlationId) {
    String payload = "{\"type\":\"command_result\",\"locker\":" + String(lockerId) +
                     ",\"status\":\"" + statusToString(status) + "\"";

    if (correlationId.length() > 0) {
        payload += ",\"correlationId\":\"" + correlationId + "\"";
    }

    payload += "}";

    sendText(payload);
}

static void sendInvalidCommand(const String& reason, const String& correlationId) {
    String payload = "{\"type\":\"error\",\"error\":\"" + reason + "\"";

    if (correlationId.length() > 0) {
        payload += ",\"correlationId\":\"" + correlationId + "\"";
    }

    payload += "}";

    sendText(payload);
}

static void handleTextMessage(const String& payload) {
    Serial.print("[WS] <<< ");
    Serial.println(payload);

    String correlationId = extractCorrelationId(payload);

    if (payloadContains(payload, "\"type\":\"welcome\"")) {
        Serial.println("[WS] Message welcome ignore");
        return;
    }

    if (payloadContains(payload, "\"type\":\"identify\"")) {
        Serial.println("[WS] Message identify ignore");
        return;
    }

    if (payloadContains(payload, "\"type\":\"error\"")) {
        Serial.println("[WS] Message error ignore");
        return;
    }

    if (payloadContains(payload, "\"type\":\"command_result\"")) {
        Serial.println("[WS] Message command_result ignore");
        return;
    }

    if (payloadContains(payload, "\"type\":\"ping\"") || payloadContains(payload, "\"action\":\"ping\"")) {
        sendPong();
        return;
    }

    if (!payloadContains(payload, "\"action\":\"open\"")) {
        Serial.println("[WS] Message non supporte ignore");
        return;
    }

    int lockerId = extractLockerId(payload);
    if (lockerId != 1 && lockerId != 2) {
        sendInvalidCommand("invalid_locker", correlationId);
        return;
    }

    LockerStatus result = openLockerById(lockerId);
    sendCommandResult(lockerId, result, correlationId);
}

static void onWebSocketEvent(WStype_t type, uint8_t* payload, size_t length) {
    Serial.print("[WS] Event type : ");
    Serial.println(static_cast<int>(type));

    switch (type) {
        case WStype_DISCONNECTED:
            socketConnected = false;
            Serial.println("[WS] Deconnecte du serveur");
            break;

        case WStype_CONNECTED:
            socketConnected = true;
            Serial.print("[WS] Connecte au serveur : ");
            Serial.println(reinterpret_cast<const char*>(payload));
            sendIdentify();
            break;

        case WStype_TEXT: {
            String message;
            for (size_t i = 0; i < length; i++) {
                message += static_cast<char>(payload[i]);
            }
            handleTextMessage(message);
            break;
        }

        case WStype_BIN:
            Serial.println("[WS] Message binaire ignore");
            break;

        case WStype_ERROR:
            socketConnected = false;
            Serial.println("[WS] Erreur WebSocket");
            break;

        case WStype_PING:
            Serial.println("[WS] Ping recu");
            break;

        case WStype_PONG:
            Serial.println("[WS] Pong recu");
            break;

        default:
            break;
    }
}

void setupWebSocketClient(Locker& l1, Locker& l2) {
    gLocker1 = &l1;
    gLocker2 = &l2;

    Serial.println("[WS] Initialisation du client WebSocket...");
    Serial.print("[WS] Host : ");
    Serial.println(WS_HOST);
    Serial.print("[WS] Port : ");
    Serial.println(WS_PORT);
    Serial.print("[WS] Path : ");
    Serial.println(WS_PATH);

    webSocket.begin(WS_HOST, WS_PORT, WS_PATH);
    webSocket.onEvent(onWebSocketEvent);
    webSocket.setReconnectInterval(5000);

    Serial.println("[WS] Client WebSocket demarre");
}

void handleWebSocketClient() {
    if (WiFi.status() != WL_CONNECTED) {
        if (socketConnected) {
            Serial.println("[WS] Wi-Fi perdu");
        }
        socketConnected = false;
        return;
    }

    webSocket.loop();
}