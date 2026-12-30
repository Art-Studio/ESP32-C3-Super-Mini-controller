#ifndef ESP32_C3_CONTROLLER_GPIO_MANAGER_H
#define ESP32_C3_CONTROLLER_GPIO_MANAGER_H

#include <Arduino.h>
#include "../config/Config.h"
#include "../config/Pins.h"

enum class GpioMode : uint8_t {
    UNCONFIGURED,
    MODE_INPUT,
    MODE_OUTPUT,
    MODE_OUTPUT_OPEN_DRAIN,
    MODE_INPUT_PULLUP,
    MODE_INPUT_PULLDOWN
};

enum class GpioOwner : uint8_t {
    NONE, EXTERNAL_RESET, ADC, DEEP_SLEEP, ONBOARD_LED, PERIPHERAL, INTERFACE
};

static inline const char* gpioOwnerToString(GpioOwner owner) {
    switch (owner) {
        case GpioOwner::EXTERNAL_RESET: return "EXTERNAL_RESET";
        case GpioOwner::ADC: return "ADC";
        case GpioOwner::DEEP_SLEEP: return "DEEP_SLEEP";
        case GpioOwner::ONBOARD_LED: return "ONBOARD_LED";
        case GpioOwner::PERIPHERAL: return "PERIPHERAL";
        case GpioOwner::INTERFACE: return "INTERFACE";
        default: return "NONE";
    }
}

struct GpioPinState {
    uint8_t gpio;
    GpioMode mode;
    bool configured;
};

typedef void (*GpioChangeCallback)(
    void*, const GpioPinState&, uint8_t, bool, bool, bool
);

class ControllerGpioManager {
public:
    void begin() {
        for (size_t i = 0; i < BOARD_PIN_COUNT; ++i) {
            pinOwners[i] = GpioOwner::NONE;
            pinOwnerIds[i] = 0;
            pinStates[i] = { BOARD_PINS[i].gpio, GpioMode::UNCONFIGURED, false };
            lastValues[i] = 0;
            valueValid[i] = false;
        }
        lastUpdate = millis();
        Serial.println("[GPIO] Manager initialized.");
        Serial.printf("[GPIO] Available pins: %u\n",
            static_cast<unsigned int>(BOARD_PIN_COUNT));
        for (size_t i = 0; i < BOARD_PIN_COUNT; ++i) {
            if (BOARD_PINS[i].reserved) {
                Serial.printf("[GPIO] GPIO%u reserved: %s\n",
                    BOARD_PINS[i].gpio, BOARD_PINS[i].function);
            }
        }
    }

    void setChangeCallback(GpioChangeCallback callback, void* context) {
        changeCallback = callback;
        callbackContext = context;
    }

    // GpioManager performs physical reads itself, including for owned pins.
    // This keeps polling centralized while ordinary callers remain isolated.
    void pollChanges() {
        const unsigned long now = millis();
        if (now - lastUpdate < GPIO_UPDATE_INTERVAL_MS) return;
        lastUpdate = now;
        for (size_t i = 0; i < BOARD_PIN_COUNT; ++i) {
            if (!pinStates[i].configured ||
                pinStates[i].mode == GpioMode::MODE_OUTPUT ||
                pinStates[i].mode == GpioMode::MODE_OUTPUT_OPEN_DRAIN) continue;
            const uint8_t value = digitalRead(pinStates[i].gpio);
            if (!valueValid[i] || lastValues[i] != value) {
                const bool changed = valueValid[i] && lastValues[i] != value;
                lastValues[i] = value;
                valueValid[i] = true;
                if (changed) notifyChange(i, value, false, true);
            }
        }
    }

    bool acquirePin(uint8_t gpio, GpioOwner owner, uint16_t ownerId = 0) {
        if (owner == GpioOwner::NONE || !isBoardPinExposed(gpio) ||
            isPinReserved(gpio)) return false;
        const int index = findPinIndex(gpio);
        if (index < 0 || pinOwners[index] != GpioOwner::NONE ||
            pinStates[index].configured) return false;
        pinOwners[index] = owner;
        pinOwnerIds[index] = ownerId;
        pinStates[index].configured = false;
        pinStates[index].mode = GpioMode::UNCONFIGURED;
        valueValid[index] = false;
        return true;
    }

    bool releasePin(uint8_t gpio, GpioOwner owner, uint16_t ownerId = 0) {
        const int index = findPinIndex(gpio);
        if (index < 0 || owner == GpioOwner::NONE ||
            pinOwners[index] != owner || pinOwnerIds[index] != ownerId)
            return false;
        pinMode(gpio, INPUT);
        pinOwners[index] = GpioOwner::NONE;
        pinOwnerIds[index] = 0;
        pinStates[index].configured = false;
        pinStates[index].mode = GpioMode::UNCONFIGURED;
        valueValid[index] = false;
        notifyOwnershipChange(static_cast<size_t>(index));
        return true;
    }

