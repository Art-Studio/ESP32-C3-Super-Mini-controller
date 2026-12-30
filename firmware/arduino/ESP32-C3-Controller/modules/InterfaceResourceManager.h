#ifndef ESP32_C3_CONTROLLER_INTERFACE_RESOURCE_MANAGER_H
#define ESP32_C3_CONTROLLER_INTERFACE_RESOURCE_MANAGER_H

#include <Arduino.h>
#include <string.h>

#include "GpioManager.h"

// This layer arbitrates controller instances and their complete GPIO sets.
// It deliberately does not initialize I2C/SPI/UART hardware or persist config.
enum class InterfaceResourceType : uint8_t {
    I2C,
    SPI,
    UART
};

enum class InterfaceResourceState : uint8_t {
    FREE,
    RESERVED
};

struct InterfaceResourceDefinition {
    const char* id;
    InterfaceResourceType type;
    uint8_t controller;
    const uint8_t* gpios;
    size_t gpioCount;
};

struct InterfaceResourceSnapshot {
    char id[12];
    InterfaceResourceType type;
    uint8_t controller;
    uint16_t ownerId;
    InterfaceResourceState state;
    uint8_t gpios[BOARD_PIN_COUNT];
    uint8_t gpioCount;
};

class ControllerInterfaceResourceManager {
public:
    bool begin(ControllerGpioManager& gpio) {
        if (initialized) return gpioManager == &gpio;

        gpioManager = &gpio;
        memset(resources, 0, sizeof(resources));
        initialized = true;
        Serial.println("[InterfaceResources] Resource arbiter initialized.");
        return true;
    }

    // Reserve a controller and its complete GPIO set as one logical operation.
    // GPIO acquisition itself is atomic in GpioManager. The controller slot is
    // committed only after GPIO acquisition succeeds.
    bool reserve(const InterfaceResourceDefinition& definition) {
        if (!initialized || !gpioManager || !isValidDefinition(definition))
            return false;

        if (findSlot(definition.id) >= 0 ||
            isControllerReserved(definition.type, definition.controller))
            return false;

        const int freeSlot = findFreeSlot();
        if (freeSlot < 0) return false;

        const uint16_t ownerId = ownerIdFor(definition.type);
        if (!gpioManager->acquirePins(
                definition.gpios, definition.gpioCount,
                GpioOwner::INTERFACE, ownerId))
            return false;

        InterfaceResourceSnapshot& resource = resources[freeSlot];
        memset(&resource, 0, sizeof(resource));
        strncpy(resource.id, definition.id, sizeof(resource.id) - 1);
        resource.type = definition.type;
        resource.controller = definition.controller;
        resource.ownerId = ownerId;
        resource.state = InterfaceResourceState::RESERVED;
        resource.gpioCount = static_cast<uint8_t>(definition.gpioCount);
        for (size_t i = 0; i < definition.gpioCount; ++i)
            resource.gpios[i] = definition.gpios[i];

        ++resourceCount;
        return true;
    }

    // Release is all-or-nothing. Keep the controller reservation if GPIO
    // ownership validation fails, so the manager cannot expose a partial state.
    bool release(const char* id) {
        if (!initialized || !gpioManager || !id || !id[0]) return false;

        const int slot = findSlot(id);
        if (slot < 0) return false;

        InterfaceResourceSnapshot& resource = resources[slot];
        if (!gpioManager->releasePins(
                resource.gpios, resource.gpioCount,
                GpioOwner::INTERFACE, resource.ownerId))
            return false;

        memset(&resource, 0, sizeof(resource));
        if (resourceCount > 0) --resourceCount;
        return true;
    }

    bool get(const char* id, InterfaceResourceSnapshot& out) const {
        if (!id || !id[0]) return false;
        const int slot = findSlot(id);
        if (slot < 0) return false;
        out = resources[slot];
        return true;
    }

    // Enumerate active resources by ordinal, independent of internal slot gaps.
    bool getAt(size_t index, InterfaceResourceSnapshot& out) const {
        size_t activeIndex = 0;
        for (size_t slot = 0; slot < MAX_RESOURCES; ++slot) {
            if (resources[slot].state != InterfaceResourceState::RESERVED)
                continue;
            if (activeIndex == index) {
                out = resources[slot];
                return true;
            }
            ++activeIndex;
        }
        return false;
    }

    size_t count() const {
        return resourceCount;
    }

    bool isControllerReserved(
        InterfaceResourceType type, uint8_t controller) const {
        for (size_t i = 0; i < MAX_RESOURCES; ++i) {
            if (resources[i].state == InterfaceResourceState::RESERVED &&
                resources[i].type == type &&
                resources[i].controller == controller)
                return true;
        }
        return false;
    }

    static const char* typeToString(InterfaceResourceType type) {
        switch (type) {
            case InterfaceResourceType::I2C: return "I2C";
            case InterfaceResourceType::SPI: return "SPI";
            case InterfaceResourceType::UART: return "UART";
            default: return "UNKNOWN";
        }
    }

private:
    static constexpr size_t MAX_RESOURCES = 3;

    ControllerGpioManager* gpioManager = nullptr;
    InterfaceResourceSnapshot resources[MAX_RESOURCES] = {};
    size_t resourceCount = 0;
    bool initialized = false;

    static bool isValidDefinition(
        const InterfaceResourceDefinition& definition) {
        if (!definition.id || !definition.gpios ||
            definition.gpioCount == 0 ||
            definition.gpioCount > BOARD_PIN_COUNT)
            return false;

        switch (definition.type) {
            case InterfaceResourceType::I2C:
                return strcmp(definition.id, "i2c-0") == 0 &&
                       definition.controller == 0;
            case InterfaceResourceType::SPI:
                return strcmp(definition.id, "spi-0") == 0 &&
                       definition.controller == 2;
            case InterfaceResourceType::UART:
                return strcmp(definition.id, "uart-1") == 0 &&
                       definition.controller == 1;
            default:
                return false;
        }
    }

    static uint16_t ownerIdFor(InterfaceResourceType type) {
        switch (type) {
            case InterfaceResourceType::I2C: return 0x3501;
            case InterfaceResourceType::SPI: return 0x3502;
            case InterfaceResourceType::UART: return 0x3503;
            default: return 0;
        }
    }

    int findSlot(const char* id) const {
        if (!id) return -1;
        for (size_t i = 0; i < MAX_RESOURCES; ++i) {
            if (resources[i].state == InterfaceResourceState::RESERVED &&
                strcmp(resources[i].id, id) == 0)
                return static_cast<int>(i);
        }
        return -1;
    }

    int findFreeSlot() const {
        for (size_t i = 0; i < MAX_RESOURCES; ++i)
            if (resources[i].state == InterfaceResourceState::FREE)
                return static_cast<int>(i);
        return -1;
    }
};

#endif // ESP32_C3_CONTROLLER_INTERFACE_RESOURCE_MANAGER_H
