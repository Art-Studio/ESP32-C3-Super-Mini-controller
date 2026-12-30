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

        initialized = true;
        Serial.println("[DeepSleep] Manager initialized.");
        Serial.println("[DeepSleep] Wake-up GPIO is selected from External Reset configuration.");
        Serial.println("[DeepSleep] Timer wake-up: available.");
        return true;
    }

    bool canEnter(uint8_t wakeGpio) const {
        if (!initialized || gpioManager == nullptr ||
            !isBoardPinExposed(wakeGpio) || isPinReserved(wakeGpio) ||
            !esp_sleep_is_valid_wakeup_gpio(static_cast<gpio_num_t>(wakeGpio)))
            return false;
        const GpioOwner owner = gpioManager->getPinOwner(wakeGpio);
        if (owner == GpioOwner::EXTERNAL_RESET) return true;
        return owner == GpioOwner::NONE && !gpioManager->isConfigured(wakeGpio);
    }

    bool enter(uint64_t durationSeconds, uint8_t wakeGpio) {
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

        if (!canEnter(wakeGpio)) {
            Serial.printf("[DeepSleep] GPIO%u is not a valid wake-up pin.\n", wakeGpio);
            return false;
        }
        activeWakeGpio = wakeGpio;
        const uint64_t durationUs = durationSeconds * 1000000ULL;
        const GpioOwner currentOwner = gpioManager->getPinOwner(wakeGpio);

        // External Reset may already own the configured wake pin. Deep Sleep
        // may share that input, but must not take or release the Reset owner.
        const bool sharedWithExternalReset =
            currentOwner == GpioOwner::EXTERNAL_RESET;

        bool acquiredByDeepSleep = false;

        if (!sharedWithExternalReset) {
            if (currentOwner != GpioOwner::NONE ||
                !gpioManager->acquirePin(
                    wakeGpio,
                    GpioOwner::DEEP_SLEEP
                )) {
                Serial.printf("[DeepSleep] GPIO%u is owned by another manager.\n", wakeGpio);
                return false;
            }
            acquiredByDeepSleep = true;
        }

        pinMode(wakeGpio, INPUT_PULLUP);

        if (digitalRead(wakeGpio) == LOW) {
            Serial.printf("[DeepSleep] Release GPIO%u button before sleeping.\n", wakeGpio);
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
                1ULL << wakeGpio,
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
        Serial.printf("[DeepSleep] GPIO%u wake-up enabled.\n", wakeGpio);
        Serial.flush();

        esp_deep_sleep_start();
        return false;
    }

private:
    ControllerGpioManager* gpioManager = nullptr;
    bool initialized = false;
    uint8_t activeWakeGpio = DEEP_SLEEP_GPIO;

    void releaseIfAcquired(bool acquiredByDeepSleep) {
        if (acquiredByDeepSleep && gpioManager != nullptr) {
            gpioManager->releasePin(
                activeWakeGpio,
                GpioOwner::DEEP_SLEEP
            );
        }
    }
};

#endif