    // Acquire a complete interface pin set atomically. Validate every pin
    // before changing any ownership state, so failure leaves the set untouched.
    bool acquirePins(const uint8_t* gpios, size_t count,
                     GpioOwner owner, uint16_t ownerId = 0) {
        if (!gpios || count == 0 || count > BOARD_PIN_COUNT ||
            owner == GpioOwner::NONE) return false;

        int indices[BOARD_PIN_COUNT];
        for (size_t i = 0; i < count; ++i) {
            if (!isBoardPinExposed(gpios[i]) || isPinReserved(gpios[i]))
                return false;

            for (size_t j = 0; j < i; ++j)
                if (gpios[j] == gpios[i]) return false;

            const int index = findPinIndex(gpios[i]);
            if (index < 0 || pinOwners[index] != GpioOwner::NONE ||
                pinStates[index].configured) return false;
            indices[i] = index;
        }

        for (size_t i = 0; i < count; ++i) {
            const size_t index = static_cast<size_t>(indices[i]);
            pinOwners[index] = owner;
            pinOwnerIds[index] = ownerId;
            pinStates[index].configured = false;
            pinStates[index].mode = GpioMode::UNCONFIGURED;
            valueValid[index] = false;
        }
        return true;
    }

    // Release is all-or-nothing. Every pin must match the exact owner and ID
    // before any pin is returned to the free pool.
    bool releasePins(const uint8_t* gpios, size_t count,
                     GpioOwner owner, uint16_t ownerId = 0) {
        if (!gpios || count == 0 || count > BOARD_PIN_COUNT ||
            owner == GpioOwner::NONE) return false;

        int indices[BOARD_PIN_COUNT];
        for (size_t i = 0; i < count; ++i) {
            for (size_t j = 0; j < i; ++j)
                if (gpios[j] == gpios[i]) return false;

            const int index = findPinIndex(gpios[i]);
            if (index < 0 || pinOwners[index] != owner ||
                pinOwnerIds[index] != ownerId) return false;
            indices[i] = index;
        }

        for (size_t i = 0; i < count; ++i) {
            const size_t index = static_cast<size_t>(indices[i]);
            pinMode(gpios[i], INPUT);
            pinOwners[index] = GpioOwner::NONE;
            pinOwnerIds[index] = 0;
            pinStates[index].configured = false;
            pinStates[index].mode = GpioMode::UNCONFIGURED;
            valueValid[index] = false;
        }

        for (size_t i = 0; i < count; ++i)
            notifyOwnershipChange(static_cast<size_t>(indices[i]));
        return true;
    }

    bool isOwnedBy(uint8_t gpio, GpioOwner owner, uint16_t ownerId = 0) const {
        const int index = findPinIndex(gpio);
        return index >= 0 && owner != GpioOwner::NONE &&
            pinOwners[index] == owner && pinOwnerIds[index] == ownerId;
    }

    GpioOwner getPinOwner(uint8_t gpio) const {
        const int index = findPinIndex(gpio);
        return index >= 0 ? pinOwners[index] : GpioOwner::NONE;
    }

    uint16_t getPinOwnerId(uint8_t gpio) const {
        const int index = findPinIndex(gpio);
        return index >= 0 ? pinOwnerIds[index] : 0;
    }

    bool isRuntimeReserved(uint8_t gpio) const {
        // Only system-owned pins are reported as RESERVED in GPIO metadata.
        // User peripherals and ADC channels are occupied (USED), not reserved.
        const GpioOwner owner = getPinOwner(gpio);
        return owner == GpioOwner::EXTERNAL_RESET ||
               owner == GpioOwner::DEEP_SLEEP ||
               owner == GpioOwner::ONBOARD_LED;
    }

    bool isRuntimeOwned(uint8_t gpio) const {
        return getPinOwner(gpio) != GpioOwner::NONE;
    }

    // Legacy APIs intentionally reject every runtime-owned pin.
    bool configurePin(uint8_t gpio, GpioMode mode) {
        if (isPinReserved(gpio) || isRuntimeOwned(gpio)) {
            Serial.printf("[GPIO] GPIO%u is reserved. Configuration rejected.\n", gpio);
            return false;
        }
        return configurePinInternal(gpio, mode);
    }

    bool writePin(uint8_t gpio, bool value) {
        if (isPinReserved(gpio) || isRuntimeOwned(gpio)) return false;
        return writePinInternal(gpio, value);
    }

    bool readPin(uint8_t gpio, uint8_t& value) const {
        if (isPinReserved(gpio) || isRuntimeOwned(gpio)) return false;
        return readPinInternal(gpio, value);
    }

    // Owner-aware APIs require an exact owner category and instance ID match.
    bool configurePinOwned(uint8_t gpio, GpioMode mode,
                           GpioOwner owner, uint16_t ownerId = 0) {
        if (!isOwnedBy(gpio, owner, ownerId)) return false;
        return configurePinInternal(gpio, mode);
    }

    bool writePinOwned(uint8_t gpio, bool value,
                       GpioOwner owner, uint16_t ownerId = 0) {
        if (!isOwnedBy(gpio, owner, ownerId)) return false;
        return writePinInternal(gpio, value);
    }

