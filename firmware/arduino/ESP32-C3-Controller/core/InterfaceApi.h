#ifndef ESP32_C3_CONTROLLER_INTERFACE_API_H
#define ESP32_C3_CONTROLLER_INTERFACE_API_H

#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <string.h>

#include "../config/Pins.h"
#include "../modules/InterfaceConfig.h"
#include "../modules/InterfaceConfigStore.h"
#include "../modules/InterfaceResourceManager.h"
#include "JsonHelpers.h"

// Configuration CRUD only. This class reserves GPIO/controller resources,
// but deliberately does not initialize Wire, SPI or Serial1 hardware.
class ControllerInterfaceApi {
public:
    void begin(WebServer& webServer,
               InterfaceConfig& config,
               ControllerInterfaceConfigStore& store,
               ControllerInterfaceResourceManager& resources) {
        server = &webServer;
        interfaceConfig = &config;
        configStore = &store;
        resourceManager = &resources;

        restoreEnabledResources();

        server->on("/api/interfaces", HTTP_GET, [this]() { sendList(); });
        server->on("/api/interfaces", HTTP_POST, [this]() { createInterface(); });
    }

    bool handleNotFound(WebServer& webServer) {
        if (!server || !interfaceConfig || !configStore || !resourceManager)
            return false;

        const String uri = webServer.uri();
        const String prefix = "/api/interfaces/";
        if (!uri.startsWith(prefix)) return false;

        const String resource = uri.substring(prefix.length());
        const int slash = resource.indexOf('/');
        const String id = slash < 0 ? resource : resource.substring(0, slash);
        const String action = slash < 0 ? "" : resource.substring(slash + 1);

        if (findIndex(id) < 0) {
            sendError(404, "INTERFACE_NOT_FOUND", "Unknown interface ID.");
            return true;
        }

        if (action.length() == 0 && webServer.method() == HTTP_GET) {
            sendOne(id);
            return true;
        }
        if (action.length() == 0 && webServer.method() == HTTP_PUT) {
            updateInterface(id);
            return true;
        }
        if (action.length() == 0 && webServer.method() == HTTP_DELETE) {
            deleteInterface(id);
            return true;
        }
        if (action == "enabled" && webServer.method() == HTTP_PUT) {
            updateEnabled(id);
            return true;
        }

        if (action.length() == 0 || action == "enabled") {
            sendError(405, "METHOD_NOT_ALLOWED", "Method not allowed for this interface endpoint.");
        } else {
            sendError(404, "NOT_FOUND", "Interface endpoint not found.");
        }
        return true;
    }

private:
    WebServer* server = nullptr;
    InterfaceConfig* interfaceConfig = nullptr;
    ControllerInterfaceConfigStore* configStore = nullptr;
    ControllerInterfaceResourceManager* resourceManager = nullptr;

    void sendError(int status, const char* code, const char* message) {
        ControllerJson::sendError(*server, status, code, message);
    }

    int findIndex(const String& id) const {
        for (size_t i = 0; i < interfaceConfig->count; ++i) {
            if (id == interfaceConfigId(interfaceConfig->records[i].type))
                return static_cast<int>(i);
        }
        return -1;
    }

