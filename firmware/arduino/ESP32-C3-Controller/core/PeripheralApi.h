#ifndef ESP32_C3_CONTROLLER_PERIPHERAL_API_H
#define ESP32_C3_CONTROLLER_PERIPHERAL_API_H

#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>
#include <string.h>

#include "../config/Pins.h"
#include "../modules/GpioManager.h"
#include "../modules/PeripheralConfig.h"
#include "../modules/PeripheralManager.h"
#include "JsonHelpers.h"

class ControllerPeripheralApi {
public:
    void begin(
        WebServer& webServer,
        ControllerPeripheralManager& manager,
        ControllerGpioManager& gpio
    ) {
        server = &webServer;
        peripheralManager = &manager;
        gpioManager = &gpio;

        server->on("/api/peripherals", HTTP_GET, [this]() {
            sendPeripheralList();
        });
    }

    bool handleNotFound(WebServer& webServer) {
        if (!server || !peripheralManager || !gpioManager) return false;

        const String uri = webServer.uri();
        const String gpioPrefix = "/api/gpio/";

        if (uri.startsWith(gpioPrefix)) {
            const String resource = uri.substring(gpioPrefix.length());
            const int slash = resource.indexOf('/');
            if (slash < 0) return false;

            const String pinText = resource.substring(0, slash);
            const String action = resource.substring(slash + 1);
            if (action != "assignment") return false;

            uint8_t gpio = 0;
            if (!parseNumber(pinText, gpio)) {
                sendError(400, "INVALID_GPIO", "GPIO must be a valid number.");
                return true;
            }

            if (webServer.method() == HTTP_PUT) {
                putAssignment(gpio);
                return true;
            }
            if (webServer.method() == HTTP_DELETE) {
                deleteAssignment(gpio);
                return true;
            }

            sendError(405, "METHOD_NOT_ALLOWED",
                      "Use PUT or DELETE for GPIO assignment.");
            return true;
        }

        const String peripheralPrefix = "/api/peripherals/";
        if (uri.startsWith(peripheralPrefix)) {
            const String resource = uri.substring(peripheralPrefix.length());
            const int slash = resource.indexOf('/');
            const String id = slash >= 0 ? resource.substring(0, slash) : resource;
            const String action = slash >= 0 ? resource.substring(slash + 1) : "";

            uint8_t gpio = 0;
            if (!parsePeripheralId(id, gpio)) {
                sendError(400, "INVALID_PERIPHERAL_ID",
                          "Peripheral ID must use the gpio-N format.");
                return true;
            }

            if (action.length() == 0 && webServer.method() == HTTP_GET) {
                sendPeripheral(gpio);
                return true;
            }
            if (action == "enabled" && webServer.method() == HTTP_PUT) {
                updateEnabled(gpio);
                return true;
            }
            if (action == "value" && webServer.method() == HTTP_PUT) {
                updatePeripheralValue(gpio);
                return true;
            }

            if (action.length() == 0 || action == "enabled" || action == "value") {
                sendError(405, "METHOD_NOT_ALLOWED",
                          "Method not allowed for this peripheral endpoint.");
            } else {
                sendError(404, "NOT_FOUND", "Peripheral endpoint not found.");
            }
            return true;
        }
        return false;
    }

    void appendGpioDetails(
        JsonObject target,
        const PinInfo& pin,
        const GpioPinState& state
    ) const {
        if (!peripheralManager || !gpioManager) return;

        const PeripheralConfig& config = peripheralManager->getDesiredConfig();
        const int assignmentIndex = config.findByGpio(pin.gpio);
        const bool hasAssignment = assignmentIndex >= 0;

        if (hasAssignment) {
            appendAssignment(target["assignment"].to<JsonObject>(),
                             config.assignments[assignmentIndex]);
        } else {
            target["assignment"] = nullptr;
        }

        const GpioOwner owner = gpioManager->getPinOwner(pin.gpio);
        target["owner"] = gpioOwnerToString(owner);
        if (owner == GpioOwner::NONE) target["owner_id"] = nullptr;
        else target["owner_id"] = gpioManager->getPinOwnerId(pin.gpio);

        const bool hardwareReserved =
            pin.reserved || ((pin.flags & PIN_FLAG_BOOT_BUTTON) != 0);
        target["available"] =
            !hardwareReserved && !hasAssignment &&
            owner == GpioOwner::NONE && !state.configured;
    }

private:
    WebServer* server = nullptr;
    ControllerPeripheralManager* peripheralManager = nullptr;
    ControllerGpioManager* gpioManager = nullptr;

