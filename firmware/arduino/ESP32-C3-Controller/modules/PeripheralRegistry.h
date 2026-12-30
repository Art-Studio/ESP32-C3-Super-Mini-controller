#ifndef ESP32_C3_CONTROLLER_PERIPHERAL_REGISTRY_H
#define ESP32_C3_CONTROLLER_PERIPHERAL_REGISTRY_H

#include <Arduino.h>
#include <string.h>
#include "PeripheralConfig.h"

enum class PeripheralLifecycle : uint8_t {
    STOPPED, STARTING, RUNNING, STOPPING, ERROR
};

static inline const char* peripheralLifecycleToString(PeripheralLifecycle state) {
    switch (state) {
        case PeripheralLifecycle::STARTING: return "starting";
        case PeripheralLifecycle::RUNNING: return "running";
        case PeripheralLifecycle::STOPPING: return "stopping";
        case PeripheralLifecycle::ERROR: return "error";
        default: return "stopped";
    }
}

struct PeripheralRuntimeState {
    char id[16] = {};
    PeripheralType type = PeripheralType::DIGITAL_INPUT;
    char name[PERIPHERAL_NAME_MAX_LENGTH + 1] = {};
    uint8_t gpio = 0;
    PeripheralLifecycle status = PeripheralLifecycle::STOPPED;
    char errorCode[40] = {};
    char errorMessage[96] = {};
    bool valueValid = false;
    uint8_t value = 0;

    // Runtime-only ADC telemetry; never persisted in PeripheralConfig.
    uint16_t adcRaw = 0;
    uint32_t adcVoltageMv = 0;
    bool adcDataValid = false;

    // Runtime-only PWM state. Duty is an integer in [0, pwmMaxDuty].
    uint32_t pwmDuty = 0;
    uint32_t pwmMaxDuty = 0;
    uint32_t pwmFrequency = 0;
    uint8_t pwmResolution = 0;
    bool pwmDataValid = false;
};

class ControllerPeripheralRegistry {
public:
    void clear() {
        count = 0;
        memset(records, 0, sizeof(records));
    }

    bool upsert(const PeripheralRuntimeState& state) {
        const int index = findIndex(state.gpio);
        if (index >= 0) {
            records[index] = state;
            return true;
        }
        if (count >= PERIPHERAL_MAX_ASSIGNMENTS) return false;
        records[count++] = state;
        return true;
    }

    bool remove(uint8_t gpio) {
        const int index = findIndex(gpio);
        if (index < 0) return true;
        for (size_t i = static_cast<size_t>(index); i + 1 < count; ++i)
            records[i] = records[i + 1];
        --count;
        memset(&records[count], 0, sizeof(records[count]));
        return true;
    }

    bool getByGpio(uint8_t gpio, PeripheralRuntimeState& state) const {
        const int index = findIndex(gpio);
        if (index < 0) return false;
        state = records[index];
        return true;
    }

    bool getById(const char* id, PeripheralRuntimeState& state) const {
        if (!id) return false;
        for (size_t i = 0; i < count; ++i) {
            if (strcmp(records[i].id, id) == 0) {
                state = records[i];
                return true;
            }
        }
        return false;
    }

    size_t size() const { return count; }
    const PeripheralRuntimeState* at(size_t index) const {
        return index < count ? &records[index] : nullptr;
    }

private:
    PeripheralRuntimeState records[PERIPHERAL_MAX_ASSIGNMENTS] = {};
    size_t count = 0;

    int findIndex(uint8_t gpio) const {
        for (size_t i = 0; i < count; ++i)
            if (records[i].gpio == gpio) return static_cast<int>(i);
        return -1;
    }
};

#endif // ESP32_C3_CONTROLLER_PERIPHERAL_REGISTRY_H