    bool parseRequest(InterfaceConfigRecord& record) {
        const String body = server->arg("plain");
        if (body.length() == 0 || body.length() >= INTERFACE_CONFIG_JSON_MAX_LENGTH) {
            sendError(413, "REQUEST_TOO_LARGE", "Configuration JSON must be smaller than 2048 bytes.");
            return false;
        }

        JsonDocument request;
        const DeserializationError error = deserializeJson(request, body);
        if (error || !request.is<JsonObject>() ||
            !request["type"].is<const char*>() ||
            !request["enabled"].is<bool>() ||
            !request["pins"].is<JsonObject>() ||
            !request["settings"].is<JsonObject>()) {
            sendError(400, "INVALID_CONFIGURATION",
                      "Expected type, enabled, pins and settings in a JSON object.");
            return false;
        }

        if (!interfaceConfigTypeFromString(request["type"].as<const char*>(), record.type)) {
            sendError(400, "INVALID_INTERFACE_TYPE", "Supported types are I2C, SPI and UART.");
            return false;
        }

        if (request.containsKey("id") &&
            (!request["id"].is<const char*>() ||
             strcmp(request["id"].as<const char*>(), interfaceConfigId(record.type)) != 0)) {
            sendError(400, "INVALID_INTERFACE_ID", "ID does not match the selected interface type.");
            return false;
        }

        record.configured = true;
        record.enabled = request["enabled"].as<bool>();

        JsonObjectConst pins = request["pins"].as<JsonObjectConst>();
        JsonObjectConst settings = request["settings"].as<JsonObjectConst>();

        if (record.type == InterfaceConfigType::I2C) {
            if (!readPin(pins, "sda", record.sda, false) ||
                !readPin(pins, "scl", record.scl, false) ||
                !readU32(settings, "frequency_hz", record.i2cFrequencyHz)) {
                sendError(400, "INVALID_I2C_CONFIGURATION",
                          "I2C requires valid sda/scl pins and frequency_hz.");
                return false;
            }
        } else if (record.type == InterfaceConfigType::SPI) {
            if (!readPin(pins, "sclk", record.sclk, false) ||
                !readPin(pins, "mosi", record.mosi, false) ||
                !readPin(pins, "miso", record.miso, true) ||
                !readPin(pins, "cs", record.cs, false) ||
                !readPin(pins, "dc", record.dc, true) ||
                !readPin(pins, "reset", record.reset, true) ||
                !readU32(settings, "frequency_hz", record.spiFrequencyHz) ||
                !settings["mode"].is<uint8_t>() ||
                !settings["msb_first"].is<bool>()) {
                sendError(400, "INVALID_SPI_CONFIGURATION",
                          "SPI requires sclk/mosi/cs, optional miso/dc/reset, frequency_hz, mode and msb_first.");
                return false;
            }
            record.spiMode = settings["mode"].as<uint8_t>();
            record.spiMsbFirst = settings["msb_first"].as<bool>();
        } else {
            if (!readPin(pins, "tx", record.tx, false) ||
                !readPin(pins, "rx", record.rx, false) ||
                !readU32(settings, "baud_rate", record.baudRate) ||
                !settings["data_bits"].is<uint8_t>() ||
                !settings["stop_bits"].is<uint8_t>() ||
                !settings["parity"].is<const char*>()) {
                sendError(400, "INVALID_UART_CONFIGURATION",
                          "UART1 requires tx/rx pins, baud_rate, data_bits, parity and stop_bits.");
                return false;
            }
            record.dataBits = settings["data_bits"].as<uint8_t>();
            record.stopBits = settings["stop_bits"].as<uint8_t>();
            const char* parity = settings["parity"].as<const char*>();
            if (strcmp(parity, "none") == 0) record.parity = InterfaceParity::NONE;
            else if (strcmp(parity, "even") == 0) record.parity = InterfaceParity::EVEN;
            else if (strcmp(parity, "odd") == 0) record.parity = InterfaceParity::ODD;
            else {
                sendError(400, "INVALID_UART_PARITY", "parity must be none, even or odd.");
                return false;
            }
        }

        if (!validateInterfaceConfigRecord(record)) {
            sendError(400, "INVALID_PIN_MAPPING_OR_SETTINGS",
                      "Pins must be exposed, distinct and not permanently reserved; settings are out of range.");
            return false;
        }
        return true;
    }

    static bool readPin(JsonObjectConst object, const char* key,
                        uint8_t& value, bool optional) {
        if (!object.containsKey(key)) {
            if (optional) {
                value = INTERFACE_PIN_NONE;
                return true;
            }
            return false;
        }
        if (!object[key].is<uint8_t>()) return false;
        value = object[key].as<uint8_t>();
        return optional && value == INTERFACE_PIN_NONE
            ? true : isValidInterfacePin(value);
    }

    static bool readU32(JsonObjectConst object, const char* key, uint32_t& value) {
        if (!object[key].is<uint32_t>()) return false;
        value = object[key].as<uint32_t>();
        return true;
    }

    static InterfaceResourceType resourceType(InterfaceConfigType type) {
        switch (type) {
            case InterfaceConfigType::I2C: return InterfaceResourceType::I2C;
            case InterfaceConfigType::SPI: return InterfaceResourceType::SPI;
            default: return InterfaceResourceType::UART;
        }
    }

    static uint8_t controllerFor(InterfaceConfigType type) {
        switch (type) {
            case InterfaceConfigType::I2C: return 0;
            case InterfaceConfigType::SPI: return 2;
            default: return 1;
        }
    }

