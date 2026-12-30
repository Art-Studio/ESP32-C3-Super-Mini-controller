#ifndef ESP32_C3_CONTROLLER_PERIPHERAL_CONFIG_H
#define ESP32_C3_CONTROLLER_PERIPHERAL_CONFIG_H

#include <Arduino.h>
#include <string.h>

#include "../config/Pins.h"

static constexpr uint16_t PERIPHERAL_CONFIG_SCHEMA_VERSION = 1;
static constexpr size_t PERIPHERAL_MAX_ASSIGNMENTS = BOARD_PIN_COUNT;
static constexpr size_t PERIPHERAL_NAME_MAX_LENGTH = 32;
static constexpr size_t PERIPHERAL_SETTINGS_JSON_MAX_LENGTH = 128;

enum class PeripheralType : uint8_t {
    DIGITAL_INPUT,
    DIGITAL_OUTPUT,
    DIGITAL_OUTPUT_OPEN_DRAIN,
    DIGITAL_INPUT_PULLUP,
    DIGITAL_INPUT_PULLDOWN,
    ADC,
    PWM
};

static inline const char* peripheralTypeToString(PeripheralType type) {
    switch (type) {
        case PeripheralType::DIGITAL_INPUT:          return "INPUT";
        case PeripheralType::DIGITAL_OUTPUT:         return "OUTPUT";
        case PeripheralType::DIGITAL_OUTPUT_OPEN_DRAIN: return "OUTPUT_OPEN_DRAIN";
        case PeripheralType::DIGITAL_INPUT_PULLUP:   return "INPUT_PULLUP";
        case PeripheralType::DIGITAL_INPUT_PULLDOWN: return "INPUT_PULLDOWN";
        case PeripheralType::ADC:            return "ADC";
        case PeripheralType::PWM:            return "PWM";
        default:                             return "UNKNOWN";
    }
}

static inline bool peripheralTypeFromString(
    const char* value,
    PeripheralType& type
) {
    if (value == nullptr) return false;

    if (strcmp(value, "INPUT") == 0) {
        type = PeripheralType::DIGITAL_INPUT;
    } else if (strcmp(value, "OUTPUT") == 0) {
        type = PeripheralType::DIGITAL_OUTPUT;
    } else if (strcmp(value, "OUTPUT_OPEN_DRAIN") == 0) {
        type = PeripheralType::DIGITAL_OUTPUT_OPEN_DRAIN;
    } else if (strcmp(value, "INPUT_PULLUP") == 0) {
        type = PeripheralType::DIGITAL_INPUT_PULLUP;
    } else if (strcmp(value, "INPUT_PULLDOWN") == 0) {
        type = PeripheralType::DIGITAL_INPUT_PULLDOWN;
    } else if (strcmp(value, "ADC") == 0) {
        type = PeripheralType::ADC;
    } else if (strcmp(value, "PWM") == 0) {
        type = PeripheralType::PWM;
    } else {
        return false;
    }

    return true;
}

struct PeripheralAssignment {
    uint8_t gpio = 0;
    PeripheralType type = PeripheralType::DIGITAL_INPUT;
    char name[PERIPHERAL_NAME_MAX_LENGTH + 1] = {};
    bool enabled = true;

    // Kept as compact JSON so type-specific settings can evolve without
    // changing this common storage record. Must contain a JSON object.
    char settingsJson[PERIPHERAL_SETTINGS_JSON_MAX_LENGTH] = "{}";
};

struct PeripheralConfig {
    uint16_t schemaVersion = PERIPHERAL_CONFIG_SCHEMA_VERSION;
    size_t count = 0;
    PeripheralAssignment assignments[PERIPHERAL_MAX_ASSIGNMENTS] = {};

    void clear() {
        schemaVersion = PERIPHERAL_CONFIG_SCHEMA_VERSION;
        count = 0;
        memset(assignments, 0, sizeof(assignments));

        for (size_t i = 0; i < PERIPHERAL_MAX_ASSIGNMENTS; i++) {
            assignments[i].enabled = true;
            strcpy(assignments[i].settingsJson, "{}");
        }
    }

    int findByGpio(uint8_t gpio) const {
        for (size_t i = 0; i < count; i++) {
            if (assignments[i].gpio == gpio) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
};

#endif // ESP32_C3_CONTROLLER_PERIPHERAL_CONFIG_H
