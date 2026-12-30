#ifndef ESP32_C3_CONTROLLER_PERIPHERAL_MANAGER_H
#define ESP32_C3_CONTROLLER_PERIPHERAL_MANAGER_H

#include <Arduino.h>
#include <stdlib.h>
#include <string.h>
#include <driver/gpio.h>
#include <esp_sleep.h>
#include <ArduinoJson.h>

#include "../config/Pins.h"
#include "AdcManager.h"
#include "GpioManager.h"
#include "PeripheralConfig.h"
#include "PeripheralConfigStore.h"
#include "PeripheralRegistry.h"
#include "ExternalResetManager.h"
#include "PwmManager.h"

enum class PeripheralEventType : uint8_t { ADDED, REMOVED, CHANGED, VALUE_CHANGED };

typedef void (*PeripheralChangeCallback)(
    void* context,
    PeripheralEventType event,
    const PeripheralAssignment& assignment,
    const PeripheralRuntimeState& runtime
);

class ControllerPeripheralManager {
public:
    void setChangeCallback(PeripheralChangeCallback callback, void* context) {
        changeCallback = callback;
        changeCallbackContext = context;
    }

    bool begin(ControllerGpioManager& gpio,
               ControllerAdcManager& adc,
               ControllerPeripheralConfigStore& store,
               ControllerExternalReset& reset) {
        if (initialized) return true;
        gpioManager = &gpio;
        adcManager = &adc;
        configStore = &store;
        externalReset = &reset;

        if (!store.isInitialized() || !reset.isInitialized() || !adc.isInitialized()) {
            Serial.println("[PeripheralManager] GPIO, ADC or config store is unavailable.");
            return false;
        }

        initialized = true;
        adcManager->setObserverCallback(&ControllerPeripheralManager::handleAdcUpdate, this);
        desiredConfig.clear();

        const bool hadStoredConfig = configStore->hasStoredConfiguration();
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

        // Seed legacy ADC defaults only on a genuinely clean NVS. A stored
        // empty configuration is an intentional user choice and stays empty.
        if (result == PeripheralConfigLoadResult::EMPTY && !hadStoredConfig) {
            if (!seedDefaultAdcAssignments()) {
                Serial.println("[PeripheralManager] Default ADC configuration could not be saved.");
                return false;
            }
        }

        if (!startExternalResetRuntime()) {
            Serial.println("[PeripheralManager] External Reset GPIO could not be acquired; startup aborted.");
            initialized = false;
            return false;
        }

        Serial.printf("[PeripheralManager] Restoring %u assignment(s).\n",
            static_cast<unsigned int>(desiredConfig.count));

        for (size_t i = 0; i < desiredConfig.count; ++i) {
            const PeripheralAssignment& assignment = desiredConfig.assignments[i];
            if (assignment.enabled) startAssignment(assignment);
            else setStoppedState(assignment);
        }
        return true;
    }


    bool setExternalResetEnabled(bool enabled) {
        if (!ready()) return false;
        return applyExternalResetConfiguration(enabled, externalReset->getGpio());
    }

    bool setExternalResetGpio(uint8_t gpio) {
        if (!ready()) return false;
        return applyExternalResetConfiguration(externalReset->isEnabled(), gpio);
    }

    bool setExternalResetConfiguration(bool enabled, uint8_t gpio) {
        if (!ready()) return false;
        return applyExternalResetConfiguration(enabled, gpio);
    }

