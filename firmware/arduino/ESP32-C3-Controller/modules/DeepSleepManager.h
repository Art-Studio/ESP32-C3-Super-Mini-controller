#ifndef ESP32_C3_CONTROLLER_DEEP_SLEEP_MANAGER_H
#define ESP32_C3_CONTROLLER_DEEP_SLEEP_MANAGER_H

#include <Arduino.h>
#include <driver/gpio.h>
#include <esp_sleep.h>

#include "GpioManager.h"

#define DEEP_SLEEP_GPIO 0
#define DEEP_SLEEP_MIN_SECONDS 1

class ControllerDeepSleep {
public:
    bool begin(ControllerGpioManager& gpio) {
        if (initialized) return true;
        gpioManager = &gpio;

        if (!esp_sleep_is_valid_wakeup_gpio(
            static_cast<gpio_num_t>(DEEP_SLEEP_GPIO)
        )) {
            Serial.println("[DeepSleep] GPIO0 is not a valid wake-up pin.");
            return false;
        }

        initialized = true;
        Serial.println("[DeepSleep] Manager initialized.");
        Serial.println("[DeepSleep] GPIO wake-up: GPIO0 LOW.");
        Serial.println("[DeepSleep] Timer wake-up: available.");
        return true;
    }

    bool enter(uint64_t durationSeconds) {
        if (!initialized || gpioManager == nullptr) {
            Serial.println("[DeepSleep] Manager is not initialized.");
            return false;
        }
        if (durationSeconds < DEEP_SLEEP_MIN_SECONDS) {
            Serial.println("[DeepSleep] Invalid sleep duration.");
            return false;
        }
        if (durationSeconds > UINT64_MAX / 1000000ULL) {
            Serial.println("[DeepSleep] Sleep duration overflow.");
            return false;
        }

        const uint64_t durationUs = durationSeconds * 1000000ULL;
        const GpioOwner currentOwner =
            gpioManager->getPinOwner(DEEP_SLEEP_GPIO);

        // External Reset already configures GPIO0 as INPUT_PULLUP. Deep Sleep
        // may use that same physical input, but must not take or release it.
        const bool sharedWithExternalReset =
            currentOwner == GpioOwner::EXTERNAL_RESET;

        bool acquiredByDeepSleep = false;

        if (!sharedWithExternalReset) {
            if (currentOwner != GpioOwner::NONE ||
                !gpioManager->acquirePin(
                    DEEP_SLEEP_GPIO,
                    GpioOwner::DEEP_SLEEP
                )) {
                Serial.println("[DeepSleep] GPIO0 is owned by another manager.");
                return false;
            }
            acquiredByDeepSleep = true;
        }

        pinMode(DEEP_SLEEP_GPIO, INPUT_PULLUP);

        if (digitalRead(DEEP_SLEEP_GPIO) == LOW) {
            Serial.println(
                "[DeepSleep] Release GPIO0 button before sleeping."
            );
            releaseIfAcquired(acquiredByDeepSleep);
            return false;
        }

        const esp_err_t timerResult =
            esp_sleep_enable_timer_wakeup(durationUs);

        if (timerResult != ESP_OK) {
            Serial.printf(
                "[DeepSleep] Timer configuration failed: %s\n",
                esp_err_to_name(timerResult)
            );
            releaseIfAcquired(acquiredByDeepSleep);
            return false;
        }

        const esp_err_t gpioResult =
            esp_sleep_enable_gpio_wakeup_on_hp_periph_powerdown(
                1ULL << DEEP_SLEEP_GPIO,
                ESP_GPIO_WAKEUP_GPIO_LOW
            );

        if (gpioResult != ESP_OK) {
            Serial.printf(
                "[DeepSleep] GPIO wake-up configuration failed: %s\n",
                esp_err_to_name(gpioResult)
            );
            releaseIfAcquired(acquiredByDeepSleep);
            return false;
        }

        Serial.println("[DeepSleep] Entering Deep Sleep...");
        Serial.printf(
            "[DeepSleep] Timer: %llu seconds\n",
            static_cast<unsigned long long>(durationSeconds)
        );
        Serial.println("[DeepSleep] GPIO0 wake-up enabled.");
        Serial.flush();

        esp_deep_sleep_start();
        return false;
    }

private:
    ControllerGpioManager* gpioManager = nullptr;
    bool initialized = false;

    void releaseIfAcquired(bool acquiredByDeepSleep) {
        if (acquiredByDeepSleep && gpioManager != nullptr) {
            gpioManager->releasePin(
                DEEP_SLEEP_GPIO,
                GpioOwner::DEEP_SLEEP
            );
        }
    }
};

#endif
