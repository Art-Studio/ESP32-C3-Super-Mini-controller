#ifndef ESP32_C3_CONTROLLER_INTERFACE_CONFIG_H
#define ESP32_C3_CONTROLLER_INTERFACE_CONFIG_H

#include <Arduino.h>
#include <string.h>

#include "../config/Pins.h"

static constexpr uint16_t INTERFACE_CONFIG_SCHEMA_VERSION = 1;
static constexpr size_t INTERFACE_CONFIG_MAX_COUNT = 3;
static constexpr size_t INTERFACE_CONFIG_JSON_MAX_LENGTH = 2048;
static constexpr uint8_t INTERFACE_PIN_NONE = 0xFF;

enum class InterfaceConfigType : uint8_t {
    I2C,
    SPI,
    UART
};

enum class InterfaceParity : uint8_t {
    NONE,
    EVEN,
    ODD
};

static inline const char* interfaceConfigTypeToString(InterfaceConfigType type) {
    switch (type) {
        case InterfaceConfigType::I2C: return "I2C";
        case InterfaceConfigType::SPI: return "SPI";
        case InterfaceConfigType::UART: return "UART";
        default: return "UNKNOWN";
    }
}

static inline bool interfaceConfigTypeFromString(
    const char* value, InterfaceConfigType& type) {
    if (!value) return false;
    if (strcmp(value, "I2C") == 0) type = InterfaceConfigType::I2C;
    else if (strcmp(value, "SPI") == 0) type = InterfaceConfigType::SPI;
    else if (strcmp(value, "UART") == 0) type = InterfaceConfigType::UART;
    else return false;
    return true;
}

static inline const char* interfaceConfigId(InterfaceConfigType type) {
    switch (type) {
        case InterfaceConfigType::I2C: return "i2c-0";
        case InterfaceConfigType::SPI: return "spi-0";
        case InterfaceConfigType::UART: return "uart-1";
        default: return "";
    }
}

// Fixed-size record: no dynamic strings or runtime buffers are persisted.
struct InterfaceConfigRecord {
    bool configured = false;
    InterfaceConfigType type = InterfaceConfigType::I2C;
    bool enabled = false;

    // I2C
    uint8_t sda = INTERFACE_PIN_NONE;
    uint8_t scl = INTERFACE_PIN_NONE;
    uint32_t i2cFrequencyHz = 100000;

    // SPI. MISO, DC and RESET are optional and use INTERFACE_PIN_NONE.
    uint8_t sclk = INTERFACE_PIN_NONE;
    uint8_t mosi = INTERFACE_PIN_NONE;
    uint8_t miso = INTERFACE_PIN_NONE;
    uint8_t cs = INTERFACE_PIN_NONE;
    uint8_t dc = INTERFACE_PIN_NONE;
    uint8_t reset = INTERFACE_PIN_NONE;
    uint32_t spiFrequencyHz = 1000000;
    uint8_t spiMode = 0;
    bool spiMsbFirst = true;

    // UART1 only. UART0 is never representable in this schema.
    uint8_t tx = INTERFACE_PIN_NONE;
    uint8_t rx = INTERFACE_PIN_NONE;
    uint32_t baudRate = 115200;
    uint8_t dataBits = 8;
    InterfaceParity parity = InterfaceParity::NONE;
    uint8_t stopBits = 1;
};

struct InterfaceConfig {
    uint16_t schemaVersion = INTERFACE_CONFIG_SCHEMA_VERSION;
    size_t count = 0;
    InterfaceConfigRecord records[INTERFACE_CONFIG_MAX_COUNT] = {};

    void clear() {
        schemaVersion = INTERFACE_CONFIG_SCHEMA_VERSION;
        count = 0;
        memset(records, 0, sizeof(records));
        for (size_t i = 0; i < INTERFACE_CONFIG_MAX_COUNT; ++i) {
            records[i].type = InterfaceConfigType::I2C;
            records[i].sda = records[i].scl = INTERFACE_PIN_NONE;
            records[i].sclk = records[i].mosi = records[i].miso =
                records[i].cs = records[i].dc = records[i].reset =
                INTERFACE_PIN_NONE;
            records[i].tx = records[i].rx = INTERFACE_PIN_NONE;
            records[i].i2cFrequencyHz = 100000;
            records[i].spiFrequencyHz = 1000000;
            records[i].baudRate = 115200;
            records[i].dataBits = 8;
            records[i].parity = InterfaceParity::NONE;
            records[i].stopBits = 1;
            records[i].spiMsbFirst = true;
        }
    }