    bool readPinOwned(uint8_t gpio, uint8_t& value,
                      GpioOwner owner, uint16_t ownerId = 0) const {
        if (!isOwnedBy(gpio, owner, ownerId)) return false;
        return readPinInternal(gpio, value);
    }

    bool getPinState(uint8_t gpio, GpioPinState& state) const {
        const int index = findPinIndex(gpio);
        if (index < 0) return false;
        state = pinStates[index];
        return true;
    }

    bool isConfigured(uint8_t gpio) const {
        const int index = findPinIndex(gpio);
        return index >= 0 && pinStates[index].configured;
    }

    static const char* modeToString(GpioMode mode) {
        switch (mode) {
            case GpioMode::MODE_INPUT: return "INPUT";
            case GpioMode::MODE_OUTPUT: return "OUTPUT";
            case GpioMode::MODE_OUTPUT_OPEN_DRAIN: return "OUTPUT_OPEN_DRAIN";
            case GpioMode::MODE_INPUT_PULLUP: return "INPUT_PULLUP";
            case GpioMode::MODE_INPUT_PULLDOWN: return "INPUT_PULLDOWN";
            default: return "UNCONFIGURED";
        }
    }

private:
    GpioPinState pinStates[BOARD_PIN_COUNT];
    uint8_t lastValues[BOARD_PIN_COUNT] = {};
    GpioOwner pinOwners[BOARD_PIN_COUNT] = {};
    uint16_t pinOwnerIds[BOARD_PIN_COUNT] = {};
    bool valueValid[BOARD_PIN_COUNT] = {};
    GpioChangeCallback changeCallback = nullptr;
    void* callbackContext = nullptr;
    unsigned long lastUpdate = 0;

    bool configurePinInternal(uint8_t gpio, GpioMode mode) {
        const int index = findPinIndex(gpio);
        if (index < 0 || mode == GpioMode::UNCONFIGURED) return false;
        const bool modeChanged = !pinStates[index].configured ||
            pinStates[index].mode != mode;
        switch (mode) {
            case GpioMode::MODE_INPUT: pinMode(gpio, INPUT); break;
            case GpioMode::MODE_OUTPUT:
                digitalWrite(gpio, LOW); pinMode(gpio, OUTPUT); break;
            case GpioMode::MODE_OUTPUT_OPEN_DRAIN:
                // HIGH means release (high impedance), not drive 3.3 V.
                digitalWrite(gpio, HIGH); pinMode(gpio, OUTPUT_OPEN_DRAIN); break;
            case GpioMode::MODE_INPUT_PULLUP: pinMode(gpio, INPUT_PULLUP); break;
            case GpioMode::MODE_INPUT_PULLDOWN: pinMode(gpio, INPUT_PULLDOWN); break;
            default: return false;
        }
        pinStates[index].mode = mode;
        pinStates[index].configured = true;
        uint8_t value = 0;
        // For open-drain outputs, expose the output latch command (HIGH/released),
        // not the physical line voltage, which depends on the external pull-up.
        const bool valid = mode == GpioMode::MODE_OUTPUT_OPEN_DRAIN
            ? (value = HIGH, true)
            : readPinInternal(gpio, value);
        const bool valueChanged = valid && valueValid[index] &&
            lastValues[index] != value;
        if (valid) {
            lastValues[index] = value;
            valueValid[index] = true;
        } else {
            valueValid[index] = false;
        }
        if (modeChanged || valueChanged)
            notifyChange(index, value, modeChanged, valueChanged);
        Serial.printf("[GPIO] GPIO%u configured.\n", gpio);
        return true;
    }

    bool writePinInternal(uint8_t gpio, bool value) {
        const int index = findPinIndex(gpio);
        if (index < 0 || !pinStates[index].configured ||
            (pinStates[index].mode != GpioMode::MODE_OUTPUT &&
             pinStates[index].mode != GpioMode::MODE_OUTPUT_OPEN_DRAIN)) return false;
        const uint8_t newValue = value ? HIGH : LOW;
        const bool changed = !valueValid[index] || lastValues[index] != newValue;
        digitalWrite(gpio, newValue);
        lastValues[index] = newValue;
        valueValid[index] = true;
        if (changed) notifyChange(index, newValue, false, true);
        return true;
    }

    bool readPinInternal(uint8_t gpio, uint8_t& value) const {
        const int index = findPinIndex(gpio);
        if (index < 0 || !pinStates[index].configured) return false;
        value = digitalRead(gpio);
        return true;
    }

    void notifyChange(size_t index, uint8_t value,
                      bool modeChanged, bool valueChanged) {
        if (!changeCallback) return;
        changeCallback(callbackContext, pinStates[index], value, true,
                       modeChanged, valueChanged);
    }

    void notifyOwnershipChange(size_t index) {
        if (!changeCallback) return;
        changeCallback(callbackContext, pinStates[index], 0, false, true, false);
    }

    int findPinIndex(uint8_t gpio) const {
        for (size_t i = 0; i < BOARD_PIN_COUNT; ++i)
            if (pinStates[i].gpio == gpio) return static_cast<int>(i);
        return -1;
    }
};

#endif // ESP32_C3_CONTROLLER_GPIO_MANAGER_H
