#include "backend_link.h"

#include <Arduino.h>
#include <ESP8266WiFi.h>
#include <WebSocketsClient.h>
#include <string.h>

#include "../config/config.h"
#include "wifi_manager.h"

#if WS_USE_TLS
#include "../config/ca_certs.h"
#endif

namespace {

WebSocketsClient gSocket;
ServerMessageHandler gHandler = nullptr;
bool gStarted = false;
bool gConnected = false;
bool gReady = false;
char gBuffer[384];

#if WS_USE_TLS
BearSSL::X509List* gTrustAnchors = nullptr;
bool gWaitingClockLogged = false;
#endif

bool sendRaw(const char* json, size_t length, bool logPayload) {
    if (!gConnected || length == 0) {
        return false;
    }
    bool sent = gSocket.sendTXT(json, length);
    if (logPayload) {
        Serial.printf("[WS] >>> %s%s\n", json, sent ? "" : " (echec d'envoi)");
    }
    return sent;
}

void sendIdentify() {
    size_t length = lockedin::writeIdentify(gBuffer, sizeof(gBuffer), DEVICE_ID, DEVICE_SECRET, FIRMWARE_VERSION);
    // Never log the secret.
    bool sent = sendRaw(gBuffer, length, false);
    Serial.printf("[WS] >>> identify %s (firmware %s)%s\n", DEVICE_ID, FIRMWARE_VERSION, sent ? "" : " (echec d'envoi)");
}

void handleServerError(const char* code) {
    Serial.printf("[WS] Erreur du serveur : %s\n", code[0] != '\0' ? code : "(sans code)");
    if (strcmp(code, "identify_rejected") == 0 || strcmp(code, "secret_rotated") == 0 ||
        strcmp(code, "credentials_revoked") == 0) {
        // Wrong, rotated or revoked secret: a new secret must be flashed.
        Serial.println("[WS] Identification refusee : verifier DEVICE_ID / DEVICE_SECRET (README, rotation du secret)");
        gSocket.setReconnectInterval(WS_REJECTED_RECONNECT_MS);
    }
}

void handleText(const uint8_t* payload, size_t length) {
    lockedin::ServerMessage message = lockedin::parseServerMessage(reinterpret_cast<const char*>(payload), length);

    switch (message.type) {
        case lockedin::MessageType::Ping: {
            size_t pongLength = lockedin::writePong(gBuffer, sizeof(gBuffer));
            sendRaw(gBuffer, pongLength, false);
            return;
        }
        case lockedin::MessageType::Welcome:
            gReady = true;
            gSocket.setReconnectInterval(WS_RECONNECT_MS);
            Serial.printf("[WS] Identifie, heure serveur %lld\n", static_cast<long long>(message.serverTime));
            break;
        case lockedin::MessageType::Error:
            handleServerError(message.error);
            break;
        case lockedin::MessageType::Invalid:
            Serial.printf("[WS] <<< message illisible (%u octets) ignore\n", static_cast<unsigned>(length));
            return;
        case lockedin::MessageType::Other:
            Serial.printf("[WS] <<< %.*s (ignore)\n", static_cast<int>(length), reinterpret_cast<const char*>(payload));
            return;
        case lockedin::MessageType::Command:
            Serial.printf("[WS] <<< %.*s\n", static_cast<int>(length), reinterpret_cast<const char*>(payload));
            break;
    }

    if (gHandler != nullptr) {
        gHandler(message);
    }
}

void onEvent(WStype_t type, uint8_t* payload, size_t length) {
    switch (type) {
        case WStype_CONNECTED:
            gConnected = true;
            gReady = false;
            Serial.printf("[WS] Connecte a %s%s\n", WS_HOST, reinterpret_cast<const char*>(payload));
            sendIdentify();
            break;
        case WStype_DISCONNECTED:
            if (gConnected) {
                Serial.println("[WS] Deconnecte");
            }
            gConnected = false;
            gReady = false;
            break;
        case WStype_ERROR:
            Serial.println("[WS] Erreur WebSocket");
            break;
        case WStype_TEXT:
            handleText(payload, length);
            break;
        default:
            break;
    }
}

void start() {
    Serial.printf("[WS] Connexion a %s://%s:%u%s\n", WS_USE_TLS ? "wss" : "ws", WS_HOST,
                  static_cast<unsigned>(WS_PORT), WS_PATH);
#if WS_USE_TLS
#ifdef WS_CA_CERTS
    gTrustAnchors = new BearSSL::X509List(WS_CA_CERTS);
#else
    gTrustAnchors = new BearSSL::X509List(kLetsEncryptRoots);
#endif
    gSocket.beginSslWithCA(WS_HOST, WS_PORT, WS_PATH, gTrustAnchors, "");
#else
    gSocket.begin(WS_HOST, WS_PORT, WS_PATH, "");
#endif
    gSocket.onEvent(onEvent);
    gSocket.setReconnectInterval(WS_RECONNECT_MS);
    gSocket.enableHeartbeat(WS_PING_INTERVAL_MS, WS_PONG_TIMEOUT_MS, WS_MISSED_PONGS);
    gStarted = true;
}

}  // namespace

void beginBackendLink(ServerMessageHandler handler) {
    gHandler = handler;
}

void handleBackendLink() {
    if (!wifiConnected()) {
        if (gConnected) {
            Serial.println("[WS] Wi-Fi perdu");
        }
        gConnected = false;
        gReady = false;
        return;
    }

    if (!gStarted) {
#if WS_USE_TLS
        // The certificate dates cannot be checked before NTP has answered.
        if (!wallClockSet()) {
            if (!gWaitingClockLogged) {
                gWaitingClockLogged = true;
                Serial.println("[WS] Attente de l'heure NTP avant la connexion wss");
            }
            return;
        }
#endif
        start();
    }

    gSocket.loop();
}

bool backendReady() {
    return gReady;
}

bool sendToBackend(const char* json, size_t length) {
    return sendRaw(json, length, true);
}
