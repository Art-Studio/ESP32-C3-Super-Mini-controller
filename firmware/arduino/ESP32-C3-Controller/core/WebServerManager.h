#ifndef ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H
#define ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H

#include <Arduino.h>
#include <WebServer.h>

#include "../config/Config.h"

class ControllerWebServer {
public:
    void begin() {
        if (started) return;

        server.on("/", HTTP_GET, [this]() {
            server.send(
                200,
                "text/plain; charset=utf-8",
                "ESP32-C3 Controller is running."
            );
        });

        server.on("/api/health", HTTP_GET, [this]() {
            server.send(
                200,
                "application/json",
                "{\"status\":\"ok\",\"device\":\"ESP32-C3 Controller\"}"
            );
        });

        server.onNotFound([this]() {
            server.send(
                404,
                "application/json",
                "{\"error\":\"Not Found\"}"
            );
        });

        server.begin();
        started = true;

        Serial.printf(
            "[HTTP] Server started on port %u\n",
            WEB_SERVER_PORT
        );
    }

    void loop() {
        if (!started) return;

        server.handleClient();
    }

private:
    WebServer server{WEB_SERVER_PORT};
    bool started = false;
};

#endif
