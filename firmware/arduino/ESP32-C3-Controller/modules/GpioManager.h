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
            runtimeReserved[i] = false;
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

    void setChangeCallback(
        GpioChangeCallback callback,
        void* context
    ) {
        changeCallback = callback;
        callbackContext = context;
    }

    void pollChanges() {
        const unsigned long now = millis();

        if (now - lastUpdate < GPIO_UPDATE_INTERVAL_MS) {
            return;
        }

        lastUpdate = now;

        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            if (!pinStates[i].configured) {
                continue;
            }

            if (pinStates[i].mode == GpioMode::MODE_OUTPUT) {
                continue;
            }

            uint8_t value = 0;

            if (!readPin(pinStates[i].gpio, value)) {
                continue;
            }

            if (!valueValid[i] || lastValues[i] != value) {
                const bool changed =
                    valueValid[i] && lastValues[i] != value;

                lastValues[i] = value;
                valueValid[i] = true;

                if (changed) {
                    notifyChange(i, value, false, true);
                }
            }
        }
    }

    bool reservePin(uint8_t gpio) {
        if (!isBoardPinExposed(gpio) || isPinReserved(gpio)) {
            return false;
        }

        const int index = findPinIndex(gpio);

        if (index < 0) return false;

        if (runtimeReserved[index]) {
            return true;
        }

        runtimeReserved[index] = true;

        pinStates[index].configured = false;
        pinStates[index].mode = GpioMode::UNCONFIGURED;

        valueValid[index] = false;

        return true;
    }

    bool releasePin(uint8_t gpio) {
        const int index = findPinIndex(gpio);

        if (index < 0 || !runtimeReserved[index]) {
            return false;
        }

        runtimeReserved[index] = false;

        pinStates[index].configured = false;
        pinStates[index].mode = GpioMode::UNCONFIGURED;

        valueValid[index] = false;

        pinMode(gpio, INPUT);

        return true;
    }

    bool isRuntimeReserved(uint8_t gpio) const {
        const int index = findPinIndex(gpio);

        return index >= 0 && runtimeReserved[index];
    }

    bool configurePin(uint8_t gpio, GpioMode mode) {
        // Hardware-reserved pins cannot be configured.
        if (isPinReserved(gpio) || isRuntimeReserved(gpio)) {
            Serial.printf(
                "[GPIO] GPIO%u is reserved. Configuration rejected.\n",
                gpio
            );

            return false;
        }

        const int index = findPinIndex(gpio);

        if (index < 0 || mode == GpioMode::UNCONFIGURED) {
            return false;
        }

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
            valid &&
            valueValid[index] &&
            lastValues[index] != value;

        if (valid) {
            lastValues[index] = value;
            valueValid[index] = true;
        } else {
            valueValid[index] = false;
        }

        if (modeChanged || valueChanged) {
            notifyChange(
                index,
                value,
                modeChanged,
                valueChanged
            );
        }

        Serial.printf("[GPIO] GPIO%u configured.\n", gpio);

        return true;
    }

    bool writePin(uint8_t gpio, bool value) {
        // Reserved pins cannot be written.
        if (isPinReserved(gpio) || isRuntimeReserved(gpio)) {
            return false;
        }

        const int index = findPinIndex(gpio);

        if (index < 0) {
            return false;
        }

        if (!pinStates[index].configured ||
            pinStates[index].mode != GpioMode::MODE_OUTPUT) {
            return false;
        }

        const uint8_t newValue = value ? HIGH : LOW;

        const bool valueChanged =
            !valueValid[index] ||
            lastValues[index] != newValue;

        digitalWrite(gpio, newValue);

        lastValues[index] = newValue;
        valueValid[index] = true;

        if (valueChanged) {
            notifyChange(
                index,
                newValue,
                false,
                true
            );
        }

        return true;
    }

    bool readPin(uint8_t gpio, uint8_t& value) const {
        // Reserved pins are not available through GPIO read operations.
        if (isPinReserved(gpio) || isRuntimeReserved(gpio)) {
            return false;
        }

        const int index = findPinIndex(gpio);

        if (index < 0) {
            return false;
        }

        if (!pinStates[index].configured) {
            return false;
        }

        value = digitalRead(gpio);

        return true;
    }

    bool getPinState(uint8_t gpio, GpioPinState& state) const {
        const int index = findPinIndex(gpio);

        if (index < 0) {
            return false;
        }

        state = pinStates[index];

        return true;
    }

    bool isConfigured(uint8_t gpio) const {
        const int index = findPinIndex(gpio);

        return index >= 0 && pinStates[index].configured;
    }

    static const char* modeToString(GpioMode mode) {
        switch (mode) {
            case GpioMode::MODE_INPUT:
                return "INPUT";

            case GpioMode::MODE_OUTPUT:
                return "OUTPUT";

            case GpioMode::MODE_INPUT_PULLUP:
                return "INPUT_PULLUP";

            case GpioMode::MODE_INPUT_PULLDOWN:
                return "INPUT_PULLDOWN";

            default:
                return "UNCONFIGURED";
        }
    }

private:
    GpioPinState pinStates[BOARD_PIN_COUNT];

    uint8_t lastValues[BOARD_PIN_COUNT];
    bool runtimeReserved[BOARD_PIN_COUNT] = {};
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
        if (changeCallback == nullptr) {
            return;
        }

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