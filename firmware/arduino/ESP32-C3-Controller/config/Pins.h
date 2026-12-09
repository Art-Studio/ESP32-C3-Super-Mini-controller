#ifndef ESP32_C3_CONTROLLER_PINS_H
#define ESP32_C3_CONTROLLER_PINS_H

#include <stdint.h>
#include <stddef.h>

// Hardware restriction flags
enum PinFlags : uint8_t {
    PIN_FLAG_NONE       = 0,
    PIN_FLAG_STRAPPING  = 1 << 0,
    PIN_FLAG_JTAG       = 1 << 1,
    PIN_FLAG_UART       = 1 << 2,
    PIN_FLAG_ONBOARD_LED = 1 << 3,
    PIN_FLAG_BOOT_BUTTON = 1 << 4
};

// ADC unit
enum AdcUnit : int8_t {
    ADC_UNIT_NONE = -1,
    ADC_UNIT_1 = 1,
    ADC_UNIT_2 = 2
};

// Physical pin description
struct PinInfo {
    uint8_t gpio;
    const char* label;
    AdcUnit adcUnit;
    int8_t adcChannel;
    uint8_t flags;
    bool recommended;
};

// ESP32-C3 Super Mini exposed GPIO pins
// GPIO12-GPIO17 are reserved for SPI Flash.
// GPIO18-GPIO19 are used by USB Serial/JTAG.

static const PinInfo BOARD_PINS[] = {
    { 0,  "GPIO0",  ADC_UNIT_1, 0, PIN_FLAG_NONE, true  },
    { 1,  "GPIO1",  ADC_UNIT_1, 1, PIN_FLAG_NONE, true  },
    { 2,  "GPIO2",  ADC_UNIT_1, 2, PIN_FLAG_STRAPPING, false },
    { 3,  "GPIO3",  ADC_UNIT_1, 3, PIN_FLAG_NONE, true  },
    { 4,  "GPIO4",  ADC_UNIT_1, 4, PIN_FLAG_JTAG, false },
    { 5,  "GPIO5",  ADC_UNIT_2, 0, PIN_FLAG_JTAG, false },
    { 6,  "GPIO6",  ADC_UNIT_NONE, -1, PIN_FLAG_JTAG, false },
    { 7,  "GPIO7",  ADC_UNIT_NONE, -1, PIN_FLAG_JTAG, false },
    { 8,  "GPIO8",  ADC_UNIT_NONE, -1,
        PIN_FLAG_STRAPPING | PIN_FLAG_ONBOARD_LED, false },
    { 9,  "GPIO9",  ADC_UNIT_NONE, -1,
        PIN_FLAG_STRAPPING | PIN_FLAG_BOOT_BUTTON, false },
    { 10, "GPIO10", ADC_UNIT_NONE, -1, PIN_FLAG_NONE, true  },
    { 20, "GPIO20", ADC_UNIT_NONE, -1, PIN_FLAG_UART, false },
    { 21, "GPIO21", ADC_UNIT_NONE, -1, PIN_FLAG_UART, false }
};

static const size_t BOARD_PIN_COUNT =
    sizeof(BOARD_PINS) / sizeof(BOARD_PINS[0]);

// Find an exposed GPIO
static inline const PinInfo* findBoardPin(uint8_t gpio) {
    for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
        if (BOARD_PINS[i].gpio == gpio) {
            return &BOARD_PINS[i];
        }
    }

    return nullptr;
}

// Check whether GPIO is physically exposed
static inline bool isBoardPinExposed(uint8_t gpio) {
    return findBoardPin(gpio) != nullptr;
}

// Check whether GPIO is recommended for initial use
static inline bool isRecommendedPin(uint8_t gpio) {
    const PinInfo* pin = findBoardPin(gpio);
    return pin != nullptr && pin->recommended;
}

#endif // ESP32_C3_CONTROLLER_PINS_H
