#ifndef ESP32_C3_CONTROLLER_WEB_SOCKET_MANAGER_H
#define ESP32_C3_CONTROLLER_WEB_SOCKET_MANAGER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebSocketsServer.h>

#include "../config/Config.h"
#include "../config/Pins.h"

#include "WiFiManager.h"
#include "../modules/GpioManager.h"

class ControllerWebSocket {
public:
    void begin(
        const ControllerWiFiManager& wifi,
        ControllerGpioManager& gpio
    ) {
        if (started) return;

        wifiManager = &wifi;
        gpioManager = &gpio;

        gpioManager->setChangeCallback(
            &ControllerWebSocket::handleGpioChange,
            this
        );

        webSocket.begin();

        webSocket.onEvent(
            [this](
                uint8_t clientNum,
                WStype_t type,
                uint8_t* payload,
                size_t length
            ) {
                handleEvent(clientNum, type, payload, length);
            }
        );

        webSocket.enableHeartbeat(
            15000,
            3000,
            2
        );

        started = true;

        Serial.printf(
            "[WS] Server started on port %u\n",
            WEBSOCKET_PORT
        );
    }

    void loop() {
        if (!started) return;

        webSocket.loop();
    }

private:
    WebSocketsServer webSocket{WEBSOCKET_PORT};

    const ControllerWiFiManager* wifiManager = nullptr;
    ControllerGpioManager* gpioManager = nullptr;

    bool started = false;

    static void handleGpioChange(
        void* context,
        const GpioPinState& state,
        uint8_t value,
        bool valueValid,
        bool modeChanged,
        bool valueChanged
    ) {
        auto* instance =
            static_cast<ControllerWebSocket*>(context);

        if (!instance) return;

        instance->sendGpioChanged(
            state,
            value,
            valueValid,
            modeChanged,
            valueChanged
        );
    }

    void sendGpioChanged(
        const GpioPinState& state,
        uint8_t value,
        bool valueValid,
        bool modeChanged,
        bool valueChanged
    ) {
        if (!started) return;

        JsonDocument doc;

        doc["event"] = "gpio_changed";

        JsonObject data = doc["data"].to<JsonObject>();

        data["gpio"] = state.gpio;
        data["mode"] =
            ControllerGpioManager::modeToString(state.mode);
        data["configured"] = state.configured;

        if (valueValid) {
            data["value"] = value;
        } else {
            data["value"] = nullptr;
        }

        data["mode_changed"] = modeChanged;
        data["value_changed"] = valueChanged;

        String json;
        serializeJson(doc, json);

        webSocket.broadcastTXT(json);

        Serial.printf("[WS] GPIO%u changed\n", state.gpio);
    }

    void handleEvent(
        uint8_t clientNum,
        WStype_t type,
        uint8_t* payload,
        size_t length
    ) {
        switch (type) {
            case WStype_CONNECTED:
                Serial.printf(
                    "[WS] Client %u connected\n",
                    clientNum
                );

                sendInitialState(clientNum);
                break;

            case WStype_DISCONNECTED:
                Serial.printf(
                    "[WS] Client %u disconnected\n",
                    clientNum
                );
                break;

            default:
                break;
        }
    }

    void sendGpioChanged(
        const GpioPinState& state,
        uint8_t value,
        bool valueValid,
        bool modeChanged,
        bool valueChanged
    ) {
        if (!started) return;

        JsonDocument doc;

        doc["event"] = "gpio_changed";

        JsonObject data = doc["data"].to<JsonObject>();

        data["gpio"] = state.gpio;
        data["mode"] =
            ControllerGpioManager::modeToString(state.mode);
        data["configured"] = state.configured;

        if (valueValid) {
            data["value"] = value;
        } else {
            data["value"] = nullptr;
        }

        data["mode_changed"] = modeChanged;
        data["value_changed"] = valueChanged;

        String json;
        serializeJson(doc, json);

        webSocket.broadcastTXT(json);

        Serial.printf(
            "[WS] GPIO%u changed\n",
            state.gpio
        );
    }

    void sendInitialState(uint8_t clientNum) {
        if (!wifiManager || !gpioManager) return;

        JsonDocument doc;

        doc["event"] = "initial_state";

        JsonObject data = doc["data"].to<JsonObject>();

        JsonObject system = data["system"].to<JsonObject>();

        system["device"] = DEVICE_NAME;
        system["firmware_version"] = FIRMWARE_VERSION;
        system["uptime_seconds"] = millis() / 1000;

        JsonObject wifi = system["wifi"].to<JsonObject>();

        const bool connected = wifiManager->isConnected();

        wifi["enabled"] = wifiManager->isEnabled();
        wifi["connected"] = connected;

        if (connected) {
            wifi["ip"] = wifiManager->localIP().toString();
            wifi["rssi_dbm"] = wifiManager->rssi();
        } else {
            wifi["ip"] = nullptr;
            wifi["rssi_dbm"] = nullptr;
        }

        JsonObject gpio = data["gpio"].to<JsonObject>();

        gpio["available_count"] = BOARD_PIN_COUNT;

        JsonArray pins = gpio["pins"].to<JsonArray>();

        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            GpioPinState state;

            if (!gpioManager->getPinState(
                BOARD_PINS[i].gpio,
                state
            )) {
                continue;
            }

            JsonObject pin = pins.add<JsonObject>();

            pin["gpio"] = state.gpio;

            pin["mode"] =
                ControllerGpioManager::modeToString(state.mode);

            pin["configured"] = state.configured;

            uint8_t value = 0;

            if (state.configured &&
                gpioManager->readPin(state.gpio, value)) {
                pin["value"] = value;
            } else {
                pin["value"] = nullptr;
            }
        }

        String json;
        serializeJson(doc, json);

        webSocket.sendTXT(clientNum, json);
    }
};

#endif // ESP32_C3_CONTROLLER_WEB_SOCKET_MANAGER_H