#ifndef ESP32_C3_CONTROLLER_EXTERNAL_RESET_MANAGER_H
#define ESP32_C3_CONTROLLER_EXTERNAL_RESET_MANAGER_H

#include <Arduino.h>
#include <Preferences.h>

#define EXTERNAL_RESET_GPIO 0
#define EXTERNAL_RESET_DEBOUNCE_MS 50
#define EXTERNAL_RESET_NAMESPACE "external-reset"

// Owns only persistent External Reset settings and the reset action. GPIO
// acquisition, configuration, polling and release belong to PeripheralManager.
class ControllerExternalReset {
public:
    bool begin() {
        if (initialized) return true;
        if (!preferences.begin(EXTERNAL_RESET_NAMESPACE, false)) {
            Serial.println("[Reset] NVS initialization failed.");
            return false;
        }
        enabled = preferences.getBool("enabled", true);
        gpio = preferences.getUChar("gpio", EXTERNAL_RESET_GPIO);
        initialized = true;
        Serial.printf("[Reset] External Software Reset: %s on GPIO%u\n",
                      enabled ? "Enabled" : "Disabled", gpio);
        return true;
    }

    bool saveConfiguration(bool nextEnabled, uint8_t nextGpio) {
        if (!initialized) return false;
        const bool oldEnabled = enabled;
        const uint8_t oldGpio = gpio;
        if (preferences.putBool("enabled", nextEnabled) == 0 ||
            preferences.putUChar("gpio", nextGpio) == 0) {
            preferences.putBool("enabled", oldEnabled);
            preferences.putUChar("gpio", oldGpio);
            return false;
        }
        enabled = nextEnabled;
        gpio = nextGpio;
        return true;
    }

    bool isEnabled() const { return enabled; }
    uint8_t getGpio() const { return gpio; }
    bool isInitialized() const { return initialized; }

    void requestRestart() {
        Serial.println("[Reset] External reset requested.");
        delay(20);
        ESP.restart();
    }

    using ChangeCallback = void (*)(void*, bool, uint8_t);
    void setChangeCallback(ChangeCallback callback, void* context) {
        changeCallback = callback;
        callbackContext = context;
    }
    void notifyChanged() {
        if (changeCallback) changeCallback(callbackContext, enabled, gpio);
    }

private:
    Preferences preferences;
    bool initialized = false;
    bool enabled = true;
    uint8_t gpio = EXTERNAL_RESET_GPIO;
    ChangeCallback changeCallback = nullptr;
    void* callbackContext = nullptr;
};

#endif
