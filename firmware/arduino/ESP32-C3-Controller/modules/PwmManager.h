#ifndef ESP32_C3_CONTROLLER_PWM_MANAGER_H
#define ESP32_C3_CONTROLLER_PWM_MANAGER_H

#include <Arduino.h>

// ESP32-C3 LEDC executor. Arduino-ESP32 Core 4.0.0 uses the pin-based
// ledcAttach()/ledcWrite()/ledcDetach() API; channel allocation is automatic.
class ControllerPwmManager {
public:
    bool begin(uint8_t gpio, uint32_t frequency, uint8_t resolutionBits) {
        if (!isValidConfiguration(frequency, resolutionBits)) return false;
        if (ledcAttached[gpio]) return false;
        if (!ledcAttach(gpio, frequency, resolutionBits)) return false;
        ledcAttached[gpio] = true;
        frequencies[gpio] = frequency;
        resolutions[gpio] = resolutionBits;
        duties[gpio] = 0;
        if (!ledcWrite(gpio, 0)) {
            ledcDetach(gpio);
            ledcAttached[gpio] = false;
            frequencies[gpio] = 0;
            resolutions[gpio] = 0;
            return false;
        }
        return true;
    }

    bool setDuty(uint8_t gpio, uint32_t duty) {
        if (!isAttached(gpio) || duty > maxDuty(gpio)) return false;
        if (!ledcWrite(gpio, duty)) return false;
        duties[gpio] = duty;
        return true;
    }

    bool end(uint8_t gpio) {
        if (!isAttached(gpio)) return true;
        const bool detached = ledcDetach(gpio);
        if (detached) {
            ledcAttached[gpio] = false;
            frequencies[gpio] = 0;
            resolutions[gpio] = 0;
            duties[gpio] = 0;
        }
        return detached;
    }

    bool isAttached(uint8_t gpio) const { return ledcAttached[gpio]; }
    uint32_t frequency(uint8_t gpio) const { return frequencies[gpio]; }
    uint8_t resolution(uint8_t gpio) const { return resolutions[gpio]; }
    uint32_t duty(uint8_t gpio) const { return duties[gpio]; }
    uint32_t maxDuty(uint8_t gpio) const {
        const uint8_t bits = resolutions[gpio];
        // Arduino-ESP32 Core 4.0.x LEDC uses an inclusive maximum:
        // 2^resolution is the exact 100% duty value.
        return bits == 0 ? 0 : (1UL << bits);
    }

    static bool isValidConfiguration(uint32_t frequency, uint8_t resolutionBits) {
        // Conservative supported operating envelope for ESP32-C3 LEDC.
        return frequency >= 1 && frequency <= 40000 &&
               resolutionBits >= 1 && resolutionBits <= 14;
    }

private:
    bool ledcAttached[256] = {};
    uint32_t frequencies[256] = {};
    uint32_t duties[256] = {};
    uint8_t resolutions[256] = {};
};

#endif // ESP32_C3_CONTROLLER_PWM_MANAGER_H
