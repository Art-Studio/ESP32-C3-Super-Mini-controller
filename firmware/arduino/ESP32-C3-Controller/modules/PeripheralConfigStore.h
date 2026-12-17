#ifndef ESP32_C3_CONTROLLER_PERIPHERAL_CONFIG_STORE_H
#define ESP32_C3_CONTROLLER_PERIPHERAL_CONFIG_STORE_H

#include <Arduino.h>
#include <Preferences.h>
#include <ArduinoJson.h>
#include <string.h>

#include "../config/Config.h"
#include "../config/Pins.h"
#include "PeripheralConfig.h"

#define PERIPHERAL_CONFIG_NAMESPACE "peripheral-config"
#define PERIPHERAL_CONFIG_VERSION_KEY "version"
#define PERIPHERAL_CONFIG_DATA_KEY "config"
#define PERIPHERAL_CONFIG_JSON_MAX_LENGTH 3072

enum class PeripheralConfigLoadResult : uint8_t {
    OK,
    EMPTY,
    NOT_INITIALIZED,
    INVALID_VERSION,
    INVALID_JSON,
    INVALID_STRUCTURE,
    INVALID_ASSIGNMENT
};

class ControllerPeripheralConfigStore {
public:
    bool begin() {
        if (initialized) return true;

        if (!preferences.begin(PERIPHERAL_CONFIG_NAMESPACE, false)) {
            Serial.println("[PeripheralConfig] NVS initialization failed.");
            return false;
        }

        initialized = true;
        Serial.println("[PeripheralConfig] Store initialized.");
        return true;
    }

    bool isInitialized() const {
        return initialized;
    }

    PeripheralConfigLoadResult load(PeripheralConfig& config) {
        config.clear();

        if (!initialized) {
            return PeripheralConfigLoadResult::NOT_INITIALIZED;
        }

        if (!preferences.isKey(PERIPHERAL_CONFIG_DATA_KEY)) {
            return PeripheralConfigLoadResult::EMPTY;
        }

        if (!preferences.isKey(PERIPHERAL_CONFIG_VERSION_KEY)) {
            Serial.println("[PeripheralConfig] Version key is missing.");
            return PeripheralConfigLoadResult::INVALID_VERSION;
        }

        const uint16_t storedVersion =
            preferences.getUShort(PERIPHERAL_CONFIG_VERSION_KEY, 0);

        if (storedVersion != PERIPHERAL_CONFIG_SCHEMA_VERSION) {
            Serial.printf(
                "[PeripheralConfig] Unsupported schema version: %u\n",
                storedVersion
            );
            return PeripheralConfigLoadResult::INVALID_VERSION;
        }

        const String json = preferences.getString(PERIPHERAL_CONFIG_DATA_KEY, "");
        if (json.length() == 0 ||
            json.length() >= PERIPHERAL_CONFIG_JSON_MAX_LENGTH) {
            return PeripheralConfigLoadResult::INVALID_JSON;
        }

        JsonDocument document;
        const DeserializationError error = deserializeJson(document, json);

        if (error) {
            Serial.printf(
                "[PeripheralConfig] JSON parse failed: %s\n",
                error.c_str()
            );
            return PeripheralConfigLoadResult::INVALID_JSON;
        }

        if (!document["version"].is<uint16_t>() ||
            document["version"].as<uint16_t>() !=
                PERIPHERAL_CONFIG_SCHEMA_VERSION ||
            !document["assignments"].is<JsonArray>()) {
            return PeripheralConfigLoadResult::INVALID_STRUCTURE;
        }

        JsonArrayConst items = document["assignments"].as<JsonArrayConst>();

        if (items.size() > PERIPHERAL_MAX_ASSIGNMENTS) {
            return PeripheralConfigLoadResult::INVALID_STRUCTURE;
        }

        PeripheralConfig candidate;
        candidate.clear();

        for (JsonVariantConst item : items) {
            if (!item.is<JsonObjectConst>()) {
                return PeripheralConfigLoadResult::INVALID_ASSIGNMENT;
            }

            if (!item["gpio"].is<uint8_t>() ||
                !item["type"].is<const char*>() ||
                !item["name"].is<const char*>() ||
                !item["enabled"].is<bool>() ||
                !item["settings"].is<JsonObjectConst>()) {
                return PeripheralConfigLoadResult::INVALID_ASSIGNMENT;
            }

            PeripheralAssignment assignment;
            assignment.gpio = item["gpio"].as<uint8_t>();

            if (!peripheralTypeFromString(
                item["type"].as<const char*>(),
                assignment.type
            )) {
                return PeripheralConfigLoadResult::INVALID_ASSIGNMENT;
            }

            const char* name = item["name"].as<const char*>();
            const size_t nameLength = strlen(name);

            if (nameLength == 0 ||
                nameLength > PERIPHERAL_NAME_MAX_LENGTH) {
                return PeripheralConfigLoadResult::INVALID_ASSIGNMENT;
            }

            memcpy(assignment.name, name, nameLength + 1);
            assignment.enabled = item["enabled"].as<bool>();

            const size_t settingsLength = serializeJson(
                item["settings"],
                assignment.settingsJson,
                sizeof(assignment.settingsJson)
            );

            if (settingsLength == 0 ||
                settingsLength >= sizeof(assignment.settingsJson)) {
                return PeripheralConfigLoadResult::INVALID_ASSIGNMENT;
            }

            if (!validateAssignment(assignment, candidate)) {
                return PeripheralConfigLoadResult::INVALID_ASSIGNMENT;
            }

            candidate.assignments[candidate.count++] = assignment;
        }

        config = candidate;
        return config.count == 0
            ? PeripheralConfigLoadResult::EMPTY
            : PeripheralConfigLoadResult::OK;
    }

