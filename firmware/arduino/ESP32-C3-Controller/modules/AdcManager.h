#ifndef ESP32_C3_CONTROLLER_ADC_MANAGER_H
#define ESP32_C3_CONTROLLER_ADC_MANAGER_H

#include <Arduino.h>

#include "../config/Config.h"
#include "../config/Pins.h"

#include "GpioManager.h"

#define ADC_UPDATE_INTERVAL_MS 100
#define ADC_SAMPLES_COUNT 16
#define ADC_RESOLUTION_BITS 12
#define ADC_CHANGE_THRESHOLD_RAW 8

struct AdcChannelState {
    uint8_t gpio;
    uint8_t channel;
    const char* name;

    uint16_t raw;
    uint32_t voltageMv;

    bool valid;
};

typedef void (*AdcChangeCallback)(
    void* context,
    const AdcChannelState& state
);

class ControllerAdcManager {
public:

    bool begin(ControllerGpioManager& gpio) {

        if (initialized) return true;

        gpioManager = &gpio;

        // GPIO and ADC channel mapping.
        channels[0] = {
            1, 1, "Potentiometer 1",
            0, 0, false
        };

        channels[1] = {
            3, 3, "Potentiometer 2",
            0, 0, false
        };

        // Validate and reserve all ADC pins.
        for (size_t i = 0; i < CHANNEL_COUNT; i++) {

            const uint8_t pin = channels[i].gpio;

            const PinInfo* info = findBoardPin(pin);

            if (!info ||
                info->adcUnit != ADC_UNIT_1 ||
                info->adcChannel != channels[i].channel) {

                Serial.printf(
                    "[ADC] Invalid ADC mapping for GPIO%u.\n",
                    pin
                );

                releaseReservedPins();

                return false;
            }

            // Do not take over a pin reserved by another manager.
            if (gpioManager->isRuntimeReserved(pin) ||
                !gpioManager->reservePin(pin)) {

                Serial.printf(
                    "[ADC] Failed to reserve GPIO%u.\n",
                    pin
                );

                releaseReservedPins();

                return false;
            }

            reservedPins[i] = true;
        }

        analogReadResolution(ADC_RESOLUTION_BITS);

        for (size_t i = 0; i < CHANNEL_COUNT; i++) {

            analogSetPinAttenuation(
                channels[i].gpio,
                ADC_11db
            );
        }

        lastUpdate = millis();

        initialized = true;

        Serial.println("[ADC] Manager initialized.");
        Serial.println("[ADC] Resolution: 12 bits.");
        Serial.println("[ADC] Attenuation: 11 dB.");

        Serial.println("[ADC] GPIO1 / ADC1_CH1 reserved.");
        Serial.println("[ADC] GPIO3 / ADC1_CH3 reserved.");

        return true;
    }

    void loop() {

        if (!initialized) return;

        const unsigned long now = millis();

        if (now - lastUpdate < ADC_UPDATE_INTERVAL_MS) {
            return;
        }

        lastUpdate = now;

        for (size_t i = 0; i < CHANNEL_COUNT; i++) {

            updateChannel(i);
        }
    }

    bool getChannelState(
        size_t index,
        AdcChannelState& state
    ) const {

        if (!initialized || index >= CHANNEL_COUNT) {
            return false;
        }

        state = channels[index];

        return true;
    }

    size_t getChannelCount() const {
        return initialized ? CHANNEL_COUNT : 0;
    }

    bool isInitialized() const {
        return initialized;
    }

    void setChangeCallback(
        AdcChangeCallback callback,
        void* context
    ) {

        changeCallback = callback;
        callbackContext = context;
    }

private:

    static constexpr size_t CHANNEL_COUNT = 2;

    ControllerGpioManager* gpioManager = nullptr;

    AdcChannelState channels[CHANNEL_COUNT];

    bool reservedPins[CHANNEL_COUNT] = {};

    bool initialized = false;

    unsigned long lastUpdate = 0;

    AdcChangeCallback changeCallback = nullptr;
    uint16_t lastNotifiedRaw[CHANNEL_COUNT] = {};
    bool notificationValid[CHANNEL_COUNT] = {};

    void* callbackContext = nullptr;

    void updateChannel(size_t index) {

        uint32_t rawSum = 0;
        uint32_t voltageSum = 0;

        const uint8_t pin = channels[index].gpio;

        for (uint8_t sample = 0;
            sample < ADC_SAMPLES_COUNT;
            sample++) {

            rawSum += analogRead(pin);
            voltageSum += analogReadMilliVolts(pin);
        }

        const uint16_t newRaw =
            (rawSum + ADC_SAMPLES_COUNT / 2) /
            ADC_SAMPLES_COUNT;

        const uint32_t newVoltage =
            (voltageSum + ADC_SAMPLES_COUNT / 2) /
            ADC_SAMPLES_COUNT;

        channels[index].raw = newRaw;
        channels[index].voltageMv = newVoltage;
        channels[index].valid = true;

        const uint16_t difference =
            newRaw > lastNotifiedRaw[index]
                ? newRaw - lastNotifiedRaw[index]
                : lastNotifiedRaw[index] - newRaw;

        const bool changed =
            !notificationValid[index] ||
            difference >= ADC_CHANGE_THRESHOLD_RAW;

        if (changed) {

            lastNotifiedRaw[index] = newRaw;
            notificationValid[index] = true;

            if (changeCallback != nullptr) {
                changeCallback(
                    callbackContext,
                    channels[index]
                );
            }
        }
    }

    void releaseReservedPins() {

        if (!gpioManager) return;

        for (size_t i = 0; i < CHANNEL_COUNT; i++) {

            if (reservedPins[i]) {

                gpioManager->releasePin(
                    channels[i].gpio
                );

                reservedPins[i] = false;
            }
        }
    }
};

#endif // ESP32_C3_CONTROLLER_ADC_MANAGER_H