    static bool parseNumber(const String& text, uint8_t& value) {
        if (text.length() == 0) return false;
        unsigned int parsed = 0;
        for (size_t i = 0; i < text.length(); ++i) {
            const char c = text.charAt(i);
            if (c < '0' || c > '9') return false;
            parsed = parsed * 10U + static_cast<unsigned int>(c - '0');
            if (parsed > 255U) return false;
        }
        value = static_cast<uint8_t>(parsed);
        return true;
    }

    static bool parsePeripheralId(const String& id, uint8_t& gpio) {
        if (!id.startsWith("gpio-")) return false;
        return parseNumber(id.substring(5), gpio);
    }

    void sendError(int status, const char* code, const char* message) {
        ControllerJson::sendError(*server, status, code, message);
    }

    int findAssignment(uint8_t gpio) const {
        return peripheralManager->getDesiredConfig().findByGpio(gpio);
    }

    void appendAssignment(JsonObject target,
                          const PeripheralAssignment& assignment) const {
        target["gpio"] = assignment.gpio;
        target["type"] = peripheralTypeToString(assignment.type);
        target["name"] = assignment.name;
        target["enabled"] = assignment.enabled;

        JsonDocument settings;
        const DeserializationError error =
            deserializeJson(settings, assignment.settingsJson);
        if (!error && settings.is<JsonObject>()) {
            target["settings"].set(settings.as<JsonObjectConst>());
        } else {
            target["settings"].to<JsonObject>();
        }
    }

    void appendRuntime(JsonObject runtime, uint8_t gpio) const {
        PeripheralRuntimeState state;
        if (!peripheralManager->getDeviceState(gpio, state)) {
            return;
        }

        runtime["id"] = state.id;
        runtime["gpio"] = state.gpio;
        runtime["type"] = peripheralTypeToString(state.type);
        runtime["name"] = state.name;
        runtime["status"] = peripheralLifecycleToString(state.status);
        if (state.errorCode[0]) runtime["error_code"] = state.errorCode;
        else runtime["error_code"] = nullptr;
        if (state.errorMessage[0]) runtime["error_message"] = state.errorMessage;
        else runtime["error_message"] = nullptr;

        runtime["value_valid"] = state.valueValid;
        if (state.valueValid) runtime["value"] = state.value;
        else runtime["value"] = nullptr;

        runtime["adc_valid"] = state.adcDataValid;
        if (state.adcDataValid) {
            runtime["adc_raw"] = state.adcRaw;
            runtime["adc_voltage_mv"] = state.adcVoltageMv;
        } else {
            runtime["adc_raw"] = nullptr;
            runtime["adc_voltage_mv"] = nullptr;
        }
        runtime["pwm_valid"] = state.pwmDataValid;
        if (state.pwmDataValid) {
            runtime["pwm_duty"] = state.pwmDuty;
            runtime["pwm_max_duty"] = state.pwmMaxDuty;
            runtime["pwm_frequency"] = state.pwmFrequency;
            runtime["pwm_resolution"] = state.pwmResolution;
        } else {
            runtime["pwm_duty"] = nullptr;
            runtime["pwm_max_duty"] = nullptr;
            runtime["pwm_frequency"] = nullptr;
            runtime["pwm_resolution"] = nullptr;
        }
    }

    void appendPeripheral(JsonObject target,
                          const PeripheralAssignment& assignment) const {
        char id[16] = {};
        snprintf(id, sizeof(id), "gpio-%u",
                 static_cast<unsigned int>(assignment.gpio));
        target["id"] = id;
        target["gpio"] = assignment.gpio;
        appendAssignment(target["assignment"].to<JsonObject>(), assignment);
        appendRuntime(target["runtime"].to<JsonObject>(), assignment.gpio);
    }

    void sendPeripheralList() {
        JsonDocument response;
        response["success"] = true;
        const PeripheralConfig& config = peripheralManager->getDesiredConfig();
        response["count"] = config.count;
        JsonArray devices = response["devices"].to<JsonArray>();
        for (size_t i = 0; i < config.count; ++i) {
            JsonObject device = devices.add<JsonObject>();
            appendPeripheral(device, config.assignments[i]);
        }
        ControllerJson::sendDocument(*server, 200, response);
    }

    void sendPeripheral(uint8_t gpio) {
        const PeripheralConfig& config = peripheralManager->getDesiredConfig();
        const int index = config.findByGpio(gpio);
        if (index < 0) {
            sendError(404, "PERIPHERAL_NOT_FOUND",
                      "No peripheral assignment exists for this ID.");
            return;
        }
        JsonDocument response;
        response["success"] = true;
        appendPeripheral(response["device"].to<JsonObject>(),
                         config.assignments[index]);
        ControllerJson::sendDocument(*server, 200, response);
    }

