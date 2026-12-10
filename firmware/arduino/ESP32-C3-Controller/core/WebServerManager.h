#ifndef ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H
#define ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H

#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>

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

        server.on("/api/gpio", HTTP_GET, [this]() {
            sendGpioList();
        });

        server.onNotFound([this]() {
            handleNotFound();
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
    ControllerGpioManager* gpioManager = nullptr;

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

    void sendGpioList() {
        if (gpioManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MANAGER_UNAVAILABLE\",\"message\":\"GPIO manager unavailable\"}}"
            );
            return;
        }

        String json;
        json.reserve(1200);

        json += "{";
        json += "\"success\":true,";
        json += "\"count\":";
        json += String(BOARD_PIN_COUNT);
        json += ",";
        json += "\"pins\":[";

        bool firstPin = true;

        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            GpioPinState state;

            if (!gpioManager->getPinState(BOARD_PINS[i].gpio, state)) {
                continue;
            }

            if (!firstPin) {
                json += ",";
            }

            firstPin = false;

            json += "{";

            json += "\"gpio\":";
            json += String(state.gpio);
            json += ",";

            json += "\"mode\":\"";
            json += ControllerGpioManager::modeToString(state.mode);
            json += "\",";

            json += "\"configured\":";
            json += state.configured ? "true" : "false";
            json += ",";

            json += "\"value\":";

            uint8_t value = 0;

            if (state.configured && gpioManager->readPin(state.gpio, value)) {
                json += String(value);
            } else {
                json += "null";
            }

            json += "}";
        }

        json += "]";
        json += "}";

        server.send(
            200,
            "application/json",
            json
        );
    }

    void handleNotFound() {
        const String uri = server.uri();
        const String prefix = "/api/gpio/";

        if (!uri.startsWith(prefix)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"NOT_FOUND\",\"message\":\"Endpoint not found\"}}"
            );
            return;
        }

        const String resource = uri.substring(prefix.length());

        const int slashIndex = resource.indexOf('/');

        const String pinText = slashIndex >= 0
            ? resource.substring(0, slashIndex)
            : resource;

        const String action = slashIndex >= 0
            ? resource.substring(slashIndex + 1)
            : "";

        if (pinText.length() == 0) {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_GPIO\",\"message\":\"Invalid GPIO number\"}}"
            );
            return;
        }

        unsigned int gpio = 0;

        for (size_t i = 0; i < pinText.length(); i++) {
            const char c = pinText.charAt(i);

            if (c < '0' || c > '9') {
                server.send(
                    400,
                    "application/json",
                    "{\"success\":false,\"error\":{\"code\":\"INVALID_GPIO\",\"message\":\"GPIO must be a number\"}}"
                );
                return;
            }

            gpio = gpio * 10 + (c - '0');

            if (gpio > 255) {
                server.send(
                    400,
                    "application/json",
                    "{\"success\":false,\"error\":{\"code\":\"INVALID_GPIO\",\"message\":\"GPIO number out of range\"}}"
                );
                return;
            }
        }

        if (slashIndex < 0 && server.method() == HTTP_GET) {
            sendGpioPin(static_cast<uint8_t>(gpio));
            return;
        }

        if (action == "mode" && server.method() == HTTP_PUT) {
            setGpioMode(static_cast<uint8_t>(gpio));
            return;
        }

        if (action == "value" && server.method() == HTTP_PUT) {
            setGpioValue(static_cast<uint8_t>(gpio));
            return;
        }

        if (action == "mode" || action == "value" || slashIndex < 0) {
            server.send(
                405,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"METHOD_NOT_ALLOWED\",\"message\":\"Method not allowed\"}}"
            );
            return;
        }

        server.send(
            404,
            "application/json",
            "{\"success\":false,\"error\":{\"code\":\"NOT_FOUND\",\"message\":\"GPIO endpoint not found\"}}"
        );
    }

    void setGpioMode(uint8_t gpio) {
        if (gpioManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MANAGER_UNAVAILABLE\",\"message\":\"GPIO manager unavailable\"}}"
            );
            return;
        }

        if (!isBoardPinExposed(gpio)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO is not exposed on this board\"}}"
            );
            return;
        }

        JsonDocument doc;

        const DeserializationError error = deserializeJson(
            doc,
            server.arg("plain")
        );

        if (error || !doc["mode"].is<const char*>()) {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_JSON\",\"message\":\"Expected JSON body with mode\"}}"
            );
            return;
        }

        const char* mode = doc["mode"];

        GpioMode gpioMode;

        if (strcmp(mode, "INPUT") == 0) {
            gpioMode = GpioMode::MODE_INPUT;
        }
        else if (strcmp(mode, "OUTPUT") == 0) {
            gpioMode = GpioMode::MODE_OUTPUT;
        }
        else if (strcmp(mode, "INPUT_PULLUP") == 0) {
            gpioMode = GpioMode::MODE_INPUT_PULLUP;
        }
        else if (strcmp(mode, "INPUT_PULLDOWN") == 0) {
            gpioMode = GpioMode::MODE_INPUT_PULLDOWN;
        }
        else {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_MODE\",\"message\":\"Unsupported GPIO mode\"}}"
            );
            return;
        }

        if (!gpioManager->configurePin(gpio, gpioMode)) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_CONFIG_FAILED\",\"message\":\"Failed to configure GPIO\"}}"
            );
            return;
        }

        String json;

        json.reserve(120);

        json += "{";
        json += "\"success\":true,";
        json += "\"gpio\":";
        json += String(gpio);
        json += ",";
        json += "\"mode\":\"";
        json += ControllerGpioManager::modeToString(gpioMode);
        json += "\",";
        json += "\"configured\":true";
        json += "}";

        server.send(
            200,
            "application/json",
            json
        );
    }

    void setGpioValue(uint8_t gpio) {
        if (gpioManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MANAGER_UNAVAILABLE\",\"message\":\"GPIO manager unavailable\"}}"
            );
            return;
        }

        if (!isBoardPinExposed(gpio)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO is not exposed on this board\"}}"
            );
            return;
        }

        GpioPinState state;

        if (!gpioManager->getPinState(gpio, state)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO not found\"}}"
            );
            return;
        }

        if (!state.configured) {
            server.send(
                409,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_CONFIGURED\",\"message\":\"GPIO is not configured\"}}"
            );
            return;
        }

        if (state.mode != GpioMode::MODE_OUTPUT) {
            server.send(
                409,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MODE_CONFLICT\",\"message\":\"GPIO must be configured as OUTPUT\"}}"
            );
            return;
        }

        JsonDocument doc;

        const DeserializationError error = deserializeJson(
            doc,
            server.arg("plain")
        );

        if (error || !doc["value"].is<const char*>()) {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_JSON\",\"message\":\"Expected JSON body with value\"}}"
            );
            return;
        }

        const char* requestedValue = doc["value"];

        bool value;

        if (strcmp(requestedValue, "HIGH") == 0) {
            value = true;
        }
        else if (strcmp(requestedValue, "LOW") == 0) {
            value = false;
        }
        else {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_VALUE\",\"message\":\"Value must be HIGH or LOW\"}}"
            );
            return;
        }

        if (!gpioManager->writePin(gpio, value)) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_WRITE_FAILED\",\"message\":\"Failed to write GPIO\"}}"
            );
            return;
        }

        String json;

        json.reserve(100);

        json += "{";
        json += "\"success\":true,";
        json += "\"gpio\":";
        json += String(gpio);
        json += ",";
        json += "\"value\":\"";
        json += value ? "HIGH" : "LOW";
        json += "\"";
        json += "}";

        server.send(
            200,
            "application/json",
            json
        );
    }

    void sendGpioPin(uint8_t gpio) {
        if (gpioManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MANAGER_UNAVAILABLE\",\"message\":\"GPIO manager unavailable\"}}"
            );
            return;
        }

        if (!isBoardPinExposed(gpio)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO is not exposed on this board\"}}"
            );
            return;
        }

        GpioPinState state;

        if (!gpioManager->getPinState(gpio, state)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO not found\"}}"
            );
            return;
        }

        if (!state.configured) {
            server.send(
                409,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_CONFIGURED\",\"message\":\"GPIO is not configured\"}}"
            );
            return;
        }

        uint8_t value = 0;

        if (!gpioManager->readPin(gpio, value)) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_READ_FAILED\",\"message\":\"Failed to read GPIO\"}}"
            );
            return;
        }

        String json;
        json.reserve(120);

        json += "{";
        json += "\"success\":true,";
        json += "\"gpio\":";
        json += String(gpio);
        json += ",";
        json += "\"mode\":\"";
        json += ControllerGpioManager::modeToString(state.mode);
        json += "\",";
        json += "\"configured\":true,";
        json += "\"value\":";
        json += String(value);
        json += "}";

        server.send(
            200,
            "application/json",
            json
        );
    }

};

#endif
