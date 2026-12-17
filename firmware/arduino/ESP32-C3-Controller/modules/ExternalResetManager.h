#ifndef ESP32_C3_CONTROLLER_EXTERNAL_RESET_MANAGER_H
#define ESP32_C3_CONTROLLER_EXTERNAL_RESET_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>

#include "../config/Config.h"
#include "GpioManager.h"

#define EXTERNAL_RESET_GPIO 0
#define EXTERNAL_RESET_DEBOUNCE_MS 50
#define EXTERNAL_RESET_NAMESPACE "external-reset"

class ControllerExternalReset {
public:
    bool begin(ControllerGpioManager& gpio) {
        if (initialized) return true;
        gpioManager = &gpio;

        if (!preferences.begin(EXTERNAL_RESET_NAMESPACE, false)) {
            Serial.println("[Reset] NVS initialization failed.");
            return false;
        }

        enabled = preferences.getBool("enabled", true);
        if (!applyState(enabled)) {
            Serial.println("[Reset] Initialization failed.");
            return false;
        }

        initialized = true;
        Serial.printf(
            "[Reset] External Software Reset: %s\n",
            enabled ? "Enabled" : "Disabled"
        );
        return true;
    }

    void loop() {
        if (!initialized || !enabled) return;

        const unsigned long now = millis();
        const bool rawState = digitalRead(EXTERNAL_RESET_GPIO);

        if (rawState != lastRawState) {
            lastRawState = rawState;
            lastDebounceTime = now;
        }

        if (now - lastDebounceTime < EXTERNAL_RESET_DEBOUNCE_MS) return;

        if (stableState != lastRawState) {
            stableState = lastRawState;
            if (stableState == LOW) {
                Serial.println("[Reset] External reset requested.");
                delay(20);
                ESP.restart();
            }
        }
    }

    bool setEnabled(bool value) {
        if (!initialized || enabled == value) return initialized;
        if (!applyState(value)) return false;

        if (!preferences.putBool("enabled", value)) {
            applyState(enabled);
            return false;
        }

        enabled = value;
        if (changeCallback) {
            changeCallback(callbackContext, enabled, EXTERNAL_RESET_GPIO);
        }

        Serial.printf(
            "[Reset] External Software Reset: %s\n",
            enabled ? "Enabled" : "Disabled"
        );
        return true;
    }

    bool isEnabled() const { return enabled; }
    uint8_t getGpio() const { return EXTERNAL_RESET_GPIO; }

    using ChangeCallback = void (*)(void*, bool, uint8_t);

    void setChangeCallback(ChangeCallback callback, void* context) {
        changeCallback = callback;
        callbackContext = context;
    }

private:
    ControllerGpioManager* gpioManager = nullptr;
    ChangeCallback changeCallback = nullptr;
    void* callbackContext = nullptr;
    Preferences preferences;
    bool initialized = false;
    bool enabled = true;
    bool lastRawState = HIGH;
    bool stableState = HIGH;
    unsigned long lastDebounceTime = 0;

    bool applyState(bool value) {
        if (gpioManager == nullptr) return false;

        if (value) {
            const GpioOwner currentOwner =
                gpioManager->getPinOwner(EXTERNAL_RESET_GPIO);

            // Idempotent when this manager already owns the pin. Never
            // silently take GPIO0 from another system/peripheral owner.
            if (currentOwner == GpioOwner::NONE) {
                if (!gpioManager->acquirePin(
                    EXTERNAL_RESET_GPIO,
                    GpioOwner::EXTERNAL_RESET
                )) {
                    return false;
                }
            } else if (currentOwner != GpioOwner::EXTERNAL_RESET) {
                return false;
            }

            pinMode(EXTERNAL_RESET_GPIO, INPUT_PULLUP);
            lastRawState = digitalRead(EXTERNAL_RESET_GPIO);
            stableState = lastRawState;
            lastDebounceTime = millis();
        } else {
            if (gpioManager->isOwnedBy(
                EXTERNAL_RESET_GPIO,
                GpioOwner::EXTERNAL_RESET
            )) {
                if (!gpioManager->releasePin(
                    EXTERNAL_RESET_GPIO,
                    GpioOwner::EXTERNAL_RESET
                )) {
                    return false;
                }
            }
        }

        return true;
    }
};

#endif