    void putAssignment(uint8_t gpio) {
        if (!isBoardPinExposed(gpio)) {
            sendError(404, "GPIO_NOT_FOUND", "GPIO is not exposed on this board.");
            return;
        }

        const PinInfo* pin = findBoardPin(gpio);
        if (!pin) {
            sendError(404, "GPIO_NOT_FOUND", "GPIO not found.");
            return;
        }
        const bool hardwareReserved =
            pin->reserved || ((pin->flags & PIN_FLAG_BOOT_BUTTON) != 0);
        if (hardwareReserved) {
            sendError(409, "GPIO_RESERVED",
                      "GPIO is reserved for a hardware function.");
            return;
        }

        JsonDocument request;
        const DeserializationError parseError =
            deserializeJson(request, server->arg("plain"));
        if (parseError || !request.is<JsonObject>() ||
            !request["type"].is<const char*>() ||
            !request["name"].is<const char*>()) {
            sendError(400, "INVALID_JSON",
                      "Expected JSON object with string type and name.");
            return;
        }

        PeripheralAssignment assignment;
        assignment.gpio = gpio;
        if (!peripheralTypeFromString(request["type"].as<const char*>(),
                                      assignment.type)) {
            sendError(400, "UNSUPPORTED_PERIPHERAL_TYPE",
                      "Unsupported peripheral type.");
            return;
        }

        const char* name = request["name"].as<const char*>();
        const size_t nameLength = strlen(name);
        if (nameLength == 0 || nameLength > PERIPHERAL_NAME_MAX_LENGTH) {
            sendError(400, "INVALID_NAME",
                      "Name must contain 1 to 32 characters.");
            return;
        }
        memcpy(assignment.name, name, nameLength + 1);

        if (request.containsKey("enabled")) {
            if (!request["enabled"].is<bool>()) {
                sendError(400, "INVALID_ENABLED", "enabled must be a boolean.");
                return;
            }
            assignment.enabled = request["enabled"].as<bool>();
        } else {
            assignment.enabled = true;
        }

        if (request.containsKey("settings")) {
            if (!request["settings"].is<JsonObject>()) {
                sendError(400, "INVALID_SETTINGS",
                          "settings must be a JSON object.");
                return;
            }
            const size_t settingsLength = serializeJson(
                request["settings"], assignment.settingsJson,
                sizeof(assignment.settingsJson));
            if (settingsLength == 0 ||
                settingsLength >= sizeof(assignment.settingsJson)) {
                sendError(400, "SETTINGS_TOO_LARGE",
                          "settings must fit within 127 serialized bytes.");
                return;
            }
        } else {
            strcpy(assignment.settingsJson, "{}");
        }

        const int existingIndex = findAssignment(gpio);
        const GpioOwner owner = gpioManager->getPinOwner(gpio);
        const uint16_t ownerId = gpioManager->getPinOwnerId(gpio);

        if (owner != GpioOwner::NONE) {
            const uint16_t expectedOwnerId = static_cast<uint16_t>(gpio) + 1;
            const bool currentAssignmentOwnsPin =
                existingIndex >= 0 && ownerId == expectedOwnerId &&
                (owner == GpioOwner::ADC || owner == GpioOwner::PERIPHERAL);
            if (!currentAssignmentOwnsPin) {
                sendError(409, "GPIO_OWNED",
                          "GPIO is owned by another runtime component.");
                return;
            }
        } else if (existingIndex < 0) {
            GpioPinState pinState;
            if (gpioManager->getPinState(gpio, pinState) && pinState.configured) {
                sendError(409, "GPIO_ALREADY_CONFIGURED",
                          "GPIO must be unconfigured before assignment.");
                return;
            }
        }

        if (assignment.type == PeripheralType::ADC &&
            (pin->adcUnit == ADC_UNIT_NONE || pin->adcChannel < 0)) {
            sendError(409, "ADC_NOT_CAPABLE",
                      "This GPIO does not support ADC input.");
            return;
        }

        if (!peripheralManager->applyAssignment(assignment)) {
            PeripheralRuntimeState runtime;
            if (peripheralManager->getDeviceState(gpio, runtime) &&
                runtime.status == PeripheralLifecycle::ERROR &&
                runtime.errorCode[0]) {
                sendError(409, runtime.errorCode, runtime.errorMessage);
            } else {
                sendError(500, "ASSIGNMENT_FAILED",
                          "Peripheral assignment could not be applied or saved.");
            }
            return;
        }
        sendAssignmentResult(gpio, 200);
    }

