#ifndef ESP32_C3_CONTROLLER_PERIPHERAL_MANAGER_H
#define ESP32_C3_CONTROLLER_PERIPHERAL_MANAGER_H

#include <Arduino.h>
#include <string.h>

#include "../config/Pins.h"
#include "GpioManager.h"
#include "PeripheralConfig.h"
#include "PeripheralConfigStore.h"
#include "PeripheralRegistry.h"

class ControllerPeripheralManager {
public:
    bool begin(ControllerGpioManager& gpio,
               ControllerPeripheralConfigStore& store) {
        if (initialized) return true;
        gpioManager = &gpio;
        configStore = &store;

        if (!store.isInitialized()) {
            Serial.println("[PeripheralManager] Config store is not initialized.");
            return false;
        }

        initialized = true;
        desiredConfig.clear();

        const PeripheralConfigLoadResult result = configStore->load(desiredConfig);
        if (result == PeripheralConfigLoadResult::NOT_INITIALIZED) {
            initialized = false;
            return false;
        }
        if (result != PeripheralConfigLoadResult::OK &&
            result != PeripheralConfigLoadResult::EMPTY) {
            Serial.printf("[PeripheralManager] Config load failed (%u); no devices restored.\n",
                static_cast<unsigned int>(result));
            desiredConfig.clear();
            return false;
        }

        Serial.printf("[PeripheralManager] Restoring %u assignment(s).\n",
            static_cast<unsigned int>(desiredConfig.count));

        // Each device is restored independently. A conflict or unavailable
        // executor must not prevent unrelated assignments from starting.
        for (size_t i = 0; i < desiredConfig.count; ++i) {
            const PeripheralAssignment& assignment = desiredConfig.assignments[i];
            if (assignment.enabled) startAssignment(assignment);
            else setStoppedState(assignment);
        }
        return true;
    }

    // Replace the complete desired configuration. Persistence is committed
    // before runtime reconciliation; failed devices remain visible as errors.
    bool applyAssignment(const PeripheralConfig& config) {
        if (!ready()) return false;
        if (config.schemaVersion != PERIPHERAL_CONFIG_SCHEMA_VERSION ||
            config.count > PERIPHERAL_MAX_ASSIGNMENTS) return false;

        PeripheralConfig candidate;
        candidate.clear();
        for (size_t i = 0; i < config.count; ++i) {
            if (!isValidAssignment(config.assignments[i], candidate)) return false;
            candidate.assignments[candidate.count++] = config.assignments[i];
        }

        const PeripheralConfig previousConfig = desiredConfig;

        // Stop existing runtime instances first. If any exact-owner release
        // fails, restore already stopped devices and leave NVS untouched.
        for (size_t i = 0; i < previousConfig.count; ++i) {
            if (!stopAssignment(previousConfig.assignments[i])) {
                for (size_t j = 0; j < i; ++j) {
                    if (previousConfig.assignments[j].enabled)
                        startAssignment(previousConfig.assignments[j]);
                }
                return false;
            }
        }

        if (!configStore->save(candidate)) {
            Serial.println("[PeripheralManager] Configuration persistence failed.");
            for (size_t i = 0; i < previousConfig.count; ++i) {
                if (previousConfig.assignments[i].enabled)
                    startAssignment(previousConfig.assignments[i]);
            }
            return false;
        }

        desiredConfig = candidate;
        registry.clear();

        for (size_t i = 0; i < desiredConfig.count; ++i) {
            const PeripheralAssignment& assignment = desiredConfig.assignments[i];
            if (assignment.enabled) startAssignment(assignment);
            else setStoppedState(assignment);
        }
        return true;
    }

    // Transactional single-GPIO update: if persistence fails, the old
    // runtime is restored where possible.
    bool applyAssignment(const PeripheralAssignment& assignment) {
        if (!ready()) return false;
        PeripheralConfig candidate = desiredConfig;
        const int oldIndex = candidate.findByGpio(assignment.gpio);
        if (oldIndex >= 0) {
            candidate.assignments[oldIndex] = assignment;
        } else {
            if (candidate.count >= PERIPHERAL_MAX_ASSIGNMENTS) return false;
            candidate.assignments[candidate.count++] = assignment;
        }
        if (!isValidAssignment(assignment, configWithoutGpio(desiredConfig, assignment.gpio)))
            return false;

        PeripheralAssignment previous;
        const bool hadPrevious = oldIndex >= 0;
        if (hadPrevious) previous = desiredConfig.assignments[oldIndex];

        if (hadPrevious && !stopAssignment(previous)) return false;

        if (assignment.enabled && !startAssignment(assignment)) {
            if (hadPrevious) startAssignment(previous);
            else registry.remove(assignment.gpio);
            return false;
        }

        if (!assignment.enabled) setStoppedState(assignment);

        if (!configStore->save(candidate)) {
            stopAssignment(assignment);
            if (hadPrevious) startAssignment(previous);
            else registry.remove(assignment.gpio);
            return false;
        }

        desiredConfig = candidate;
        return true;
    }

