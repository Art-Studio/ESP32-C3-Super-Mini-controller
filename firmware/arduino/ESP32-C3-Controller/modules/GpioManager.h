#ifndef ESP32_C3_CONTROLLER_GPIO_MANAGER_H
#define ESP32_C3_CONTROLLER_GPIO_MANAGER_H

#include <Arduino.h>

#include "../config/Config.h"
#include "../config/Pins.h"

enum class GpioMode : uint8_t {
    UNCONFIGURED,
    MODE_INPUT,
    MODE_OUTPUT,
    MODE_INPUT_PULLUP,
    MODE_INPUT_PULLDOWN
};

// Runtime owner category. PERIPHERAL instances are distinguished by ownerId.
enum class GpioOwner : uint8_t {
    NONE,
    EXTERNAL_RESET,
    ADC,
    DEEP_SLEEP,
    ONBOARD_LED,
    PERIPHERAL
};

static inline const char* gpioOwnerToString(GpioOwner owner) {
    switch (owner) {
        case GpioOwner::EXTERNAL_RESET: return "EXTERNAL_RESET";
        case GpioOwner::ADC:            return "ADC";
        case GpioOwner::DEEP_SLEEP:     return "DEEP_SLEEP";
        case GpioOwner::ONBOARD_LED:    return "ONBOARD_LED";
        case GpioOwner::PERIPHERAL:     return "PERIPHERAL";
        default:                       return "NONE";
    }
}

struct GpioPinState {
    uint8_t gpio;
    GpioMode mode;
    bool configured;
};

typedef void (*GpioChangeCallback)(
    void* context,
    const GpioPinState& state,
    uint8_t value,
    bool valueValid,
    bool modeChanged,
    bool valueChanged
);

class ControllerGpioManager {
public:
    void begin() {
        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            pinOwners[i] = GpioOwner::NONE;
            pinOwnerIds[i] = 0;

            pinStates[i].gpio = BOARD_PINS[i].gpio;
            pinStates[i].mode = GpioMode::UNCONFIGURED;
            pinStates[i].configured = false;

            lastValues[i] = 0;
            valueValid[i] = false;
        }

        lastUpdate = millis();