    bool save(const PeripheralConfig& config) {
        if (!initialized) return false;

        if (config.schemaVersion != PERIPHERAL_CONFIG_SCHEMA_VERSION ||
            config.count > PERIPHERAL_MAX_ASSIGNMENTS) {
            Serial.println("[PeripheralConfig] Invalid config header.");
            return false;
        }

        PeripheralConfig validated;
        validated.clear();

        for (size_t i = 0; i < config.count; i++) {
            if (!validateAssignment(config.assignments[i], validated)) {
                Serial.printf(
                    "[PeripheralConfig] Invalid assignment at index %u.\n",
                    static_cast<unsigned int>(i)
                );
                return false;
            }

            validated.assignments[validated.count++] = config.assignments[i];
        }

        JsonDocument document;
        document["version"] = PERIPHERAL_CONFIG_SCHEMA_VERSION;

        JsonArray items = document["assignments"].to<JsonArray>();

        for (size_t i = 0; i < validated.count; i++) {
            const PeripheralAssignment& assignment =
                validated.assignments[i];

            JsonObject item = items.add<JsonObject>();
            item["gpio"] = assignment.gpio;
            item["type"] = peripheralTypeToString(assignment.type);
            item["name"] = assignment.name;
            item["enabled"] = assignment.enabled;

            JsonDocument settingsDocument;
            const DeserializationError settingsError = deserializeJson(
                settingsDocument,
                assignment.settingsJson
            );

            if (settingsError ||
                !settingsDocument.is<JsonObject>()) {
                return false;
            }

            item["settings"].set(
                settingsDocument.as<JsonObjectConst>()
            );
        }

        String json;
        json.reserve(PERIPHERAL_CONFIG_JSON_MAX_LENGTH);

        const size_t serializedLength = serializeJson(document, json);

        if (serializedLength == 0 ||
            serializedLength >= PERIPHERAL_CONFIG_JSON_MAX_LENGTH) {
            Serial.println("[PeripheralConfig] Serialized config is too large.");
            return false;
        }

        // The schema version is constant for this implementation. Write the
        // payload first; the separate version key remains compatible with the
        // documented NVS layout.
        const size_t written = preferences.putString(
            PERIPHERAL_CONFIG_DATA_KEY,
            json
        );

        if (written == 0) {
            Serial.println("[PeripheralConfig] NVS config write failed.");
            return false;
        }

        if (preferences.putUShort(
            PERIPHERAL_CONFIG_VERSION_KEY,
            PERIPHERAL_CONFIG_SCHEMA_VERSION
        ) != sizeof(uint16_t)) {
            Serial.println("[PeripheralConfig] NVS version write failed.");
            return false;
        }

        Serial.printf(
            "[PeripheralConfig] Saved %u assignment(s).\n",
            static_cast<unsigned int>(validated.count)
        );

        return true;
    }

    bool clear() {
        if (!initialized) return false;

        const bool dataRemoved =
            !preferences.isKey(PERIPHERAL_CONFIG_DATA_KEY) ||
            preferences.remove(PERIPHERAL_CONFIG_DATA_KEY);

        const bool versionRemoved =
            !preferences.isKey(PERIPHERAL_CONFIG_VERSION_KEY) ||
            preferences.remove(PERIPHERAL_CONFIG_VERSION_KEY);

        return dataRemoved && versionRemoved;
    }

private:
    Preferences preferences;
    bool initialized = false;

    bool validateAssignment(
        const PeripheralAssignment& assignment,
        const PeripheralConfig& alreadyValidated
    ) const {
        if (!isBoardPinExposed(assignment.gpio) ||
            isPinReserved(assignment.gpio)) {
            return false;
        }

        if (alreadyValidated.findByGpio(assignment.gpio) >= 0) {
            return false;
        }

        const size_t nameLength = strnlen(
            assignment.name,
            sizeof(assignment.name)
        );

        if (nameLength == 0 ||
            nameLength > PERIPHERAL_NAME_MAX_LENGTH) {
            return false;
        }

        if (assignment.settingsJson[0] == '\0' ||
            strnlen(
                assignment.settingsJson,
                sizeof(assignment.settingsJson)
            ) >= sizeof(assignment.settingsJson)) {
            return false;
        }

        JsonDocument settingsDocument;
        const DeserializationError error = deserializeJson(
            settingsDocument,
            assignment.settingsJson
        );

        if (error || !settingsDocument.is<JsonObject>()) {
            return false;
        }

        // Reject enum values not represented by the supported schema.
        switch (assignment.type) {
            case PeripheralType::DIGITAL_INPUT:
            case PeripheralType::DIGITAL_OUTPUT:
            case PeripheralType::DIGITAL_INPUT_PULLUP:
            case PeripheralType::DIGITAL_INPUT_PULLDOWN:
            case PeripheralType::ADC:
            case PeripheralType::PWM:
                return true;
            default:
                return false;
        }
    }
};

#endif // ESP32_C3_CONTROLLER_PERIPHERAL_CONFIG_STORE_H