    bool applyAssignment(const PeripheralConfig& config) {
        if (!ready()) return false;
        if (config.schemaVersion != PERIPHERAL_CONFIG_SCHEMA_VERSION ||
            config.count > PERIPHERAL_MAX_ASSIGNMENTS) return false;

        // Keep large configuration snapshots in manager storage, not on the
        // ESP32 loopTask stack (HTTP handlers run on that task).
        candidateScratch.clear();
        for (size_t i = 0; i < config.count; ++i) {
            if (!isValidAssignment(config.assignments[i], candidateScratch)) return false;
            candidateScratch.assignments[candidateScratch.count++] = config.assignments[i];
        }

        previousScratch = desiredConfig;
        for (size_t i = 0; i < previousScratch.count; ++i) {
            if (!stopAssignment(previousScratch.assignments[i])) {
                for (size_t j = 0; j < i; ++j)
                    if (previousScratch.assignments[j].enabled)
                        startAssignment(previousScratch.assignments[j]);
                return false;
            }
        }

        if (!configStore->save(candidateScratch)) {
            Serial.println("[PeripheralManager] Configuration persistence failed.");
            for (size_t i = 0; i < previousScratch.count; ++i)
                if (previousScratch.assignments[i].enabled)
                    startAssignment(previousScratch.assignments[i]);
            return false;
        }

        desiredConfig = candidateScratch;
        registry.clear();
        for (size_t i = 0; i < desiredConfig.count; ++i) {
            const PeripheralAssignment& assignment = desiredConfig.assignments[i];
            if (assignment.enabled) startAssignment(assignment);
            else setStoppedState(assignment);
        }

        // Publish only the final, persisted configuration (never intermediate
        // STOPPING/STARTING states) to notification consumers.
        for (size_t i = 0; i < previousScratch.count; ++i) {
            const PeripheralAssignment& previous = previousScratch.assignments[i];
            if (candidateScratch.findByGpio(previous.gpio) < 0) {
                PeripheralRuntimeState runtime;
                fillState(previous, runtime);
                runtime.status = PeripheralLifecycle::STOPPED;
                notify(PeripheralEventType::REMOVED, previous, runtime);
            }
        }
        for (size_t i = 0; i < candidateScratch.count; ++i) {
            const PeripheralAssignment& current = candidateScratch.assignments[i];
            const int previousIndex = previousScratch.findByGpio(current.gpio);
            if (previousIndex < 0) {
                notifyCurrent(PeripheralEventType::ADDED, current);
            } else if (assignmentChanged(previousScratch.assignments[previousIndex], current)) {
                notifyCurrent(PeripheralEventType::CHANGED, current);
            }
        }
        return true;
    }

    bool applyAssignment(const PeripheralAssignment& assignment) {
        if (!ready()) return false;
        const int oldIndex = desiredConfig.findByGpio(assignment.gpio);
        if (!isValidAssignment(assignment, desiredConfig, assignment.gpio))
            return false;

        candidateScratch = desiredConfig;
        if (oldIndex >= 0) candidateScratch.assignments[oldIndex] = assignment;
        else {
            if (candidateScratch.count >= PERIPHERAL_MAX_ASSIGNMENTS) return false;
            candidateScratch.assignments[candidateScratch.count++] = assignment;
        }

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

        if (!configStore->save(candidateScratch)) {
            stopAssignment(assignment);
            if (hadPrevious) startAssignment(previous);
            else registry.remove(assignment.gpio);
            return false;
        }
        desiredConfig = candidateScratch;
        notifyCurrent(hadPrevious ? PeripheralEventType::CHANGED : PeripheralEventType::ADDED,
                      assignment);
        return true;
    }

    bool removeAssignment(uint8_t gpio) {
        if (!ready()) return false;
        const int index = desiredConfig.findByGpio(gpio);
        if (index < 0) return true;
        const PeripheralAssignment previous = desiredConfig.assignments[index];
        if (!stopAssignment(previous)) return false;

        candidateScratch = desiredConfig;
        for (size_t i = static_cast<size_t>(index); i + 1 < candidateScratch.count; ++i)
            candidateScratch.assignments[i] = candidateScratch.assignments[i + 1];
        --candidateScratch.count;
        memset(&candidateScratch.assignments[candidateScratch.count], 0,
               sizeof(candidateScratch.assignments[candidateScratch.count]));

        if (!configStore->save(candidateScratch)) {
            if (previous.enabled) startAssignment(previous);
            return false;
        }
        desiredConfig = candidateScratch;
        registry.remove(gpio);
        PeripheralRuntimeState removedRuntime;
        fillState(previous, removedRuntime);
        removedRuntime.status = PeripheralLifecycle::STOPPED;
        notify(PeripheralEventType::REMOVED, previous, removedRuntime);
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

        candidateScratch = desiredConfig;
        candidateScratch.assignments[index] = updated;
        if (!configStore->save(candidateScratch)) {
            if (enabled) stopAssignment(updated);
            if (previous.enabled) startAssignment(previous);
            else setStoppedState(previous);
            return false;
        }
        desiredConfig = candidateScratch;
        notifyCurrent(PeripheralEventType::CHANGED, updated);
        return true;
    }