    static size_t collectPins(const InterfaceConfigRecord& record, uint8_t* pins) {
        size_t count = 0;
        if (record.type == InterfaceConfigType::I2C) {
            pins[count++] = record.sda;
            pins[count++] = record.scl;
        } else if (record.type == InterfaceConfigType::SPI) {
            pins[count++] = record.sclk;
            pins[count++] = record.mosi;
            if (record.miso != INTERFACE_PIN_NONE) pins[count++] = record.miso;
            pins[count++] = record.cs;
            if (record.dc != INTERFACE_PIN_NONE) pins[count++] = record.dc;
            if (record.reset != INTERFACE_PIN_NONE) pins[count++] = record.reset;
        } else {
            pins[count++] = record.tx;
            pins[count++] = record.rx;
        }
        return count;
    }

    bool reserveRecord(const InterfaceConfigRecord& record) {
        uint8_t pins[6] = {};
        const size_t count = collectPins(record, pins);
        const InterfaceResourceDefinition definition = {
            interfaceConfigId(record.type),
            resourceType(record.type),
            controllerFor(record.type),
            pins,
            count
        };
        return resourceManager->reserve(definition);
    }

    void releaseAllResources() {
        const char* ids[] = {"i2c-0", "spi-0", "uart-1"};
        for (const char* id : ids) {
            InterfaceResourceSnapshot snapshot;
            if (resourceManager->get(id, snapshot))
                resourceManager->release(id);
        }
    }

    bool reserveEnabled(const InterfaceConfig& config) {
        for (size_t i = 0; i < config.count; ++i) {
            if (config.records[i].enabled && !reserveRecord(config.records[i]))
                return false;
        }
        return true;
    }

    bool commitConfig(const InterfaceConfig& candidate) {
        if (!validateInterfaceConfig(candidate)) {
            sendError(409, "INTERFACE_RESOURCE_CONFLICT",
                      "Enabled interfaces contain overlapping GPIO mappings.");
            return false;
        }

        const InterfaceConfig previous = *interfaceConfig;
        releaseAllResources();

        if (!reserveEnabled(candidate)) {
            releaseAllResources();
            reserveEnabled(previous);
            sendError(409, "GPIO_OR_CONTROLLER_BUSY",
                      "One or more GPIOs or interface controllers are already owned.");
            return false;
        }

        if (!configStore->save(candidate)) {
            releaseAllResources();
            reserveEnabled(previous);
            sendError(500, "INTERFACE_CONFIG_SAVE_FAILED",
                      "NVS persistence failed; previous resource reservations were restored.");
            return false;
        }

        *interfaceConfig = candidate;
        return true;
    }

    void restoreEnabledResources() {
        for (size_t i = 0; i < interfaceConfig->count; ++i) {
            const InterfaceConfigRecord& record = interfaceConfig->records[i];
            if (!record.enabled) continue;
            if (!reserveRecord(record)) {
                Serial.printf("[InterfaceConfig] Resource reservation failed for %s.\n",
                              interfaceConfigId(record.type));
            } else {
                Serial.printf("[InterfaceConfig] Resources reserved for %s.\n",
                              interfaceConfigId(record.type));
            }
        }
    }

    void appendRecord(JsonObject target, const InterfaceConfigRecord& record) {
        target["id"] = interfaceConfigId(record.type);
        target["type"] = interfaceConfigTypeToString(record.type);
        target["enabled"] = record.enabled;

        JsonObject pins = target["pins"].to<JsonObject>();
        JsonObject settings = target["settings"].to<JsonObject>();
        if (record.type == InterfaceConfigType::I2C) {
            pins["sda"] = record.sda;
            pins["scl"] = record.scl;
            settings["frequency_hz"] = record.i2cFrequencyHz;
        } else if (record.type == InterfaceConfigType::SPI) {
            pins["sclk"] = record.sclk;
            pins["mosi"] = record.mosi;
            if (record.miso != INTERFACE_PIN_NONE) pins["miso"] = record.miso;
            pins["cs"] = record.cs;
            if (record.dc != INTERFACE_PIN_NONE) pins["dc"] = record.dc;
            if (record.reset != INTERFACE_PIN_NONE) pins["reset"] = record.reset;
            settings["frequency_hz"] = record.spiFrequencyHz;
            settings["mode"] = record.spiMode;
            settings["msb_first"] = record.spiMsbFirst;
        } else {
            pins["tx"] = record.tx;
            pins["rx"] = record.rx;
            settings["baud_rate"] = record.baudRate;
            settings["data_bits"] = record.dataBits;
            settings["parity"] = record.parity == InterfaceParity::EVEN ? "even" :
                record.parity == InterfaceParity::ODD ? "odd" : "none";
            settings["stop_bits"] = record.stopBits;
        }

        InterfaceResourceSnapshot snapshot;
        const bool reserved = resourceManager->get(interfaceConfigId(record.type), snapshot);
        JsonObject runtime = target["runtime"].to<JsonObject>();
        runtime["resource_reserved"] = reserved;
        runtime["hardware_started"] = false;
        runtime["status"] = reserved ? "reserved" : (record.enabled ? "resource_unavailable" : "disabled");
    }