    bool removeAssignment(uint8_t gpio) {
        if (!ready()) return false;
        const int index = desiredConfig.findByGpio(gpio);
        if (index < 0) return true;

        const PeripheralAssignment previous = desiredConfig.assignments[index];
        if (!stopAssignment(previous)) return false;

        PeripheralConfig candidate = desiredConfig;
        for (size_t i = static_cast<size_t>(index); i + 1 < candidate.count; ++i)
            candidate.assignments[i] = candidate.assignments[i + 1];
        --candidate.count;
        memset(&candidate.assignments[candidate.count], 0,
               sizeof(candidate.assignments[candidate.count]));

        if (!configStore->save(candidate)) {
            if (previous.enabled) startAssignment(previous);
            return false;
        }

        desiredConfig = candidate;
        registry.remove(gpio);
        return true;
    }

    bool setEnabled(uint8_t gpio, bool enabled) {
        if (!ready()) return false;
        const int index = desiredConfig.findByGpio(gpio);
        if (index < 0) return false;
        if (desiredConfig.assignments[index].enabled == enabled) return true;

        PeripheralAssignment previous = desiredConfig.assignments[index];
        PeripheralAssignment updated = previous;
        updated.enabled = enabled;

        if (previous.enabled && !stopAssignment(previous)) return false;
        if (enabled && !startAssignment(updated)) {
            if (previous.enabled) startAssignment(previous);
            return false;
        }
        if (!enabled) setStoppedState(updated);

        PeripheralConfig candidate = desiredConfig;
        candidate.assignments[index] = updated;
        if (!configStore->save(candidate)) {
            if (enabled) stopAssignment(updated);
            if (previous.enabled) startAssignment(previous);
            else setStoppedState(previous);
            return false;
        }

        desiredConfig = candidate;
        return true;
    }

    void loop() {
        // Digital input values and change notifications are polled centrally
        // by GpioManager::pollChanges(). Specialized executors will add work here.
    }

    bool getDeviceState(const char* id, PeripheralRuntimeState& state) const {
        return registry.getById(id, state);
    }

    bool getDeviceState(uint8_t gpio, PeripheralRuntimeState& state) const {
        return registry.getByGpio(gpio, state);
    }

    const ControllerPeripheralRegistry& getRegistry() const { return registry; }
    const PeripheralConfig& getDesiredConfig() const { return desiredConfig; }

private:
    ControllerGpioManager* gpioManager = nullptr;
    ControllerPeripheralConfigStore* configStore = nullptr;
    ControllerPeripheralRegistry registry;
    PeripheralConfig desiredConfig;
    bool initialized = false;

    bool ready() const {
        return initialized && gpioManager && configStore &&
               configStore->isInitialized();
    }

    static uint16_t ownerIdFor(uint8_t gpio) {
        return static_cast<uint16_t>(gpio) + 1;
    }

    static void makeId(uint8_t gpio, char* out, size_t size) {
        snprintf(out, size, "gpio-%u", static_cast<unsigned int>(gpio));
    }

    bool isValidAssignment(const PeripheralAssignment& a,
                           const PeripheralConfig& existing) const {
        if (!isBoardPinExposed(a.gpio) || isPinReserved(a.gpio) ||
            existing.findByGpio(a.gpio) >= 0) return false;
        const size_t nameLength = strnlen(a.name, sizeof(a.name));
        if (nameLength == 0 || nameLength > PERIPHERAL_NAME_MAX_LENGTH)
            return false;
        switch (a.type) {
            case PeripheralType::DIGITAL_INPUT:
            case PeripheralType::DIGITAL_OUTPUT:
            case PeripheralType::DIGITAL_INPUT_PULLUP:
            case PeripheralType::DIGITAL_INPUT_PULLDOWN:
            case PeripheralType::ADC:
            case PeripheralType::PWM:
                return true;
            default:
                return false;
        }
    }

