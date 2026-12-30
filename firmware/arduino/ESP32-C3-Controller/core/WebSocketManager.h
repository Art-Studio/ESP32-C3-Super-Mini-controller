#ifndef ESP32_C3_CONTROLLER_WEB_SOCKET_MANAGER_H
#define ESP32_C3_CONTROLLER_WEB_SOCKET_MANAGER_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include <WebSocketsServer.h>

#include "../config/Config.h"
#include "../config/Pins.h"

#include "WiFiManager.h"
#include "JsonHelpers.h"

#include "../modules/GpioManager.h"
#include "../modules/AdcManager.h"
#include "../modules/ExternalResetManager.h"
#include "../modules/PeripheralManager.h"

class ControllerWebSocket {
public:
    void begin(
        const ControllerWiFiManager& wifi,
        ControllerGpioManager& gpio,
        ControllerAdcManager& adc,
        ControllerExternalReset& reset,
        ControllerPeripheralManager& peripherals
    ){
        if (started) return;

        wifiManager = &wifi;
        gpioManager = &gpio;
        adcManager = &adc;
        externalReset = &reset;
        peripheralManager = &peripherals;

        peripheralManager->setChangeCallback(
            &ControllerWebSocket::handlePeripheralChange,
            this
        );

        gpioManager->setChangeCallback(
            &ControllerWebSocket::handleGpioChange,
            this
        );

        adcManager->setChangeCallback(
            &ControllerWebSocket::handleAdcChange,
            this
        );

        externalReset->setChangeCallback(
            &ControllerWebSocket::handleResetChange,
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
    ControllerAdcManager* adcManager = nullptr;
    ControllerExternalReset* externalReset = nullptr;
    ControllerPeripheralManager* peripheralManager = nullptr;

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

    static void handleResetChange(
        void* context,
        bool enabled,
        uint8_t gpio
    ) {
        auto* instance =
            static_cast<ControllerWebSocket*>(context);

        if (!instance) return;

        // Notify all connected clients about Reset state.
        instance->sendResetChanged(enabled, gpio);

        // Notify all clients about updated GPIO metadata.
        GpioPinState state;

        if (instance->gpioManager &&
            instance->gpioManager->getPinState(gpio, state)) {

            instance->sendGpioChanged(
                state,
                0,
                false,
                true,
                false
            );
        }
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

            case WStype_ERROR:
                Serial.printf(
                    "[WS] Client %u error\n",
                    clientNum
                );
                break;

            default:
                break;
        }
    }

    void sendResetChanged(
        bool enabled,
        uint8_t gpio
    ) {
        if (!started) return;

        JsonDocument doc;

        doc["event"] = "reset_changed";

        JsonObject data = doc["data"].to<JsonObject>();

        data["enabled"] = enabled;
        data["gpio"] = gpio;

        String json;
        serializeJson(doc, json);

        webSocket.broadcastTXT(json);

        Serial.printf(
            "[WS] External Software Reset: %s\n",
            enabled ? "Enabled" : "Disabled"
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

        const PinInfo* info = findBoardPin(state.gpio);
        const bool runtimeReserved =
            gpioManager &&
            gpioManager->isRuntimeReserved(state.gpio);

        if (info) {
            ControllerJson::appendPinMetadata(data, *info, runtimeReserved);
        }

        if (info && (info->reserved || runtimeReserved)) {
            data["value"] = nullptr;
        } else if (valueValid) {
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

    static void handleAdcChange(
        void* context,
        const AdcChannelState& state
    ) {
        auto* instance =
            static_cast<ControllerWebSocket*>(context);

        if (!instance) return;

        instance->sendAdcChanged(state);
    }

    void sendAdcChanged(
        const AdcChannelState& state
    ) {
        if (!started) return;

        JsonDocument doc;

        doc["event"] = "adc_changed";

        JsonObject data =
            doc["data"].to<JsonObject>();

        ControllerJson::appendAdcChannel(
            data,
            state
        );

        String json;
        serializeJson(doc, json);

        webSocket.broadcastTXT(json);
    }


    static void handlePeripheralChange(
        void* context,
        PeripheralEventType event,
        const PeripheralAssignment& assignment,
        const PeripheralRuntimeState& runtime
    ) {
        auto* instance = static_cast<ControllerWebSocket*>(context);
        if (instance) instance->sendPeripheralChanged(event, assignment, runtime);
    }

    static const char* peripheralEventToString(PeripheralEventType event) {
        switch (event) {
            case PeripheralEventType::ADDED: return "peripheral_added";
            case PeripheralEventType::REMOVED: return "peripheral_removed";
            case PeripheralEventType::CHANGED: return "peripheral_changed";
            case PeripheralEventType::VALUE_CHANGED: return "peripheral_value_changed";
            default: return "peripheral_changed";
        }
    }

    static void appendPeripheral(
        JsonObject target,
        const PeripheralAssignment& assignment,
        const PeripheralRuntimeState& runtime
    ) {
        // Keep owned String instances while adding fixed char buffers to the
        // ArduinoJson document. This mirrors the proven ADC name workaround
        // in JsonHelpers::appendAdcChannel and avoids corrupted UTF-8 frames.
        const String peripheralId(runtime.id);
        const String assignmentName(assignment.name);
        target["id"] = peripheralId;
        target["gpio"] = assignment.gpio;

        JsonObject config = target["assignment"].to<JsonObject>();
        config["gpio"] = assignment.gpio;
        config["type"] = peripheralTypeToString(assignment.type);
        config["name"] = assignmentName;
        config["enabled"] = assignment.enabled;
        JsonDocument settingsDocument;
        const DeserializationError settingsError =
            deserializeJson(settingsDocument, assignment.settingsJson);
        if (!settingsError && settingsDocument.is<JsonObject>()) {
            config["settings"] = settingsDocument.as<JsonObject>();
        } else {
            config["settings"].to<JsonObject>();
        }

        JsonObject state = target["runtime"].to<JsonObject>();
        state["status"] = peripheralLifecycleToString(runtime.status);
        if (runtime.errorCode[0]) {
            const String errorCode(runtime.errorCode);
            state["error_code"] = errorCode;
        } else {
            state["error_code"] = nullptr;
        }
        if (runtime.errorMessage[0]) {
            const String errorMessage(runtime.errorMessage);
            state["error_message"] = errorMessage;
        } else {
            state["error_message"] = nullptr;
        }
        state["value_valid"] = runtime.valueValid;
        if (runtime.valueValid) state["value"] = runtime.value;
        else state["value"] = nullptr;
        state["adc_valid"] = runtime.adcDataValid;
        if (runtime.adcDataValid) {
            state["adc_raw"] = runtime.adcRaw;
            state["adc_voltage_mv"] = runtime.adcVoltageMv;
        } else {
            state["adc_raw"] = nullptr;
            state["adc_voltage_mv"] = nullptr;
        }
        state["pwm_valid"] = runtime.pwmDataValid;
        if (runtime.pwmDataValid) {
            state["pwm_duty"] = runtime.pwmDuty;
            state["pwm_max_duty"] = runtime.pwmMaxDuty;
            state["pwm_frequency"] = runtime.pwmFrequency;
            state["pwm_resolution"] = runtime.pwmResolution;
        } else {
            state["pwm_duty"] = nullptr;
            state["pwm_max_duty"] = nullptr;
            state["pwm_frequency"] = nullptr;
            state["pwm_resolution"] = nullptr;
        }
    }

    void sendPeripheralChanged(
        PeripheralEventType event,
        const PeripheralAssignment& assignment,
        const PeripheralRuntimeState& runtime
    ) {
        if (!started) return;
        JsonDocument doc;
        doc["event"] = peripheralEventToString(event);
        JsonObject data = doc["data"].to<JsonObject>();
        appendPeripheral(data, assignment, runtime);
        String json;
        serializeJson(doc, json);
        webSocket.broadcastTXT(json);
    }

    void sendInitialState(uint8_t clientNum) {
        if (!wifiManager ||
            !gpioManager ||
            !adcManager ||
            !externalReset ||
            !peripheralManager) return;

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

        JsonObject reset = system["reset"].to<JsonObject>();

        reset["enabled"] = externalReset->isEnabled();
        reset["gpio"] = externalReset->getGpio();

        JsonObject gpio = data["gpio"].to<JsonObject>();

        gpio["available_count"] = BOARD_PIN_COUNT;

        JsonArray pins = gpio["pins"].to<JsonArray>();

        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            const PinInfo& info = BOARD_PINS[i];

            GpioPinState state;

            if (!gpioManager->getPinState(
                info.gpio,
                state
            )) {
                continue;
            }

            JsonObject pin = pins.add<JsonObject>();

            pin["gpio"] = state.gpio;

            pin["mode"] =
                ControllerGpioManager::modeToString(state.mode);

            pin["configured"] = state.configured;

            const bool runtimeReserved =
                gpioManager->isRuntimeReserved(state.gpio);

            ControllerJson::appendPinMetadata(pin, info, runtimeReserved);

            uint8_t value = 0;

            if (!info.reserved &&
                !runtimeReserved &&
                state.configured &&
                gpioManager->readPin(state.gpio, value)) {

                pin["value"] = value;

            } else {
                pin["value"] = nullptr;
            }
        }

        JsonObject adc = data["adc"].to<JsonObject>();

        adc["count"] = adcManager->getChannelCount();

        JsonArray channels =
            adc["channels"].to<JsonArray>();

        for (size_t i = 0;
            i < adcManager->getChannelCount();
            i++) {

            AdcChannelState state;

            if (!adcManager->getChannelState(i, state)) {
                continue;
            }

            JsonObject channel =
                channels.add<JsonObject>();

            ControllerJson::appendAdcChannel(
                channel,
                state
            );
        }

        JsonArray peripherals = data["peripherals"].to<JsonArray>();
        const PeripheralConfig& assignments = peripheralManager->getDesiredConfig();
        for (size_t i = 0; i < assignments.count; ++i) {
            const PeripheralAssignment& assignment = assignments.assignments[i];
            PeripheralRuntimeState runtime;
            if (!peripheralManager->getDeviceState(assignment.gpio, runtime)) {
                memset(&runtime, 0, sizeof(runtime));
                snprintf(runtime.id, sizeof(runtime.id), "gpio-%u",
                         static_cast<unsigned int>(assignment.gpio));
                runtime.gpio = assignment.gpio;
                runtime.type = assignment.type;
                runtime.status = PeripheralLifecycle::STOPPED;
                strncpy(runtime.name, assignment.name, sizeof(runtime.name) - 1);
            }
            JsonObject peripheral = peripherals.add<JsonObject>();
            appendPeripheral(peripheral, assignment, runtime);
        }

        String json;
        serializeJson(doc, json);

        webSocket.sendTXT(clientNum, json);
    }
};

#endif // ESP32_C3_CONTROLLER_WEB_SOCKET_MANAGER_H