#ifndef ESP32_C3_CONTROLLER_GPIO_MANAGER_H
#define ESP32_C3_CONTROLLER_GPIO_MANAGER_H

#include <Arduino.h>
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

class ControllerGpioManager {
public:
    void begin() {
        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            pinStates[i].gpio = BOARD_PINS[i].gpio;
            pinStates[i].mode = GpioMode::UNCONFIGURED;
            pinStates[i].configured = false;
        }

        Serial.println("[GPIO] Manager initialized.");
        Serial.printf(
            "[GPIO] Available pins: %u\n",
            static_cast<unsigned int>(BOARD_PIN_COUNT)
        );
    }

    bool configurePin(uint8_t gpio, GpioMode mode) {
        const int index = findPinIndex(gpio);

        if (index < 0 || mode == GpioMode::UNCONFIGURED) {
            return false;
        }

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

        Serial.printf("[GPIO] GPIO%u configured.\n", gpio);

        return true;
    }

    bool writePin(uint8_t gpio, bool value) {
        const int index = findPinIndex(gpio);

        if (index < 0) return false;

        if (!pinStates[index].configured ||
            pinStates[index].mode != GpioMode::MODE_OUTPUT) {
            return false;
        }

        digitalWrite(gpio, value ? HIGH : LOW);

        return true;
    }

    bool readPin(uint8_t gpio, uint8_t& value) const {
        const int index = findPinIndex(gpio);

        if (index < 0) return false;

        if (!pinStates[index].configured) {
            return false;
        }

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