    void sendList() {
        JsonDocument response;
        response["success"] = true;
        response["version"] = INTERFACE_CONFIG_SCHEMA_VERSION;
        response["count"] = interfaceConfig->count;
        JsonArray items = response["interfaces"].to<JsonArray>();
        for (size_t i = 0; i < interfaceConfig->count; ++i)
            appendRecord(items.add<JsonObject>(), interfaceConfig->records[i]);
        ControllerJson::sendDocument(*server, 200, response);
    }

    void sendOne(const String& id) {
        const int index = findIndex(id);
        if (index < 0) {
            sendError(404, "INTERFACE_NOT_FOUND", "Unknown interface ID.");
            return;
        }
        JsonDocument response;
        response["success"] = true;
        appendRecord(response["interface"].to<JsonObject>(),
                     interfaceConfig->records[index]);
        ControllerJson::sendDocument(*server, 200, response);
    }

    void createInterface() {
        InterfaceConfigRecord record;
        if (!parseRequest(record)) return;
        if (findIndex(interfaceConfigId(record.type)) >= 0) {
            sendError(409, "INTERFACE_ALREADY_EXISTS", "This interface is already configured.");
            return;
        }
        if (interfaceConfig->count >= INTERFACE_CONFIG_MAX_COUNT) {
            sendError(409, "INTERFACE_LIMIT_REACHED", "Maximum interface configuration count reached.");
            return;
        }
        InterfaceConfig candidate = *interfaceConfig;
        candidate.records[candidate.count++] = record;
        if (commitConfig(candidate)) sendList();
    }

    void updateInterface(const String& id) {
        InterfaceConfigRecord record;
        if (!parseRequest(record)) return;
        if (id != interfaceConfigId(record.type)) {
            sendError(400, "INTERFACE_ID_TYPE_MISMATCH", "The URL ID and body type do not match.");
            return;
        }
        const int index = findIndex(id);
        if (index < 0) return;
        InterfaceConfig candidate = *interfaceConfig;
        candidate.records[index] = record;
        if (commitConfig(candidate)) sendOne(id);
    }

    void deleteInterface(const String& id) {
        const int index = findIndex(id);
        if (index < 0) return;
        InterfaceConfig candidate = *interfaceConfig;
        for (size_t i = static_cast<size_t>(index); i + 1 < candidate.count; ++i)
            candidate.records[i] = candidate.records[i + 1];
        --candidate.count;
        candidate.records[candidate.count] = InterfaceConfigRecord{};
        if (commitConfig(candidate)) {
            JsonDocument response;
            response["success"] = true;
            response["deleted"] = id;
            ControllerJson::sendDocument(*server, 200, response);
        }
    }

    void updateEnabled(const String& id) {
        const String body = server->arg("plain");
        JsonDocument request;
        if (body.length() == 0 || body.length() >= 128 ||
            deserializeJson(request, body) || !request["enabled"].is<bool>()) {
            sendError(400, "INVALID_ENABLED", "Expected JSON body with boolean enabled.");
            return;
        }
        const int index = findIndex(id);
        if (index < 0) return;
        InterfaceConfig candidate = *interfaceConfig;
        candidate.records[index].enabled = request["enabled"].as<bool>();
        if (commitConfig(candidate)) sendOne(id);
    }
};

#endif // ESP32_C3_CONTROLLER_INTERFACE_API_H