    bool setPwmDuty(uint8_t gpio, uint32_t duty) {
        if (!ready()) return false;
        const int index = desiredConfig.findByGpio(gpio);
        if (index < 0) return false;
        const PeripheralAssignment& assignment = desiredConfig.assignments[index];
        if (!assignment.enabled || assignment.type != PeripheralType::PWM ||
            !pwmManager.isAttached(gpio) || duty > pwmManager.maxDuty(gpio)) return false;
        if (!pwmManager.setDuty(gpio, duty)) return false;

        PeripheralRuntimeState runtime;
        if (!registry.getByGpio(gpio, runtime)) fillState(assignment, runtime);
        const bool changed = !runtime.pwmDataValid || runtime.pwmDuty != duty;
        runtime.status = PeripheralLifecycle::RUNNING;
        runtime.pwmDataValid = true;
        runtime.pwmDuty = duty;
        runtime.pwmMaxDuty = pwmManager.maxDuty(gpio);
        runtime.pwmFrequency = pwmManager.frequency(gpio);
        runtime.pwmResolution = pwmManager.resolution(gpio);
        registry.upsert(runtime);
        if (changed) notify(PeripheralEventType::VALUE_CHANGED, assignment, runtime);
        return true;
    }

    bool setDigitalOutput(uint8_t gpio, bool value) {
        if (!ready()) return false;
        const int index = desiredConfig.findByGpio(gpio);
        if (index < 0) return false;
        const PeripheralAssignment& assignment = desiredConfig.assignments[index];
        if (!assignment.enabled ||
            (assignment.type != PeripheralType::DIGITAL_OUTPUT &&
             assignment.type != PeripheralType::DIGITAL_OUTPUT_OPEN_DRAIN))
            return false;

        const uint16_t ownerId = ownerIdFor(gpio);
        if (!gpioManager->writePinOwned(gpio, value, GpioOwner::PERIPHERAL, ownerId))
            return false;

        PeripheralRuntimeState runtime;
        if (!registry.getByGpio(gpio, runtime)) fillState(assignment, runtime);
        const bool changed = !runtime.valueValid || runtime.value != (value ? HIGH : LOW);
        runtime.status = PeripheralLifecycle::RUNNING;
        runtime.valueValid = true;
        runtime.value = value ? HIGH : LOW;
        registry.upsert(runtime);
        if (changed) notify(PeripheralEventType::VALUE_CHANGED, assignment, runtime);
        return true;
    }

