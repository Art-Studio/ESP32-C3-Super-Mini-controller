#ifndef ESP32_C3_CONTROLLER_ADC_MANAGER_H
#define ESP32_C3_CONTROLLER_ADC_MANAGER_H

#include <Arduino.h>
#include <string.h>

#include "../config/Config.h"
#include "../config/Pins.h"
#include "GpioManager.h"
#include "PeripheralConfig.h"

#define ADC_UPDATE_INTERVAL_MS 100
#define ADC_SAMPLES_COUNT 16
#define ADC_RESOLUTION_BITS 12
#define ADC_CHANGE_THRESHOLD_RAW 8

struct AdcChannelState {
    uint8_t gpio = 0;
    uint8_t channel = 0;
    char name[PERIPHERAL_NAME_MAX_LENGTH + 1] = {};
    uint16_t raw = 0;
    uint32_t voltageMv = 0;
    bool valid = false;
};

typedef void (*AdcChangeCallback)(void* context, const AdcChannelState& state);

class ControllerAdcManager {
public:
    bool begin(ControllerGpioManager& gpio) {
        if (initialized) return true;
        gpioManager = &gpio;
        analogReadResolution(ADC_RESOLUTION_BITS);
        lastUpdate = millis();
        initialized = true;
        Serial.println("[ADC] Manager initialized.");
        Serial.println("[ADC] Resolution: 12 bits.");
        Serial.println("[ADC] Attenuation: 11 dB.");
        return true;
    }

    bool addChannel(uint8_t gpio, const char* name, uint16_t ownerId) {
        if (!initialized || !gpioManager || !name || name[0] == '\0') return false;
        if (findChannel(gpio) >= 0 || channelCount >= BOARD_PIN_COUNT) return false;

        const PinInfo* info = findBoardPin(gpio);
        if (!info || isPinReserved(gpio) ||
            info->adcUnit == ADC_UNIT_NONE || info->adcChannel < 0) {
            Serial.printf("[ADC] GPIO%u does not support ADC.\n", gpio);
            return false;
        }

        if (!gpioManager->acquirePin(gpio, GpioOwner::ADC, ownerId)) {
            Serial.printf("[ADC] Failed to acquire GPIO%u.\n", gpio);
            return false;
        }

        ChannelRecord& record = channels[channelCount];
        memset(&record, 0, sizeof(record));
        record.state.gpio = gpio;
        record.state.channel = static_cast<uint8_t>(info->adcChannel);

        Serial.printf("[DEBUG] ADC input name: '%s'\n", name);
        Serial.print("[DEBUG] ADC input bytes:");

        for (size_t i = 0; i <= strlen(name); ++i) {
            Serial.printf(" %02X", static_cast<uint8_t>(name[i]));
        }

        Serial.println();

        strncpy(record.state.name, name, sizeof(record.state.name) - 1);

        Serial.printf("[DEBUG] ADC stored name: '%s'\n", record.state.name);

        record.ownerId = ownerId;
        analogSetPinAttenuation(gpio, ADC_11db);
        ++channelCount;

        Serial.printf("[ADC] GPIO%u / ADC%u_CH%u registered.\n",
            gpio, static_cast<unsigned int>(info->adcUnit),
            static_cast<unsigned int>(info->adcChannel));
        return true;
    }

    bool removeChannel(uint8_t gpio, uint16_t ownerId) {
        if (!gpioManager) return false;
        const int index = findChannel(gpio);
        if (index < 0) {
            // Missing channel is an idempotent success unless an ADC owner
            // remains behind without a matching runtime channel record.
            return gpioManager->getPinOwner(gpio) != GpioOwner::ADC;
        }

        ChannelRecord& record = channels[index];
        if (record.ownerId != ownerId ||
            !gpioManager->isOwnedBy(gpio, GpioOwner::ADC, ownerId)) {
            Serial.printf("[ADC] GPIO%u owner mismatch during removal.\n", gpio);
            return false;
        }

        if (!gpioManager->releasePin(gpio, GpioOwner::ADC, ownerId)) return false;

        for (size_t i = static_cast<size_t>(index); i + 1 < channelCount; ++i)
            channels[i] = channels[i + 1];
        --channelCount;
        memset(&channels[channelCount], 0, sizeof(channels[channelCount]));
        Serial.printf("[ADC] GPIO%u channel removed.\n", gpio);
        return true;
    }

