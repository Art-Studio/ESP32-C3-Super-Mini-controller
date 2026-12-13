#ifndef ESP32_C3_CONTROLLER_JSON_HELPERS_H
#define ESP32_C3_CONTROLLER_JSON_HELPERS_H

#include <Arduino.h>
#include <ArduinoJson.h>
#include "../config/Pins.h"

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
        target["function"] = "External Software Reset";
        target["restriction"] = "Reserved for External Software Reset on GPIO10.";
    } else {
        target["function"] = pin.function;
        target["restriction"] = pin.restriction;
    }
}

} // namespace ControllerJson

#endif // ESP32_C3_CONTROLLER_JSON_HELPERS_H