    void loop() {
        if (!ready()) return;
        pollExternalReset();
        const unsigned long now = millis();
        if (now - lastDigitalPoll < DIGITAL_POLL_INTERVAL_MS) return;
        lastDigitalPoll = now;

        for (size_t i = 0; i < desiredConfig.count; ++i) {
            const PeripheralAssignment& assignment = desiredConfig.assignments[i];
            if (!assignment.enabled ||
                (assignment.type != PeripheralType::DIGITAL_INPUT &&
                 assignment.type != PeripheralType::DIGITAL_INPUT_PULLUP &&
                 assignment.type != PeripheralType::DIGITAL_INPUT_PULLDOWN)) continue;

            uint8_t value = LOW;
            if (!gpioManager->readPinOwned(assignment.gpio, value,
                    GpioOwner::PERIPHERAL, ownerIdFor(assignment.gpio))) continue;
            PeripheralRuntimeState runtime;
            if (!registry.getByGpio(assignment.gpio, runtime)) fillState(assignment, runtime);
            const bool changed = !runtime.valueValid || runtime.value != value;
            runtime.status = PeripheralLifecycle::RUNNING;
            runtime.valueValid = true;
            runtime.value = value;
            registry.upsert(runtime);
            if (changed) notify(PeripheralEventType::VALUE_CHANGED, assignment, runtime);
        }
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
    ControllerAdcManager* adcManager = nullptr;
    ControllerPeripheralConfigStore* configStore = nullptr;
    ControllerExternalReset* externalReset = nullptr;
    ControllerPwmManager pwmManager;
    bool resetLastRawState = HIGH;
    bool resetStableState = HIGH;
    unsigned long resetLastDebounceTime = 0;
    ControllerPeripheralRegistry registry;
    PeripheralConfig desiredConfig;
    // Scratch snapshots live in the manager object to avoid multi-kilobyte
    // PeripheralConfig temporaries on the ESP32 loopTask stack.
    PeripheralConfig candidateScratch;
    PeripheralConfig previousScratch;
    bool initialized = false;
    unsigned long lastDigitalPoll = 0;
    static constexpr unsigned long DIGITAL_POLL_INTERVAL_MS = 50;
    PeripheralChangeCallback changeCallback = nullptr;
    void* changeCallbackContext = nullptr;


    bool validResetGpio(uint8_t gpio) const {
        return isBoardPinExposed(gpio) && !isPinReserved(gpio);
    }

    bool startExternalResetRuntime() {
        if (!externalReset->isEnabled()) return true;
        const uint8_t gpio = externalReset->getGpio();
        if (!validResetGpio(gpio) ||
            !gpioManager->acquirePin(gpio, GpioOwner::EXTERNAL_RESET)) return false;
        if (!gpioManager->configurePinOwned(gpio, GpioMode::MODE_INPUT_PULLUP,
                                             GpioOwner::EXTERNAL_RESET)) {
            gpioManager->releasePin(gpio, GpioOwner::EXTERNAL_RESET);
            return false;
        }
        resetLastRawState = digitalRead(gpio);
        resetStableState = resetLastRawState;
        resetLastDebounceTime = millis();
        return true;
    }

    bool applyExternalResetConfiguration(bool enabled, uint8_t gpio) {
        if (!validResetGpio(gpio)) return false;
        const bool wasEnabled = externalReset->isEnabled();
        const uint8_t oldGpio = externalReset->getGpio();
        const bool sameOwnedPin = wasEnabled && enabled && oldGpio == gpio &&
            gpioManager->isOwnedBy(oldGpio, GpioOwner::EXTERNAL_RESET);
        bool acquiredNewPin = false;

        if (enabled && !sameOwnedPin) {
            if (!gpioManager->acquirePin(gpio, GpioOwner::EXTERNAL_RESET)) return false;
            acquiredNewPin = true;
            if (!gpioManager->configurePinOwned(gpio, GpioMode::MODE_INPUT_PULLUP,
                                                 GpioOwner::EXTERNAL_RESET)) {
                gpioManager->releasePin(gpio, GpioOwner::EXTERNAL_RESET);
                return false;
            }
        }

        if (!externalReset->saveConfiguration(enabled, gpio)) {
            if (acquiredNewPin) gpioManager->releasePin(gpio, GpioOwner::EXTERNAL_RESET);
            return false;
        }

        if (wasEnabled && (!enabled || oldGpio != gpio)) {
            if (!gpioManager->releasePin(oldGpio, GpioOwner::EXTERNAL_RESET)) {
                // Keep configuration/runtime consistent if an unexpected owner
                // mismatch occurs; the newly saved target remains authoritative.
                Serial.printf("[PeripheralManager] Warning: failed to release previous Reset GPIO%u.\n", oldGpio);
            }
        }
        if (enabled) {
            resetLastRawState = digitalRead(gpio);
            resetStableState = resetLastRawState;
            resetLastDebounceTime = millis();
        }
        externalReset->notifyChanged();
        return true;
    }

    void pollExternalReset() {
        if (!externalReset->isEnabled()) return;
        const uint8_t gpio = externalReset->getGpio();
        uint8_t raw = HIGH;
        if (!gpioManager->readPinOwned(gpio, raw, GpioOwner::EXTERNAL_RESET)) return;
        const unsigned long now = millis();
        if (raw != resetLastRawState) {
            resetLastRawState = raw;
            resetLastDebounceTime = now;
        }
        if (now - resetLastDebounceTime < EXTERNAL_RESET_DEBOUNCE_MS) return;
        if (resetStableState != resetLastRawState) {
            resetStableState = resetLastRawState;
            if (resetStableState == LOW) externalReset->requestRestart();
        }
    }

    bool ready() const {
        return initialized && gpioManager && adcManager && configStore && externalReset &&
               adcManager->isInitialized() && configStore->isInitialized() &&
               externalReset->isInitialized();
    }

    static uint16_t ownerIdFor(uint8_t gpio) {
        return static_cast<uint16_t>(gpio) + 1;
    }

    static void makeId(uint8_t gpio, char* out, size_t size) {
        snprintf(out, size, "gpio-%u", static_cast<unsigned int>(gpio));
    }

    static void handleAdcUpdate(void* context, const AdcChannelState& adcState) {
        ControllerPeripheralManager* self =
            static_cast<ControllerPeripheralManager*>(context);
        if (!self) return;
        PeripheralRuntimeState runtime;
        if (!self->registry.getByGpio(adcState.gpio, runtime) ||
            runtime.type != PeripheralType::ADC ||
            runtime.status != PeripheralLifecycle::RUNNING)
            return;
        const bool wasValid = runtime.adcDataValid;
        const uint16_t previousRaw = runtime.adcRaw;
        const bool valueChanged = (wasValid != adcState.valid) ||
            (adcState.valid && (!wasValid ||
             abs(static_cast<int>(adcState.raw) - static_cast<int>(previousRaw)) >=
                 ADC_CHANGE_THRESHOLD_RAW));

        runtime.adcRaw = adcState.raw;
        runtime.adcVoltageMv = adcState.voltageMv;
        runtime.adcDataValid = adcState.valid;
        self->registry.upsert(runtime);
        if (valueChanged) {
            const int assignmentIndex = self->desiredConfig.findByGpio(adcState.gpio);
            if (assignmentIndex >= 0) {
                self->notify(PeripheralEventType::VALUE_CHANGED,
                    self->desiredConfig.assignments[assignmentIndex], runtime);
            }
        }
    }

    static bool assignmentChanged(const PeripheralAssignment& a,
                                  const PeripheralAssignment& b) {
        return a.gpio != b.gpio || a.type != b.type || a.enabled != b.enabled ||
            strcmp(a.name, b.name) != 0 || strcmp(a.settingsJson, b.settingsJson) != 0;
    }

    void notify(PeripheralEventType event,
                const PeripheralAssignment& assignment,
                const PeripheralRuntimeState& runtime) {
        if (changeCallback) changeCallback(changeCallbackContext, event, assignment, runtime);
    }

    void notifyCurrent(PeripheralEventType event,
                       const PeripheralAssignment& assignment) {
        PeripheralRuntimeState runtime;
        if (!registry.getByGpio(assignment.gpio, runtime)) fillState(assignment, runtime);
        notify(event, assignment, runtime);
    }

    bool seedDefaultAdcAssignments() {
        PeripheralConfig defaults;
        defaults.clear();
        appendDefaultAdc(defaults, 1, "Potentiometer 1");
        appendDefaultAdc(defaults, 3, "Potentiometer 2");

        if (!configStore->save(defaults)) return false;
        desiredConfig = defaults;
        Serial.printf("[PeripheralManager] Seeded %u default ADC assignment(s).\n",
            static_cast<unsigned int>(desiredConfig.count));
        return true;
    }

    static void appendDefaultAdc(PeripheralConfig& config,
                                 uint8_t gpio, const char* name) {
        const PinInfo* info = findBoardPin(gpio);
        if (!info || isPinReserved(gpio) ||
            info->adcUnit == ADC_UNIT_NONE || info->adcChannel < 0 ||
            config.count >= PERIPHERAL_MAX_ASSIGNMENTS)
            return;
        PeripheralAssignment& assignment = config.assignments[config.count++];
        assignment.gpio = gpio;
        assignment.type = PeripheralType::ADC;
        strncpy(assignment.name, name, sizeof(assignment.name) - 1);
        assignment.enabled = true;
        strcpy(assignment.settingsJson, "{}");
    }

    bool isValidAssignment(const PeripheralAssignment& a,
                           const PeripheralConfig& existing,
                           int ignoredGpio = -1) const {
        if (!isBoardPinExposed(a.gpio) || isPinReserved(a.gpio)) return false;
        for (size_t i = 0; i < existing.count; ++i) {
            if (static_cast<int>(existing.assignments[i].gpio) == ignoredGpio) continue;
            if (existing.assignments[i].gpio == a.gpio) return false;
        }
        const size_t nameLength = strnlen(a.name, sizeof(a.name));
        if (nameLength == 0 || nameLength > PERIPHERAL_NAME_MAX_LENGTH)
            return false;
        switch (a.type) {
            case PeripheralType::DIGITAL_INPUT:
            case PeripheralType::DIGITAL_OUTPUT:
            case PeripheralType::DIGITAL_OUTPUT_OPEN_DRAIN:
            case PeripheralType::DIGITAL_INPUT_PULLUP:
            case PeripheralType::DIGITAL_INPUT_PULLDOWN:
            case PeripheralType::ADC:
                return true;
            case PeripheralType::PWM:
                return isValidPwmSettings(a.settingsJson);
            default:
                return false;
        }
    }

    bool isValidPwmSettings(const char* settingsJson) const {
        uint32_t frequency = 5000;
        uint8_t resolution = 8;
        JsonDocument settings;
        const DeserializationError error = deserializeJson(settings, settingsJson);
        if (error || !settings.is<JsonObject>()) return false;
        if (settings.containsKey("frequency")) {
            if (!settings["frequency"].is<uint32_t>()) return false;
            frequency = settings["frequency"].as<uint32_t>();
        }
        if (settings.containsKey("resolution")) {
            if (!settings["resolution"].is<uint8_t>()) return false;
            resolution = settings["resolution"].as<uint8_t>();
        }
        return ControllerPwmManager::isValidConfiguration(frequency, resolution);
    }

    void readPwmSettings(const char* settingsJson,
                         uint32_t& frequency, uint8_t& resolution) const {
        frequency = 5000;
        resolution = 8;
        JsonDocument settings;
        if (deserializeJson(settings, settingsJson) || !settings.is<JsonObject>()) return;
        if (settings["frequency"].is<uint32_t>())
            frequency = settings["frequency"].as<uint32_t>();
        if (settings["resolution"].is<uint8_t>())
            resolution = settings["resolution"].as<uint8_t>();
    }

    GpioMode toGpioMode(PeripheralType type) const {
        switch (type) {
            case PeripheralType::DIGITAL_INPUT: return GpioMode::MODE_INPUT;
            case PeripheralType::DIGITAL_OUTPUT: return GpioMode::MODE_OUTPUT;
            case PeripheralType::DIGITAL_OUTPUT_OPEN_DRAIN: return GpioMode::MODE_OUTPUT_OPEN_DRAIN;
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

        PeripheralRuntimeState state;
        fillState(a, state);
        state.status = PeripheralLifecycle::STARTING;
        registry.upsert(state);

        const uint16_t ownerId = ownerIdFor(a.gpio);
        if (a.type == PeripheralType::ADC) {
            if (!adcManager->addChannel(a.gpio, a.name, ownerId)) {
                setError(a, "ADC_START_FAILED",
                    "GPIO is not ADC-capable or is owned by another runtime component.");
                return false;
            }
            state.status = PeripheralLifecycle::RUNNING;
            registry.upsert(state);
            Serial.printf("[PeripheralManager] ADC %s started on GPIO%u.\n",
                state.id, a.gpio);
            return true;
        }

        if (a.type == PeripheralType::PWM) {
            if (!isValidPwmSettings(a.settingsJson)) {
                setError(a, "PWM_SETTINGS_INVALID",
                         "PWM settings must use frequency 1-40000 Hz and resolution 1-14 bits.");
                return false;
            }
            uint32_t frequency = 5000;
            uint8_t resolution = 8;
            readPwmSettings(a.settingsJson, frequency, resolution);
            if (!gpioManager->acquirePin(a.gpio, GpioOwner::PERIPHERAL, ownerId)) {
                setError(a, "GPIO_OWNED",
                         "GPIO is reserved or owned by another runtime component.");
                return false;
            }
            if (!gpioManager->configurePinOwned(a.gpio, GpioMode::MODE_OUTPUT,
                                                 GpioOwner::PERIPHERAL, ownerId)) {
                gpioManager->releasePin(a.gpio, GpioOwner::PERIPHERAL, ownerId);
                setError(a, "PWM_GPIO_CONFIG_FAILED", "GPIO output configuration failed.");
                return false;
            }
            if (!pwmManager.begin(a.gpio, frequency, resolution)) {
                gpioManager->releasePin(a.gpio, GpioOwner::PERIPHERAL, ownerId);
                setError(a, "PWM_START_FAILED",
                         "LEDC could not allocate or configure a PWM channel for this GPIO.");
                return false;
            }
            state.status = PeripheralLifecycle::RUNNING;
            state.pwmDataValid = true;
            state.pwmDuty = 0;
            state.pwmMaxDuty = pwmManager.maxDuty(a.gpio);
            state.pwmFrequency = frequency;
            state.pwmResolution = resolution;
            registry.upsert(state);
            Serial.printf("[PeripheralManager] PWM %s started on GPIO%u (%lu Hz, %u-bit).\n",
                state.id, a.gpio, static_cast<unsigned long>(frequency), resolution);
            return true;
        }

        const GpioMode mode = toGpioMode(a.type);
        if (mode == GpioMode::UNCONFIGURED) {
            setError(a, "PERIPHERAL_UNSUPPORTED", "Unsupported peripheral type.");
            return false;
        }

        if (!gpioManager->acquirePin(a.gpio, GpioOwner::PERIPHERAL, ownerId)) {
            setError(a, "GPIO_OWNED",
                     "GPIO is reserved or owned by another runtime component.");
            return false;
        }
        if (!gpioManager->configurePinOwned(
                a.gpio, mode, GpioOwner::PERIPHERAL, ownerId)) {
            gpioManager->releasePin(a.gpio, GpioOwner::PERIPHERAL, ownerId);
            setError(a, "PERIPHERAL_START_FAILED", "GPIO mode configuration failed.");
            return false;
        }

        state.status = PeripheralLifecycle::RUNNING;
        if (a.type == PeripheralType::DIGITAL_OUTPUT_OPEN_DRAIN) {
            // The output latch starts HIGH, which releases the open-drain line.
            // Do not sample the physical pin: without an external pull-up it floats.
            state.valueValid = true;
            state.value = HIGH;
        } else if (a.type == PeripheralType::DIGITAL_OUTPUT ||
                   a.type == PeripheralType::DIGITAL_INPUT ||
                   a.type == PeripheralType::DIGITAL_INPUT_PULLUP ||
                   a.type == PeripheralType::DIGITAL_INPUT_PULLDOWN) {
            uint8_t value = LOW;
            if (gpioManager->readPinOwned(a.gpio, value, GpioOwner::PERIPHERAL, ownerId)) {
                state.valueValid = true;
                state.value = value;
            }
        }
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
        if (a.type == PeripheralType::ADC) {
            if (!adcManager || !adcManager->removeChannel(a.gpio, ownerId)) {
                setError(a, "ADC_STOP_FAILED",
                         "ADC channel could not release its GPIO ownership.");
                return false;
            }
        } else {
            if (a.type == PeripheralType::PWM && !pwmManager.end(a.gpio)) {
                setError(a, "PWM_STOP_FAILED", "LEDC channel could not be detached.");
                return false;
            }
            if (gpioManager->isOwnedBy(a.gpio, GpioOwner::PERIPHERAL, ownerId)) {
                if (!gpioManager->releasePin(a.gpio, GpioOwner::PERIPHERAL, ownerId)) {
                    setError(a, "PERIPHERAL_STOP_FAILED",
                             "GPIO ownership release failed.");
                    return false;
                }
            } else if (gpioManager->getPinOwner(a.gpio) != GpioOwner::NONE) {
                setError(a, "GPIO_OWNER_MISMATCH",
                         "GPIO is owned by another runtime component.");
                return false;
            }
        }
        setStoppedState(a);
        return true;
    }
};

#endif // ESP32_C3_CONTROLLER_PERIPHERAL_MANAGER_H