    void deleteAssignment(uint8_t gpio) {
        if (!isBoardPinExposed(gpio)) {
            sendError(404, "GPIO_NOT_FOUND", "GPIO is not exposed on this board.");
            return;
        }
        if (!peripheralManager->removeAssignment(gpio)) {
            sendError(500, "ASSIGNMENT_REMOVE_FAILED",
                      "Peripheral assignment could not be removed or saved.");
            return;
        }
        JsonDocument response;
        response["success"] = true;
        response["gpio"] = gpio;
        response["assignment"] = nullptr;
        response["runtime"] = nullptr;
        ControllerJson::sendDocument(*server, 200, response);
    }

    void updateEnabled(uint8_t gpio) {
        if (findAssignment(gpio) < 0) {
            sendError(404, "PERIPHERAL_NOT_FOUND",
                      "No peripheral assignment exists for this ID.");
            return;
        }

        JsonDocument request;
        const DeserializationError parseError =
            deserializeJson(request, server->arg("plain"));
        if (parseError || !request.is<JsonObject>() ||
            !request["enabled"].is<bool>()) {
            sendError(400, "INVALID_JSON",
                      "Expected JSON object with boolean enabled.");
            return;
        }

        if (!peripheralManager->setEnabled(
                gpio, request["enabled"].as<bool>())) {
            PeripheralRuntimeState runtime;
            if (peripheralManager->getDeviceState(gpio, runtime) &&
                runtime.status == PeripheralLifecycle::ERROR &&
                runtime.errorCode[0]) {
                sendError(409, runtime.errorCode, runtime.errorMessage);
            } else {
                sendError(500, "PERIPHERAL_UPDATE_FAILED",
                          "Peripheral enabled state could not be updated or saved.");
            }
            return;
        }
        sendAssignmentResult(gpio, 200);
    }


    void updatePeripheralValue(uint8_t gpio) {
        const int index = findAssignment(gpio);
        if (index < 0) {
            sendError(404, "PERIPHERAL_NOT_FOUND",
                      "No peripheral assignment exists for this ID.");
            return;
        }
        const PeripheralAssignment& assignment =
            peripheralManager->getDesiredConfig().assignments[index];
        JsonDocument request;
        const DeserializationError parseError =
            deserializeJson(request, server->arg("plain"));
        if (parseError || !request.is<JsonObject>() || !request.containsKey("value")) {
            sendError(400, "INVALID_JSON", "Expected JSON object with value.");
            return;
        }

        if (assignment.type == PeripheralType::PWM) {
            if (!request["value"].is<uint32_t>()) {
                sendError(400, "INVALID_PWM_DUTY", "PWM value must be an unsigned integer duty count.");
                return;
            }
            if (!peripheralManager->setPwmDuty(gpio, request["value"].as<uint32_t>())) {
                sendError(409, "PWM_WRITE_FAILED",
                          "PWM is disabled, not running, or duty is outside the configured range.");
                return;
            }
        } else {
            if (assignment.type != PeripheralType::DIGITAL_OUTPUT &&
                assignment.type != PeripheralType::DIGITAL_OUTPUT_OPEN_DRAIN) {
                sendError(409, "PERIPHERAL_NOT_OUTPUT",
                          "Runtime value can only be changed for OUTPUT, OUTPUT_OPEN_DRAIN or PWM peripherals.");
                return;
            }
            if (!request["value"].is<bool>()) {
                sendError(400, "INVALID_JSON", "Digital output value must be a boolean.");
                return;
            }
            if (!peripheralManager->setDigitalOutput(gpio, request["value"].as<bool>())) {
                sendError(409, "GPIO_WRITE_FAILED",
                          "Output is disabled, not running, or no longer owned by this peripheral.");
                return;
            }
        }
        sendAssignmentResult(gpio, 200);
    }

    void sendAssignmentResult(uint8_t gpio, int status) {
        const PeripheralConfig& config = peripheralManager->getDesiredConfig();
        const int index = config.findByGpio(gpio);
        JsonDocument response;
        response["success"] = true;
        response["gpio"] = gpio;
        if (index >= 0) {
            appendAssignment(response["assignment"].to<JsonObject>(),
                             config.assignments[index]);
        } else {
            response["assignment"] = nullptr;
        }
        appendRuntime(response["runtime"].to<JsonObject>(), gpio);
        ControllerJson::sendDocument(*server, status, response);
    }
};

#endif // ESP32_C3_CONTROLLER_PERIPHERAL_API_H
