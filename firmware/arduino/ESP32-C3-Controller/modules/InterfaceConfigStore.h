#ifndef ESP32_C3_CONTROLLER_INTERFACE_CONFIG_STORE_H
#define ESP32_C3_CONTROLLER_INTERFACE_CONFIG_STORE_H

#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <string.h>

#include "../config/Config.h"
#include "InterfaceConfig.h"

#define INTERFACE_CONFIG_NAMESPACE "bus-cfg"
#define INTERFACE_CONFIG_VERSION_KEY "version"
#define INTERFACE_CONFIG_DATA_KEY "config"

enum class InterfaceConfigLoadResult : uint8_t {
    OK,
    EMPTY,
    NOT_INITIALIZED,
    INVALID_VERSION,
    INVALID_JSON,
    INVALID_STRUCTURE,
    INVALID_RECORD
};

class ControllerInterfaceConfigStore {
public:
    bool begin() {
        if (initialized) return true;
        if (!preferences.begin(INTERFACE_CONFIG_NAMESPACE, false)) {
            Serial.println("[InterfaceConfig] NVS initialization failed.");
            return false;
        }
        initialized = true;
        Serial.println("[InterfaceConfig] Store initialized.");
        return true;
    }

    bool isInitialized() const { return initialized; }

    InterfaceConfigLoadResult load(InterfaceConfig& config) {
        config.clear();
        if (!initialized) return InterfaceConfigLoadResult::NOT_INITIALIZED;
        if (!preferences.isKey(INTERFACE_CONFIG_DATA_KEY))
            return InterfaceConfigLoadResult::EMPTY;
        if (!preferences.isKey(INTERFACE_CONFIG_VERSION_KEY))
            return InterfaceConfigLoadResult::INVALID_VERSION;

        if (preferences.getUShort(INTERFACE_CONFIG_VERSION_KEY, 0) !=
            INTERFACE_CONFIG_SCHEMA_VERSION)
            return InterfaceConfigLoadResult::INVALID_VERSION;

        const String json = preferences.getString(INTERFACE_CONFIG_DATA_KEY, "");
        if (json.length() == 0 ||
            json.length() >= INTERFACE_CONFIG_JSON_MAX_LENGTH)
            return InterfaceConfigLoadResult::INVALID_JSON;

        JsonDocument document;
        if (deserializeJson(document, json))
            return InterfaceConfigLoadResult::INVALID_JSON;

        if (!document["version"].is<uint16_t>() ||
            document["version"].as<uint16_t>() != INTERFACE_CONFIG_SCHEMA_VERSION ||
            !document["interfaces"].is<JsonArray>())
            return InterfaceConfigLoadResult::INVALID_STRUCTURE;

        JsonArrayConst items = document["interfaces"].as<JsonArrayConst>();
        if (items.size() > INTERFACE_CONFIG_MAX_COUNT)
            return InterfaceConfigLoadResult::INVALID_STRUCTURE;

        InterfaceConfig candidate;
        candidate.clear();
        for (JsonVariantConst item : items) {
            if (!item.is<JsonObjectConst>() ||
                !item["id"].is<const char*>() ||
                !item["type"].is<const char*>() ||
                !item["enabled"].is<bool>() ||
                !item["pins"].is<JsonObjectConst>() ||
                !item["settings"].is<JsonObjectConst>())
                return InterfaceConfigLoadResult::INVALID_RECORD;

            InterfaceConfigType type;
            if (!interfaceConfigTypeFromString(item["type"], type) ||
                strcmp(item["id"].as<const char*>(), interfaceConfigId(type)) != 0 ||
                candidate.findByType(type) >= 0)
                return InterfaceConfigLoadResult::INVALID_RECORD;

            InterfaceConfigRecord record;
            record.configured = true;
            record.type = type;
            record.enabled = item["enabled"].as<bool>();

            JsonObjectConst pins = item["pins"].as<JsonObjectConst>();
            JsonObjectConst settings = item["settings"].as<JsonObjectConst>();

            if (type == InterfaceConfigType::I2C) {
                if (!readPin(pins, "sda", record.sda, false) ||
                    !readPin(pins, "scl", record.scl, false) ||
                    !readU32(settings, "frequency_hz", record.i2cFrequencyHz))
                    return InterfaceConfigLoadResult::INVALID_RECORD;
            } else if (type == InterfaceConfigType::SPI) {
                if (!readPin(pins, "sclk", record.sclk, false) ||
                    !readPin(pins, "mosi", record.mosi, false) ||
                    !readPin(pins, "miso", record.miso, true) ||
                    !readPin(pins, "cs", record.cs, false) ||
                    !readPin(pins, "dc", record.dc, true) ||
                    !readPin(pins, "reset", record.reset, true) ||
                    !readU32(settings, "frequency_hz", record.spiFrequencyHz) ||
                    !settings["mode"].is<uint8_t>() ||
                    !settings["msb_first"].is<bool>())
                    return InterfaceConfigLoadResult::INVALID_RECORD;
                record.spiMode = settings["mode"].as<uint8_t>();
                record.spiMsbFirst = settings["msb_first"].as<bool>();
            } else {
                if (!readPin(pins, "tx", record.tx, false) ||
                    !readPin(pins, "rx", record.rx, false) ||
                    !readU32(settings, "baud_rate", record.baudRate) ||
                    !settings["data_bits"].is<uint8_t>() ||
                    !settings["stop_bits"].is<uint8_t>() ||
                    !settings["parity"].is<const char*>())
                    return InterfaceConfigLoadResult::INVALID_RECORD;
                record.dataBits = settings["data_bits"].as<uint8_t>();
                record.stopBits = settings["stop_bits"].as<uint8_t>();
                const char* parity = settings["parity"].as<const char*>();
                if (strcmp(parity, "none") == 0) record.parity = InterfaceParity::NONE;
                else if (strcmp(parity, "even") == 0) record.parity = InterfaceParity::EVEN;
                else if (strcmp(parity, "odd") == 0) record.parity = InterfaceParity::ODD;
                else return InterfaceConfigLoadResult::INVALID_RECORD;
            }

            if (!validateInterfaceConfigRecord(record))
                return InterfaceConfigLoadResult::INVALID_RECORD;
            candidate.records[candidate.count++] = record;
        }

        if (!validateInterfaceConfig(candidate))
            return InterfaceConfigLoadResult::INVALID_RECORD;
        config = candidate;
        return config.count == 0 ? InterfaceConfigLoadResult::EMPTY
                                 : InterfaceConfigLoadResult::OK;
    }