    int findByType(InterfaceConfigType type) const {
        for (size_t i = 0; i < count; ++i)
            if (records[i].configured && records[i].type == type)
                return static_cast<int>(i);
        return -1;
    }
};

static inline bool isValidInterfacePin(uint8_t gpio) {
    return gpio != INTERFACE_PIN_NONE &&
           isBoardPinExposed(gpio) && !isPinReserved(gpio);
}

static inline bool interfacePinsAreUnique(const uint8_t* pins, size_t count) {
    for (size_t i = 0; i < count; ++i) {
        if (!isValidInterfacePin(pins[i])) return false;
        for (size_t j = 0; j < i; ++j)
            if (pins[i] == pins[j]) return false;
    }
    return true;
}

static inline bool validateInterfaceConfigRecord(
    const InterfaceConfigRecord& record) {
    if (!record.configured) return true;

    switch (record.type) {
        case InterfaceConfigType::I2C: {
            const uint8_t pins[] = { record.sda, record.scl };
            return record.i2cFrequencyHz > 0 &&
                   record.i2cFrequencyHz <= 400000 &&
                   interfacePinsAreUnique(pins, sizeof(pins));
        }
        case InterfaceConfigType::SPI: {
            uint8_t pins[6];
            size_t count = 0;
            pins[count++] = record.sclk;
            pins[count++] = record.mosi;
            if (record.miso != INTERFACE_PIN_NONE) pins[count++] = record.miso;
            pins[count++] = record.cs;
            if (record.dc != INTERFACE_PIN_NONE) pins[count++] = record.dc;
            if (record.reset != INTERFACE_PIN_NONE) pins[count++] = record.reset;
            return record.spiFrequencyHz > 0 &&
                   record.spiMode <= 3 &&
                   interfacePinsAreUnique(pins, count);
        }
        case InterfaceConfigType::UART: {
            const uint8_t pins[] = { record.tx, record.rx };
            return record.baudRate > 0 &&
                   record.dataBits >= 5 && record.dataBits <= 8 &&
                   (record.parity == InterfaceParity::NONE ||
                    record.parity == InterfaceParity::EVEN ||
                    record.parity == InterfaceParity::ODD) &&
                   (record.stopBits == 1 || record.stopBits == 2) &&
                   interfacePinsAreUnique(pins, sizeof(pins));
        }
        default:
            return false;
    }
}

static inline bool validateInterfaceConfig(const InterfaceConfig& config) {
    if (config.schemaVersion != INTERFACE_CONFIG_SCHEMA_VERSION ||
        config.count > INTERFACE_CONFIG_MAX_COUNT)
        return false;

    for (size_t i = 0; i < config.count; ++i) {
        const InterfaceConfigRecord& current = config.records[i];
        if (!current.configured || !validateInterfaceConfigRecord(current))
            return false;

        for (size_t j = 0; j < i; ++j) {
            const InterfaceConfigRecord& previous = config.records[j];
            if (previous.type == current.type) return false;
            if (!previous.enabled || !current.enabled) continue;

            uint8_t previousPins[6];
            size_t previousCount = 0;
            uint8_t currentPins[6];
            size_t currentCount = 0;

            const auto appendPins = [](const InterfaceConfigRecord& item,
                                       uint8_t* output, size_t& outputCount) {
                if (item.type == InterfaceConfigType::I2C) {
                    output[outputCount++] = item.sda;
                    output[outputCount++] = item.scl;
                } else if (item.type == InterfaceConfigType::SPI) {
                    output[outputCount++] = item.sclk;
                    output[outputCount++] = item.mosi;
                    if (item.miso != INTERFACE_PIN_NONE) output[outputCount++] = item.miso;
                    output[outputCount++] = item.cs;
                    if (item.dc != INTERFACE_PIN_NONE) output[outputCount++] = item.dc;
                    if (item.reset != INTERFACE_PIN_NONE) output[outputCount++] = item.reset;
                } else {
                    output[outputCount++] = item.tx;
                    output[outputCount++] = item.rx;
                }
            };
            appendPins(previous, previousPins, previousCount);
            appendPins(current, currentPins, currentCount);
            for (size_t a = 0; a < previousCount; ++a)
                for (size_t b = 0; b < currentCount; ++b)
                    if (previousPins[a] == currentPins[b]) return false;
        }
    }
    return true;
}

#endif // ESP32_C3_CONTROLLER_INTERFACE_CONFIG_H
