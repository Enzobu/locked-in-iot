#include <Arduino.h>
#include <ESP8266WebServer.h>
#include "http_server.h"

ESP8266WebServer server(80);
static Locker* gLocker1;
static Locker* gLocker2;

String statusToString(LockerStatus status) {
    switch (status) {
        case LockerStatus::Opened: return "opened";
        case LockerStatus::AlreadyOpen: return "already_open";
        case LockerStatus::Failed: return "failed";
    }
    return "unknown";
}

void setupHttpServer(Locker& l1, Locker& l2) {
    gLocker1 = &l1;
    gLocker2 = &l2;

    server.on("/health", []() {
        Serial.println("[HTTP] GET /health");
        server.send(200, "application/json", "{\"status\":\"ok\"}");
    });

    server.on("/locker/1/open", []() {
        Serial.println("[HTTP] GET /locker/1/open");
        auto result = gLocker1->open();

        String status = statusToString(result);
        String json = "{\"status\":\"" + status + "\"}";

        Serial.print("[HTTP] Reponse locker 1 : ");
        Serial.println(json);

        int httpCode = (result == LockerStatus::Failed) ? 500 : 200;

        server.send(httpCode, "application/json", json);
    });

    server.on("/locker/2/open", []() {
        Serial.println("[HTTP] GET /locker/2/open");
        auto result = gLocker2->open();

        String status = statusToString(result);
        String json = "{\"status\":\"" + status + "\"}";

        Serial.print("[HTTP] Reponse locker 2 : ");
        Serial.println(json);

        int httpCode = (result == LockerStatus::Failed) ? 500 : 200;

        server.send(httpCode, "application/json", json);
    });

    server.onNotFound([]() {
        Serial.print("[HTTP] Route inconnue : ");
        Serial.println(server.uri());
        server.send(404, "application/json", "{\"error\":\"not_found\"}");
    });

    server.begin();
    Serial.println("[HTTP] Serveur HTTP lance sur le port 80");
}
void handleHttpClient() {
    server.handleClient();
}