    bool save(const InterfaceConfig& config) {
        if (!initialized || !validateInterfaceConfig(config)) {
            Serial.println("[InterfaceConfig] Refusing invalid configuration.");
            return false;
        }

        JsonDocument document;
        document["version"] = INTERFACE_CONFIG_SCHEMA_VERSION;
        JsonArray interfaces = document["interfaces"].to<JsonArray>();

        for (size_t i = 0; i < config.count; ++i) {
            const InterfaceConfigRecord& record = config.records[i];
            JsonObject item = interfaces.add<JsonObject>();
            item["id"] = interfaceConfigId(record.type);
            item["type"] = interfaceConfigTypeToString(record.type);
            item["enabled"] = record.enabled;
            JsonObject pins = item["pins"].to<JsonObject>();
            JsonObject settings = item["settings"].to<JsonObject>();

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
                settings["stop_bits"] = record.stopBits;
                settings["parity"] = record.parity == InterfaceParity::EVEN ? "even" :
                    record.parity == InterfaceParity::ODD ? "odd" : "none";
            }
        }

        String json;
        json.reserve(INTERFACE_CONFIG_JSON_MAX_LENGTH);
        const size_t length = serializeJson(document, json);
        if (length == 0 || length >= INTERFACE_CONFIG_JSON_MAX_LENGTH) {
            Serial.println("[InterfaceConfig] Serialized configuration is too large.");
            return false;
        }

        if (preferences.putString(INTERFACE_CONFIG_DATA_KEY, json) == 0) {
            Serial.println("[InterfaceConfig] NVS data write failed.");
            return false;
        }
        if (preferences.putUShort(INTERFACE_CONFIG_VERSION_KEY,
                INTERFACE_CONFIG_SCHEMA_VERSION) != sizeof(uint16_t)) {
            Serial.println("[InterfaceConfig] NVS version write failed.");
            return false;
        }
        return true;
    }

    bool clear() {
        if (!initialized) return false;
        const bool dataRemoved =
            !preferences.isKey(INTERFACE_CONFIG_DATA_KEY) ||
            preferences.remove(INTERFACE_CONFIG_DATA_KEY);
        const bool versionRemoved =
            !preferences.isKey(INTERFACE_CONFIG_VERSION_KEY) ||
            preferences.remove(INTERFACE_CONFIG_VERSION_KEY);
        return dataRemoved && versionRemoved;
    }

private:
    Preferences preferences;
    bool initialized = false;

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

    static bool readU32(JsonObjectConst object, const char* key,
                        uint32_t& value) {
        if (!object[key].is<uint32_t>()) return false;
        value = object[key].as<uint32_t>();
        return true;
    }
};

#endif // ESP32_C3_CONTROLLER_INTERFACE_CONFIG_STORE_H
