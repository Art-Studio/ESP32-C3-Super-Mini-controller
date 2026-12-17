#ifndef ESP32_C3_CONTROLLER_JSON_HELPERS_H
#define ESP32_C3_CONTROLLER_JSON_HELPERS_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "../config/Pins.h"
#include "../modules/AdcManager.h"

namespace ControllerJson {

    template <typename TServer>
    void sendDocument(TServer& server, int status, JsonDocument& doc) {
        String payload;
        serializeJson(doc, payload);
        server.send(status, "application/json", payload);
    }

    template <typename TServer>
    void sendRootError(TServer& server, int status, const char* message) {
        JsonDocument doc;
        doc["error"] = message;
        sendDocument(server, status, doc);
    }

    template <typename TServer>
    void sendLegacyResult(TServer& server, int status, bool success, const char* message) {
        JsonDocument doc;
        doc["success"] = success;
        doc["message"] = message;
        sendDocument(server, status, doc);
    }

    template <typename TServer>
    void sendError(TServer& server, int status, const char* code, const char* message) {
        JsonDocument doc;
        doc["success"] = false;
        JsonObject error = doc["error"].to<JsonObject>();
        error["code"] = code;
        error["message"] = message;
        sendDocument(server, status, doc);
    }

    inline void appendPinMetadata(
        JsonObject target,
        const PinInfo& pin,
        bool runtimeReserved
    ) {
        target["label"] = pin.label;
        target["flags"] = pin.flags;
        target["recommended"] = pin.recommended;
        target["reserved"] = pin.reserved || runtimeReserved;

        if (runtimeReserved) {
            target["function"] = "System function";
            target["restriction"] = "Temporarily reserved by a system function.";
        } else {
            target["function"] = pin.function;
            target["restriction"] = pin.restriction;
        }
    }

    inline void appendAdcChannel(
        JsonObject target,
        const AdcChannelState& state
    ) {
        target["gpio"] = state.gpio;
        target["channel"] = state.channel;

        const String channelName(state.name);
        target["name"] = channelName;

        target["raw"] = state.raw;
        target["voltage_mv"] = state.voltageMv;
        target["valid"] = state.valid;
    }

} // namespace ControllerJson

#endif // ESP32_C3_CONTROLLER_JSON_HELPERS_H