    void loop() {
        if (!initialized) return;
        const unsigned long now = millis();
        if (now - lastUpdate < ADC_UPDATE_INTERVAL_MS) return;
        lastUpdate = now;
        for (size_t i = 0; i < channelCount; ++i) updateChannel(i);
    }

    bool getChannelState(size_t index, AdcChannelState& state) const {
        if (!initialized || index >= channelCount) return false;

        state = channels[index].state;

        Serial.printf(
            "[DEBUG] getChannelState GPIO%u name='%s'\n",
            state.gpio,
            state.name
        );

        Serial.print("[DEBUG] Channel name bytes:");

        for (size_t i = 0; i < sizeof(state.name); ++i) {
            Serial.printf(" %02X", static_cast<uint8_t>(state.name[i]));

            if (state.name[i] == '\0') break;
        }

        Serial.println();

        return true;
    }

    size_t getChannelCount() const { return initialized ? channelCount : 0; }
    bool isInitialized() const { return initialized; }

    int getChannelIndexByGpio(uint8_t gpio) const { return findChannel(gpio); }

    // The primary callback is retained for the existing WebSocket integration.
    void setChangeCallback(AdcChangeCallback callback, void* context) {
        changeCallback = callback;
        callbackContext = context;
    }

    // A second observer allows PeripheralManager to mirror ADC values without
    // replacing the existing WebSocket callback.
    void setObserverCallback(AdcChangeCallback callback, void* context) {
        observerCallback = callback;
        observerContext = context;
    }

private:
    struct ChannelRecord {
        AdcChannelState state;
        uint16_t ownerId = 0;
        uint16_t lastNotifiedRaw = 0;
        bool notificationValid = false;
    };

    ControllerGpioManager* gpioManager = nullptr;
    ChannelRecord channels[BOARD_PIN_COUNT] = {};
    size_t channelCount = 0;
    bool initialized = false;
    unsigned long lastUpdate = 0;
    AdcChangeCallback changeCallback = nullptr;
    void* callbackContext = nullptr;
    AdcChangeCallback observerCallback = nullptr;
    void* observerContext = nullptr;

    int findChannel(uint8_t gpio) const {
        for (size_t i = 0; i < channelCount; ++i)
            if (channels[i].state.gpio == gpio) return static_cast<int>(i);
        return -1;
    }

    void updateChannel(size_t index) {
        ChannelRecord& record = channels[index];
        uint32_t rawSum = 0;
        uint32_t voltageSum = 0;
        const uint8_t pin = record.state.gpio;

        for (uint8_t sample = 0; sample < ADC_SAMPLES_COUNT; ++sample) {
            rawSum += analogRead(pin);
            voltageSum += analogReadMilliVolts(pin);
        }

        const uint16_t newRaw = static_cast<uint16_t>(
            (rawSum + ADC_SAMPLES_COUNT / 2) / ADC_SAMPLES_COUNT);
        const uint32_t newVoltage =
            (voltageSum + ADC_SAMPLES_COUNT / 2) / ADC_SAMPLES_COUNT;

        record.state.raw = newRaw;
        record.state.voltageMv = newVoltage;
        record.state.valid = true;

        const uint16_t difference = newRaw > record.lastNotifiedRaw
            ? newRaw - record.lastNotifiedRaw
            : record.lastNotifiedRaw - newRaw;
        if (!record.notificationValid ||
            difference >= ADC_CHANGE_THRESHOLD_RAW) {
            record.lastNotifiedRaw = newRaw;
            record.notificationValid = true;
            if (changeCallback) changeCallback(callbackContext, record.state);
        }

        // Keep the internal peripheral runtime snapshot current on every
        // sampling cycle; only external change notifications use the threshold.
        if (observerCallback) observerCallback(observerContext, record.state);
    }
};

#endif // ESP32_C3_CONTROLLER_ADC_MANAGER_H