    PeripheralConfig configWithoutGpio(const PeripheralConfig& source,
                                       uint8_t gpio) const {
        PeripheralConfig result;
        result.clear();
        for (size_t i = 0; i < source.count; ++i) {
            if (source.assignments[i].gpio != gpio)
                result.assignments[result.count++] = source.assignments[i];
        }
        return result;
    }

    GpioMode toGpioMode(PeripheralType type) const {
        switch (type) {
            case PeripheralType::DIGITAL_INPUT: return GpioMode::MODE_INPUT;
            case PeripheralType::DIGITAL_OUTPUT: return GpioMode::MODE_OUTPUT;
            case PeripheralType::DIGITAL_INPUT_PULLUP: return GpioMode::MODE_INPUT_PULLUP;
            case PeripheralType::DIGITAL_INPUT_PULLDOWN: return GpioMode::MODE_INPUT_PULLDOWN;
            default: return GpioMode::UNCONFIGURED;
        }
    }

    void fillState(const PeripheralAssignment& a, PeripheralRuntimeState& state) {
        memset(&state, 0, sizeof(state));
        makeId(a.gpio, state.id, sizeof(state.id));
        state.type = a.type;
        strncpy(state.name, a.name, sizeof(state.name) - 1);
        state.gpio = a.gpio;
    }

    void setError(const PeripheralAssignment& a, const char* code,
                  const char* message) {
        PeripheralRuntimeState state;
        fillState(a, state);
        state.status = PeripheralLifecycle::ERROR;
        strncpy(state.errorCode, code, sizeof(state.errorCode) - 1);
        strncpy(state.errorMessage, message, sizeof(state.errorMessage) - 1);
        registry.upsert(state);
        Serial.printf("[PeripheralManager] GPIO%u error: %s (%s)\n",
            a.gpio, code, message);
    }

    void setStoppedState(const PeripheralAssignment& a) {
        PeripheralRuntimeState state;
        fillState(a, state);
        state.status = PeripheralLifecycle::STOPPED;
        registry.upsert(state);
    }

    bool startAssignment(const PeripheralAssignment& a) {
        if (!ready()) return false;

        if (a.type == PeripheralType::ADC || a.type == PeripheralType::PWM) {
            setError(a, "PERIPHERAL_EXECUTOR_UNAVAILABLE",
                     "This peripheral executor is not implemented yet.");
            return true; // desired config is retained; never claim the GPIO
        }

        const GpioMode mode = toGpioMode(a.type);
        if (mode == GpioMode::UNCONFIGURED) {
            setError(a, "PERIPHERAL_UNSUPPORTED", "Unsupported peripheral type.");
            return false;
        }

        PeripheralRuntimeState state;
        fillState(a, state);
        state.status = PeripheralLifecycle::STARTING;
        registry.upsert(state);

        const uint16_t ownerId = ownerIdFor(a.gpio);
        if (!gpioManager->acquirePin(a.gpio, GpioOwner::PERIPHERAL, ownerId)) {
            setError(a, "GPIO_OWNED", "GPIO is reserved or owned by another runtime component.");
            return false;
        }

        if (!gpioManager->configurePinOwned(
                a.gpio, mode, GpioOwner::PERIPHERAL, ownerId)) {
            gpioManager->releasePin(a.gpio, GpioOwner::PERIPHERAL, ownerId);
            setError(a, "PERIPHERAL_START_FAILED", "GPIO mode configuration failed.");
            return false;
        }

        state.status = PeripheralLifecycle::RUNNING;
        registry.upsert(state);
        Serial.printf("[PeripheralManager] %s started on GPIO%u.\n",
            state.id, a.gpio);
        return true;
    }

    bool stopAssignment(const PeripheralAssignment& a) {
        if (!gpioManager) return false;
        PeripheralRuntimeState state;
        fillState(a, state);
        state.status = PeripheralLifecycle::STOPPING;
        registry.upsert(state);

        const uint16_t ownerId = ownerIdFor(a.gpio);
        if (gpioManager->isOwnedBy(a.gpio, GpioOwner::PERIPHERAL, ownerId)) {
            if (!gpioManager->releasePin(a.gpio, GpioOwner::PERIPHERAL, ownerId)) {
                setError(a, "PERIPHERAL_STOP_FAILED", "GPIO ownership release failed.");
                return false;
            }
        } else if (gpioManager->getPinOwner(a.gpio) == GpioOwner::PERIPHERAL) {
            setError(a, "GPIO_OWNER_MISMATCH", "GPIO is owned by another peripheral instance.");
            return false;
        }
        setStoppedState(a);
        return true;
    }
};

#endif // ESP32_C3_CONTROLLER_PERIPHERAL_MANAGER_H
