#ifndef ESP32_C3_CONTROLLER_ONBOARD_LED_MANAGER_H
#define ESP32_C3_CONTROLLER_ONBOARD_LED_MANAGER_H

#include <Arduino.h>
#include "GpioManager.h"

#define ONBOARD_LED_GPIO 8
#define ONBOARD_LED_INTERVAL_MS 250
#define ONBOARD_LED_BLINK_COUNT 4

class ControllerOnboardLed {
public:
    bool begin(ControllerGpioManager& gpio) {
        if (initialized) return true;

        gpioManager = &gpio;
        initialized = true;

        Serial.printf(
            "[LED] Onboard LED test manager initialized (GPIO%u).\n",
            ONBOARD_LED_GPIO
        );

        return true;
    }

    bool startTest() {
        if (!initialized || gpioManager == nullptr) {
            return false;
        }

        if (testing) {
            return false;
        }

        // Do not take over a GPIO configured by the user.
        if (gpioManager->isConfigured(ONBOARD_LED_GPIO) ||
            gpioManager->isRuntimeReserved(ONBOARD_LED_GPIO) ||
            isPinReserved(ONBOARD_LED_GPIO)) {
            return false;
        }

        if (!gpioManager->reservePin(ONBOARD_LED_GPIO)) {
            return false;
        }

        pinMode(ONBOARD_LED_GPIO, OUTPUT);
        digitalWrite(ONBOARD_LED_GPIO, HIGH);

        testing = true;
        currentLevel = HIGH;
        completedBlinks = 0;
        lastToggle = millis();

        Serial.println("[LED] GPIO8 test started.");

        return true;
    }

    void loop() {
        if (!testing) return;

        const unsigned long now = millis();

        if (now - lastToggle < ONBOARD_LED_INTERVAL_MS) {
            return;
        }

        lastToggle = now;

        currentLevel = !currentLevel;
        digitalWrite(ONBOARD_LED_GPIO, currentLevel);

        if (currentLevel == HIGH) {
            completedBlinks++;

            if (completedBlinks >= ONBOARD_LED_BLINK_COUNT) {
                finishTest();
            }
        }
    }

    bool isTesting() const {
        return testing;
    }

private:
    ControllerGpioManager* gpioManager = nullptr;

    bool initialized = false;
    bool testing = false;

    uint8_t currentLevel = HIGH;
    uint8_t completedBlinks = 0;

    unsigned long lastToggle = 0;

    void finishTest() {
        // Leave the pin in a safe high-impedance state.
        pinMode(ONBOARD_LED_GPIO, INPUT);

        if (gpioManager != nullptr) {
            gpioManager->releasePin(ONBOARD_LED_GPIO);
        }

        testing = false;

        Serial.println("[LED] GPIO8 test completed.");
    }
};

#endif