        Serial.println("[GPIO] Manager initialized.");
        Serial.printf(
            "[GPIO] Available pins: %u\n",
            static_cast<unsigned int>(BOARD_PIN_COUNT)
        );

        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            if (BOARD_PINS[i].reserved) {
                Serial.printf(
                    "[GPIO] GPIO%u reserved: %s\n",
                    BOARD_PINS[i].gpio,
                    BOARD_PINS[i].function
                );
            }
        }
    }

    void setChangeCallback(GpioChangeCallback callback, void* context) {
        changeCallback = callback;
        callbackContext = context;
    }

    void pollChanges() {
        const unsigned long now = millis();
        if (now - lastUpdate < GPIO_UPDATE_INTERVAL_MS) return;
        lastUpdate = now;

        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            if (!pinStates[i].configured ||
                pinStates[i].mode == GpioMode::MODE_OUTPUT) {
                continue;
            }

            uint8_t value = 0;
            if (!readPin(pinStates[i].gpio, value)) continue;

            if (!valueValid[i] || lastValues[i] != value) {
                const bool changed =
                    valueValid[i] && lastValues[i] != value;

                lastValues[i] = value;
                valueValid[i] = true;

                if (changed) notifyChange(i, value, false, true);
            }
        }
    }

    // Atomically acquire a GPIO for a specific owner. ownerId distinguishes
    // multiple instances of the same owner category (notably PERIPHERAL).
    bool acquirePin(
        uint8_t gpio,
        GpioOwner owner,
        uint16_t ownerId = 0
    ) {
        if (owner == GpioOwner::NONE ||
            !isBoardPinExposed(gpio) ||
            isPinReserved(gpio)) {
            return false;
        }

        const int index = findPinIndex(gpio);
        if (index < 0) return false;

        if (pinOwners[index] != GpioOwner::NONE ||
            pinStates[index].configured) {
            return false;
        }

        pinOwners[index] = owner;
        pinOwnerIds[index] = ownerId;

        pinStates[index].configured = false;
        pinStates[index].mode = GpioMode::UNCONFIGURED;
        valueValid[index] = false;

        return true;
    }

    // Only the exact current owner may release the GPIO.
    bool releasePin(
        uint8_t gpio,
        GpioOwner owner,
        uint16_t ownerId = 0
    ) {
        const int index = findPinIndex(gpio);
        if (index < 0 ||
            owner == GpioOwner::NONE ||
            pinOwners[index] != owner ||
            pinOwnerIds[index] != ownerId) {
            return false;
        }

        pinMode(gpio, INPUT);

        pinOwners[index] = GpioOwner::NONE;
        pinOwnerIds[index] = 0;

        pinStates[index].configured = false;
        pinStates[index].mode = GpioMode::UNCONFIGURED;
        valueValid[index] = false;

        return true;
    }

    bool isOwnedBy(
        uint8_t gpio,
        GpioOwner owner,
        uint16_t ownerId = 0
    ) const {
        const int index = findPinIndex(gpio);
        return index >= 0 &&
            owner != GpioOwner::NONE &&
            pinOwners[index] == owner &&
            pinOwnerIds[index] == ownerId;
    }

    GpioOwner getPinOwner(uint8_t gpio) const {
        const int index = findPinIndex(gpio);
        return index >= 0 ? pinOwners[index] : GpioOwner::NONE;
    }

    uint16_t getPinOwnerId(uint8_t gpio) const {
        const int index = findPinIndex(gpio);
        return index >= 0 ? pinOwnerIds[index] : 0;
    }

    // Compatibility query for existing REST/WebSocket code.
    bool isRuntimeReserved(uint8_t gpio) const {
        return getPinOwner(gpio) != GpioOwner::NONE;
    }

    bool configurePin(uint8_t gpio, GpioMode mode) {
        if (isPinReserved(gpio) || isRuntimeReserved(gpio)) {
            Serial.printf(
                "[GPIO] GPIO%u is reserved. Configuration rejected.\n",
                gpio
            );
            return false;
        }

        const int index = findPinIndex(gpio);
        if (index < 0 || mode == GpioMode::UNCONFIGURED) return false;

        const bool modeChanged =
            !pinStates[index].configured ||
            pinStates[index].mode != mode;

        switch (mode) {
            case GpioMode::MODE_INPUT:
                pinMode(gpio, INPUT);
                break;
            case GpioMode::MODE_OUTPUT:
                digitalWrite(gpio, LOW);
                pinMode(gpio, OUTPUT);
                break;
            case GpioMode::MODE_INPUT_PULLUP:
                pinMode(gpio, INPUT_PULLUP);
                break;
            case GpioMode::MODE_INPUT_PULLDOWN:
                pinMode(gpio, INPUT_PULLDOWN);
                break;
            default:
                return false;
        }

        pinStates[index].mode = mode;
        pinStates[index].configured = true;

        uint8_t value = 0;
        const bool valid = readPin(gpio, value);
        const bool valueChanged =
            valid && valueValid[index] && lastValues[index] != value;

        if (valid) {
            lastValues[index] = value;
            valueValid[index] = true;
        } else {
            valueValid[index] = false;
        }

        if (modeChanged || valueChanged) {
            notifyChange(index, value, modeChanged, valueChanged);
        }

        Serial.printf("[GPIO] GPIO%u configured.\n", gpio);
        return true;
    }

    bool writePin(uint8_t gpio, bool value) {
        if (isPinReserved(gpio) || isRuntimeReserved(gpio)) return false;

        const int index = findPinIndex(gpio);
        if (index < 0 ||
            !pinStates[index].configured ||
            pinStates[index].mode != GpioMode::MODE_OUTPUT) {
            return false;
        }

        const uint8_t newValue = value ? HIGH : LOW;
        const bool valueChanged =
            !valueValid[index] || lastValues[index] != newValue;

        digitalWrite(gpio, newValue);
        lastValues[index] = newValue;
        valueValid[index] = true;

        if (valueChanged) notifyChange(index, newValue, false, true);
        return true;
    }

    bool readPin(uint8_t gpio, uint8_t& value) const {
        if (isPinReserved(gpio) || isRuntimeReserved(gpio)) return false;

        const int index = findPinIndex(gpio);
        if (index < 0 || !pinStates[index].configured) return false;

        value = digitalRead(gpio);
        return true;
    }

    bool getPinState(uint8_t gpio, GpioPinState& state) const {
        const int index = findPinIndex(gpio);
        if (index < 0) return false;
        state = pinStates[index];
        return true;
    }

    bool isConfigured(uint8_t gpio) const {
        const int index = findPinIndex(gpio);
        return index >= 0 && pinStates[index].configured;
    }

    static const char* modeToString(GpioMode mode) {
        switch (mode) {
            case GpioMode::MODE_INPUT:         return "INPUT";
            case GpioMode::MODE_OUTPUT:        return "OUTPUT";
            case GpioMode::MODE_INPUT_PULLUP:  return "INPUT_PULLUP";
            case GpioMode::MODE_INPUT_PULLDOWN:return "INPUT_PULLDOWN";
            default:                           return "UNCONFIGURED";
        }
    }

private:
    GpioPinState pinStates[BOARD_PIN_COUNT];
    uint8_t lastValues[BOARD_PIN_COUNT];
    GpioOwner pinOwners[BOARD_PIN_COUNT] = {};
    uint16_t pinOwnerIds[BOARD_PIN_COUNT] = {};
    bool valueValid[BOARD_PIN_COUNT];

    GpioChangeCallback changeCallback = nullptr;
    void* callbackContext = nullptr;
    unsigned long lastUpdate = 0;

    void notifyChange(
        size_t index,
        uint8_t value,
        bool modeChanged,
        bool valueChanged
    ) {
        if (changeCallback == nullptr) return;

        changeCallback(
            callbackContext,
            pinStates[index],
            value,
            true,
            modeChanged,
            valueChanged
        );
    }

    int findPinIndex(uint8_t gpio) const {
        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            if (pinStates[i].gpio == gpio) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }
};

#endif // ESP32_C3_CONTROLLER_GPIO_MANAGER_H
