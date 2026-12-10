#ifndef ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H
#define ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H

#include <Arduino.h>
#include <WebServer.h>

#include "../config/Config.h"
#include "../config/Pins.h"
#include "WiFiManager.h"

#include "../modules/GpioManager.h"

class ControllerWebServer {
public:
    void begin(
        const ControllerWiFiManager& wifi,
        ControllerGpioManager& gpio
    ) {
        if (started) return;

        wifiManager = &wifi;
        gpioManager = &gpio;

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

        server.on("/api/system", HTTP_GET, [this]() {
            sendSystemInfo();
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

    const ControllerWiFiManager* wifiManager = nullptr;
    const ControllerGpioManager* gpioManager = nullptr;

    bool started = false;

    void sendSystemInfo() {
        if (wifiManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"error\":\"System information unavailable\"}"
            );
            return;
        }

        const bool wifiConnected = wifiManager->isConnected();

        String json;
        json.reserve(256);

        json += "{";

        json += "\"device\":\"";
        json += DEVICE_NAME;
        json += "\",";

        json += "\"firmware_version\":\"";
        json += FIRMWARE_VERSION;
        json += "\",";

        json += "\"uptime_seconds\":";
        json += String(millis() / 1000);
        json += ",";

        json += "\"wifi\":{";

        json += "\"enabled\":";
        json += wifiManager->isEnabled() ? "true" : "false";
        json += ",";

        json += "\"connected\":";
        json += wifiConnected ? "true" : "false";
        json += ",";

        json += "\"ip\":";

        if (wifiConnected) {
            json += "\"";
            json += wifiManager->localIP().toString();
            json += "\"";
        } else {
            json += "null";
        }

        json += ",";

        json += "\"rssi_dbm\":";

        if (wifiConnected) {
            json += String(wifiManager->rssi());
        } else {
            json += "null";
        }

        json += "},";

        json += "\"gpio\":{";
        json += "\"available_count\":";
        json += String(BOARD_PIN_COUNT);
        json += "}";

        json += "}";

        server.send(
            200,
            "application/json",
            json
        );
    }
};

#endif
