#ifndef ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H
#define ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H

#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>

#include "../config/Config.h"
#include "../config/Pins.h"

#include "WebSettingsManager.h"
#include "WiFiManager.h"
#include "JsonHelpers.h"
#include "PeripheralApi.h"

#include "../modules/GpioManager.h"
#include "../modules/AdcManager.h"
#include "../modules/OnboardLedManager.h"
#include "../modules/ExternalResetManager.h"
#include "../modules/DeepSleepManager.h"
#include "../modules/PeripheralManager.h"
#include "../modules/InterfaceConfig.h"
#include "../modules/InterfaceConfigStore.h"
#include "../modules/InterfaceResourceManager.h"
#include "InterfaceApi.h"

class ControllerWebServer {
public:
    void begin(
        ControllerWiFiManager& wifi,
        ControllerGpioManager& gpio,
        ControllerAdcManager& adc,
        ControllerWebSettings& settings,
        ControllerExternalReset& reset,
        ControllerOnboardLed& led,
        ControllerDeepSleep& sleep,
        ControllerPeripheralManager& peripherals,
        ControllerInterfaceResourceManager& interfaceResources,
        InterfaceConfig& interfaces,
        ControllerInterfaceConfigStore& interfaceStore
    ) {
        if (started) return;

        wifiManager = &wifi;
        webSettings = &settings;
        gpioManager = &gpio;
        adcManager = &adc;
        onboardLed = &led;
        externalReset = &reset;
        deepSleep = &sleep;
        peripheralManager = &peripherals;
        peripheralApi.begin(server, peripherals, gpio);
        interfaceApi.begin(server, interfaces, interfaceStore, interfaceResources);

        server.on("/", HTTP_GET, [this]() { sendSettingsPage(); });
        server.on("/api/web-settings", HTTP_POST, [this]() { saveWebSettings(); });
        server.on("/dashboard", HTTP_GET, [this]() { sendDashboard(); });

        server.on("/api/health", HTTP_GET, [this]() {
            JsonDocument doc;
            doc["status"] = "ok";
            doc["device"] = "ESP32-C3 Controller";
            ControllerJson::sendDocument(server, 200, doc);
        });

        server.on("/api/system", HTTP_GET, [this]() { sendSystemInfo(); });
        server.on("/api/system/reset", HTTP_GET, [this]() { sendResetSettings(); });
        server.on("/api/system/reset", HTTP_PUT, [this]() { updateResetSettings(); });
        server.on("/api/system/wifi-sleep", HTTP_GET, [this]() { sendWifiSleepSettings(); });
        server.on("/api/system/wifi-sleep", HTTP_PUT, [this]() { updateWifiSleepSettings(); });
        server.on("/api/system/led-test", HTTP_POST, [this]() { startLedTest(); });
        server.on("/api/system/restart", HTTP_POST, [this]() { restartDevice(); });
        server.on("/api/system/deep-sleep", HTTP_POST, [this]() { scheduleDeepSleep(); });
        server.on("/api/gpio", HTTP_GET, [this]() { sendGpioList(); });
        server.on("/api/adc", HTTP_GET, [this]() { sendAdcReadings(); });

        server.onNotFound([this]() { handleNotFound(); });
        server.begin();
        started = true;

        Serial.printf("[HTTP] Server started on port %u\n", WEB_SERVER_PORT);
    }

    void loop() {
        if (!started) return;
        server.handleClient();

        if (deepSleepPending &&
            millis() - deepSleepRequestedAt >= DEEP_SLEEP_DELAY_MS) {
            deepSleepPending = false;
            Serial.println("[DeepSleep] Preparing system...");
            server.stop();
            wifiManager->shutdownForDeepSleep();
            delay(100);
            deepSleep->enter(deepSleepDurationSeconds, externalReset->getGpio());
        }

        if (restartPending &&
            millis() - restartRequestedAt >= RESTART_DELAY_MS) {
            Serial.println("[SYSTEM] Restarting device...");
            ESP.restart();
        }
    }

private:
    WebServer server{WEB_SERVER_PORT};

    ControllerWiFiManager* wifiManager = nullptr;
    ControllerWebSettings* webSettings = nullptr;
    ControllerGpioManager* gpioManager = nullptr;
    ControllerAdcManager* adcManager = nullptr;
    ControllerOnboardLed* onboardLed = nullptr;
    ControllerExternalReset* externalReset = nullptr;
    ControllerPeripheralManager* peripheralManager = nullptr;
    ControllerDeepSleep* deepSleep = nullptr;
    ControllerPeripheralApi peripheralApi;
    ControllerInterfaceApi interfaceApi;

    bool started = false;
    bool restartPending = false;
    unsigned long restartRequestedAt = 0;
    static constexpr unsigned long RESTART_DELAY_MS = 300;

    bool deepSleepPending = false;
    unsigned long deepSleepRequestedAt = 0;
    uint64_t deepSleepDurationSeconds = 0;
    static constexpr unsigned long DEEP_SLEEP_DELAY_MS = 700;

    String escapeHtml(const String& value) {
        String result;
        result.reserve(value.length() + 16);
        for (size_t i = 0; i < value.length(); i++) {
            switch (value.charAt(i)) {
                case '&': result += F("&amp;"); break;
                case '"': result += F("&quot;"); break;
                case '\'': result += F("&#39;"); break;
                case '<': result += F("&lt;"); break;
                case '>': result += F("&gt;"); break;
                default: result += value.charAt(i); break;
            }
        }
        return result;
    }

    void sendSettingsPage() {
        if (webSettings == nullptr || !webSettings->isReady()) {
            server.send(503, "text/plain; charset=utf-8", "Web settings unavailable.");
            return;
        }

        String html;
        html.reserve(3000);
        html += F(R"HTML(
<!DOCTYPE html>
<html lang="en">
<head>
    <meta charset="UTF-8">
    <meta name="viewport" content="width=device-width, initial-scale=1">
    <title>ESP32 Controller Settings</title>
</head>
<body>
    <h2>ESP32-C3 Controller</h2>
    <form id="settings-form">
        <p>
            <label for="css-url">External CSS URL:</label><br>
            <input type="url" id="css-url" required maxlength="255"
                style="width:100%;" value="
)HTML");
        html += escapeHtml(webSettings->getCssUrl());
        html += F(R"HTML(
">
        </p>
        <p>
            <label for="js-url">External JS URL:</label><br>
            <input type="url" id="js-url" required maxlength="255"
                style="width:100%;" value="
)HTML");
        html += escapeHtml(webSettings->getJsUrl());
        html += F(R"HTML(
">
        </p>
        <button type="submit">SAVE SETTINGS</button>
        <p id="status" role="status"></p>
    </form>
    <p>Settings are stored on device... <a href="/dashboard">DASHBOARD →</a></p>
    <script>
    document.getElementById('settings-form')
        .addEventListener('submit', async function(event) {
            event.preventDefault();
            const status = document.getElementById('status');
            status.textContent = 'Saving...';
            try {
                const response = await fetch('/api/web-settings', {
                    method: 'POST',
                    headers: {'Content-Type': 'application/json'},
                    body: JSON.stringify({
                        css_url: document.getElementById('css-url').value.trim(),
                        js_url: document.getElementById('js-url').value.trim()
                    })
                });
                const result = await response.json();
                if (!response.ok) throw new Error(result.message || 'Save failed');
                status.textContent = 'Settings saved successfully.';
            } catch (error) {
                status.textContent = error.message;
            }
        });
    </script>
</body>
</html>
)HTML");
        server.send(200, "text/html; charset=utf-8", html);
    }

    void saveWebSettings() {
        if (webSettings == nullptr || !webSettings->isReady()) {
            ControllerJson::sendLegacyResult(server, 503, false, "Settings unavailable");
            return;
        }
        JsonDocument doc;
        const DeserializationError error = deserializeJson(doc, server.arg("plain"));
        if (error || !doc["css_url"].is<const char*>() ||
            !doc["js_url"].is<const char*>()) {
            ControllerJson::sendLegacyResult(server, 400, false, "Invalid JSON or missing URL");
            return;
        }
        const String cssUrl = doc["css_url"].as<String>();
        const String jsUrl = doc["js_url"].as<String>();
        if (!webSettings->isValidConfiguration(cssUrl, jsUrl)) {
            ControllerJson::sendLegacyResult(server, 400, false, "Invalid URL");
            return;
        }
        if (!webSettings->save(cssUrl, jsUrl)) {
            ControllerJson::sendLegacyResult(server, 500, false, "Failed to save settings");
            return;
        }
        ControllerJson::sendLegacyResult(server, 200, true, "Settings saved");
    }

    void sendDashboard() {
        if (webSettings == nullptr || !webSettings->isReady()) {
            server.send(503, "text/plain; charset=utf-8", "Dashboard settings unavailable.");
            return;
        }
        String html;
        html.reserve(700);
        html += F(
            "<!DOCTYPE html><html lang=\"en\"><head>"
            "<meta charset=\"UTF-8\">"
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
            "<title>ESP32 Dashboard</title><link rel=\"stylesheet\" href=\""
        );
        html += escapeHtml(webSettings->getCssUrl());
        html += F("\"><script type=\"module\" src=\"");
        html += escapeHtml(webSettings->getJsUrl());
        html += F("\" defer></script></head><body><div id=\"app\"></div></body></html>");
        server.sendHeader("Cache-Control", "no-store, no-cache, must-revalidate");
        server.send(200, "text/html; charset=utf-8", html);
    }

    void sendSystemInfo() {
        if (wifiManager == nullptr || externalReset == nullptr) {
            ControllerJson::sendRootError(server, 500, "System information unavailable");
            return;
        }
        const bool wifiConnected = wifiManager->isConnected();
        JsonDocument doc;
        doc["device"] = DEVICE_NAME;
        doc["firmware_version"] = FIRMWARE_VERSION;
        doc["uptime_seconds"] = millis() / 1000;
        JsonObject wifi = doc["wifi"].to<JsonObject>();
        wifi["sleep_enabled"] = wifiManager->isSleepEnabled();
        wifi["enabled"] = wifiManager->isEnabled();
        wifi["connected"] = wifiConnected;
        if (wifiConnected) {
            wifi["ip"] = wifiManager->localIP().toString();
            wifi["rssi_dbm"] = wifiManager->rssi();
        } else {
            wifi["ip"] = nullptr;
            wifi["rssi_dbm"] = nullptr;
        }
        JsonObject gpio = doc["gpio"].to<JsonObject>();
        gpio["available_count"] = BOARD_PIN_COUNT;
        JsonObject reset = doc["reset"].to<JsonObject>();
        reset["enabled"] = externalReset->isEnabled();
        reset["gpio"] = externalReset->getGpio();
        ControllerJson::sendDocument(server, 200, doc);
    }

    void sendResetSettings() {
        if (externalReset == nullptr) {
            ControllerJson::sendError(server, 503, "RESET_UNAVAILABLE", "External Reset unavailable");
            return;
        }
        JsonDocument doc;
        doc["success"] = true;
        doc["enabled"] = externalReset->isEnabled();
        doc["gpio"] = externalReset->getGpio();
        ControllerJson::sendDocument(server, 200, doc);
    }

    void sendWifiSleepSettings() {
        if (wifiManager == nullptr) {
            ControllerJson::sendError(server, 503, "WIFI_UNAVAILABLE", "Wi-Fi manager unavailable");
            return;
        }
        JsonDocument doc;
        doc["success"] = true;
        doc["enabled"] = wifiManager->isSleepEnabled();
        doc["mode"] = wifiManager->isSleepEnabled() ? "MIN_MODEM" : "NONE";
        ControllerJson::sendDocument(server, 200, doc);
    }

    void updateWifiSleepSettings() {
        if (wifiManager == nullptr) {
            ControllerJson::sendError(server, 503, "WIFI_UNAVAILABLE", "Wi-Fi manager unavailable");
            return;
        }
        JsonDocument request;
        const DeserializationError error = deserializeJson(request, server.arg("plain"));
        if (error || !request["enabled"].is<bool>()) {
            ControllerJson::sendError(server, 400, "INVALID_JSON", "Expected boolean enabled");
            return;
        }
        const bool enabled = request["enabled"].as<bool>();
        if (!wifiManager->setSleepEnabled(enabled)) {
            ControllerJson::sendError(server, 500, "WIFI_SLEEP_UPDATE_FAILED",
                                       "Failed to update Wi-Fi power settings");
            return;
        }
        JsonDocument response;
        response["success"] = true;
        response["enabled"] = wifiManager->isSleepEnabled();
        response["mode"] = enabled ? "MIN_MODEM" : "NONE";
        ControllerJson::sendDocument(server, 200, response);
    }

    void startLedTest() {
        if (onboardLed == nullptr) {
            ControllerJson::sendError(server, 503, "LED_UNAVAILABLE",
                                      "Onboard LED manager unavailable");
            return;
        }
        if (onboardLed->isTesting()) {
            ControllerJson::sendError(server, 409, "LED_TEST_RUNNING",
                                      "LED test is already running");
            return;
        }
        if (!onboardLed->startTest()) {
            ControllerJson::sendError(server, 409, "LED_GPIO_BUSY",
                                      "GPIO8 is reserved or currently configured");
            return;
        }
        JsonDocument response;
        response["success"] = true;
        response["gpio"] = 8;
        response["message"] = "LED test started";
        ControllerJson::sendDocument(server, 202, response);
    }

    void scheduleDeepSleep() {
        if (!deepSleep || !wifiManager || !gpioManager) {
            ControllerJson::sendError(server, 503, "DEEP_SLEEP_UNAVAILABLE",
                                      "Deep Sleep manager unavailable");
            return;
        }
        if (deepSleepPending || restartPending) {
            ControllerJson::sendError(server, 409, "SYSTEM_TRANSITION_PENDING",
                                      "Another system transition is already scheduled");
            return;
        }
        JsonDocument request;
        const DeserializationError error = deserializeJson(request, server.arg("plain"));
        if (error || !request["duration_seconds"].is<uint64_t>()) {
            ControllerJson::sendError(server, 400, "INVALID_JSON",
                                      "Expected positive integer duration_seconds");
            return;
        }
        const uint64_t duration = request["duration_seconds"].as<uint64_t>();
        if (duration == 0 || duration > 86400) {
            ControllerJson::sendError(server, 400, "INVALID_DURATION",
                                      "Invalid Deep Sleep duration");
            return;
        }
        const uint8_t wakeGpio = externalReset ? externalReset->getGpio() : DEEP_SLEEP_GPIO;
        if (!deepSleep->canEnter(wakeGpio)) {
            ControllerJson::sendError(server, 409, "DEEP_SLEEP_GPIO_UNAVAILABLE",
                                      "Configured wake GPIO is invalid or owned by another runtime component");
            return;
        }
        deepSleepDurationSeconds = duration;
        deepSleepRequestedAt = millis();
        deepSleepPending = true;
        JsonDocument response;
        response["success"] = true;
        response["scheduled"] = true;
        response["duration_seconds"] = duration;
        response["wake_gpio"] = externalReset ? externalReset->getGpio() : DEEP_SLEEP_GPIO;
        response["message"] = "Deep Sleep scheduled";
        ControllerJson::sendDocument(server, 202, response);
        Serial.printf("[DeepSleep] Scheduled for %llu seconds.\n",
                      static_cast<unsigned long long>(duration));
    }

    void restartDevice() {
        if (restartPending) {
            ControllerJson::sendError(server, 409, "RESTART_PENDING",
                                      "Device restart is already scheduled");
            return;
        }
        restartPending = true;
        restartRequestedAt = millis();
        JsonDocument doc;
        doc["success"] = true;
        doc["message"] = "Device restart scheduled";
        ControllerJson::sendDocument(server, 202, doc);
        Serial.println("[SYSTEM] Software restart scheduled.");
    }

    void updateResetSettings() {
        if (externalReset == nullptr) {
            ControllerJson::sendError(server, 503, "RESET_UNAVAILABLE",
                                      "External Reset unavailable");
            return;
        }
        JsonDocument request;
        const DeserializationError error = deserializeJson(request, server.arg("plain"));
        if (error || !request["enabled"].is<bool>() ||
            (request.containsKey("gpio") && !request["gpio"].is<unsigned int>())) {
            ControllerJson::sendError(server, 400, "INVALID_JSON",
                                      "Expected boolean enabled and optional integer gpio");
            return;
        }
        const bool enabled = request["enabled"].as<bool>();
        const uint8_t gpio = request.containsKey("gpio")
            ? static_cast<uint8_t>(request["gpio"].as<unsigned int>())
            : externalReset->getGpio();
        if (request.containsKey("gpio") && request["gpio"].as<unsigned int>() > 255U) {
            ControllerJson::sendError(server, 400, "INVALID_GPIO", "GPIO is out of range");
            return;
        }
        if (!peripheralManager ||
            !peripheralManager->setExternalResetConfiguration(enabled, gpio)) {
            ControllerJson::sendError(server, 409, "RESET_UPDATE_FAILED",
                                      "GPIO is invalid, reserved, owned, or NVS persistence failed");
            return;
        }
        JsonDocument response;
        response["success"] = true;
        response["enabled"] = externalReset->isEnabled();
        response["gpio"] = externalReset->getGpio();
        ControllerJson::sendDocument(server, 200, response);
    }

    void sendGpioList() {
        if (gpioManager == nullptr) {
            ControllerJson::sendError(server, 500, "GPIO_MANAGER_UNAVAILABLE",
                                      "GPIO manager unavailable");
            return;
        }
        JsonDocument doc;
        doc["success"] = true;
        doc["count"] = BOARD_PIN_COUNT;
        JsonArray pins = doc["pins"].to<JsonArray>();
        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            const PinInfo& info = BOARD_PINS[i];
            GpioPinState state;
            if (!gpioManager->getPinState(info.gpio, state)) continue;
            JsonObject pin = pins.add<JsonObject>();
            pin["gpio"] = state.gpio;
            pin["mode"] = ControllerGpioManager::modeToString(state.mode);
            pin["configured"] = state.configured;
            uint8_t value = 0;
            if (!info.reserved && state.configured &&
                gpioManager->readPin(state.gpio, value)) {
                pin["value"] = value;
            } else {
                pin["value"] = nullptr;
            }
            ControllerJson::appendPinMetadata(
                pin, info, gpioManager->isRuntimeReserved(info.gpio)
            );
            peripheralApi.appendGpioDetails(pin, info, state);
        }
        ControllerJson::sendDocument(server, 200, doc);
    }

    void sendAdcReadings() {
        if (adcManager == nullptr || !adcManager->isInitialized()) {
            ControllerJson::sendError(server, 503, "ADC_UNAVAILABLE", "ADC Manager unavailable");
            return;
        }
        JsonDocument doc;
        doc["success"] = true;
        doc["count"] = adcManager->getChannelCount();
        JsonArray channels = doc["channels"].to<JsonArray>();
        for (size_t i = 0; i < adcManager->getChannelCount(); i++) {
            AdcChannelState state;
            if (!adcManager->getChannelState(i, state)) continue;
            JsonObject channel = channels.add<JsonObject>();
            ControllerJson::appendAdcChannel(channel, state);
        }
        ControllerJson::sendDocument(server, 200, doc);
    }

    void handleNotFound() {
        if (peripheralApi.handleNotFound(server)) return;
        if (interfaceApi.handleNotFound(server)) return;

        const String uri = server.uri();
        const String prefix = "/api/gpio/";
        if (!uri.startsWith(prefix)) {
            ControllerJson::sendError(server, 404, "NOT_FOUND", "Endpoint not found");
            return;
        }
        const String resource = uri.substring(prefix.length());
        const int slashIndex = resource.indexOf('/');
        const String pinText = slashIndex >= 0
            ? resource.substring(0, slashIndex) : resource;
        const String action = slashIndex >= 0
            ? resource.substring(slashIndex + 1) : "";
        if (pinText.length() == 0) {
            ControllerJson::sendError(server, 400, "INVALID_GPIO", "Invalid GPIO number");
            return;
        }
        unsigned int gpio = 0;
        for (size_t i = 0; i < pinText.length(); i++) {
            const char c = pinText.charAt(i);
            if (c < '0' || c > '9') {
                ControllerJson::sendError(server, 400, "INVALID_GPIO", "GPIO must be a number");
                return;
            }
            gpio = gpio * 10 + (c - '0');
            if (gpio > 255) {
                ControllerJson::sendError(server, 400, "INVALID_GPIO", "GPIO number out of range");
                return;
            }
        }
        if (slashIndex < 0 && server.method() == HTTP_GET) {
            sendGpioPin(static_cast<uint8_t>(gpio));
            return;
        }
        if (action == "mode" && server.method() == HTTP_PUT) {
            setGpioMode(static_cast<uint8_t>(gpio));
            return;
        }
        if (action == "value" && server.method() == HTTP_PUT) {
            setGpioValue(static_cast<uint8_t>(gpio));
            return;
        }
        if (action == "mode" || action == "value" || slashIndex < 0) {
            ControllerJson::sendError(server, 405, "METHOD_NOT_ALLOWED", "Method not allowed");
            return;
        }
        ControllerJson::sendError(server, 404, "NOT_FOUND", "GPIO endpoint not found");
    }

    void sendReservedError(uint8_t gpio) {
        const bool runtimeReserved = gpioManager && gpioManager->isRuntimeReserved(gpio);
        const char* message = runtimeReserved
            ? "GPIO is temporarily reserved by a system function."
            : "Reserved for a hardware function.";
        ControllerJson::sendError(server, 409, "GPIO_RESERVED", message);
    }

    void setGpioMode(uint8_t gpio) {
        if (gpioManager == nullptr) {
            ControllerJson::sendError(server, 500, "GPIO_MANAGER_UNAVAILABLE",
                                      "GPIO manager unavailable");
            return;
        }
        if (!isBoardPinExposed(gpio)) {
            ControllerJson::sendError(server, 404, "GPIO_NOT_FOUND",
                                      "GPIO is not exposed on this board");
            return;
        }
        if (isPinReserved(gpio) || gpioManager->isRuntimeReserved(gpio)) {
            sendReservedError(gpio);
            return;
        }
        JsonDocument request;
        const DeserializationError error = deserializeJson(request, server.arg("plain"));
        if (error || !request["mode"].is<const char*>()) {
            ControllerJson::sendError(server, 400, "INVALID_JSON",
                                      "Expected JSON body with mode");
            return;
        }
        const char* mode = request["mode"];
        GpioMode gpioMode;
        if (strcmp(mode, "INPUT") == 0) gpioMode = GpioMode::MODE_INPUT;
        else if (strcmp(mode, "OUTPUT") == 0) gpioMode = GpioMode::MODE_OUTPUT;
        else if (strcmp(mode, "INPUT_PULLUP") == 0) gpioMode = GpioMode::MODE_INPUT_PULLUP;
        else if (strcmp(mode, "INPUT_PULLDOWN") == 0) gpioMode = GpioMode::MODE_INPUT_PULLDOWN;
        else {
            ControllerJson::sendError(server, 400, "INVALID_MODE", "Unsupported GPIO mode");
            return;
        }
        if (!gpioManager->configurePin(gpio, gpioMode)) {
            ControllerJson::sendError(server, 500, "GPIO_CONFIG_FAILED",
                                      "Failed to configure GPIO");
            return;
        }
        JsonDocument response;
        response["success"] = true;
        response["gpio"] = gpio;
        response["mode"] = ControllerGpioManager::modeToString(gpioMode);
        response["configured"] = true;
        ControllerJson::sendDocument(server, 200, response);
    }

    void setGpioValue(uint8_t gpio) {
        if (gpioManager == nullptr) {
            ControllerJson::sendError(server, 500, "GPIO_MANAGER_UNAVAILABLE",
                                      "GPIO manager unavailable");
            return;
        }
        if (!isBoardPinExposed(gpio)) {
            ControllerJson::sendError(server, 404, "GPIO_NOT_FOUND",
                                      "GPIO is not exposed on this board");
            return;
        }
        if (isPinReserved(gpio) || gpioManager->isRuntimeReserved(gpio)) {
            sendReservedError(gpio);
            return;
        }
        GpioPinState state;
        if (!gpioManager->getPinState(gpio, state)) {
            ControllerJson::sendError(server, 404, "GPIO_NOT_FOUND", "GPIO not found");
            return;
        }
        if (!state.configured) {
            ControllerJson::sendError(server, 409, "GPIO_NOT_CONFIGURED",
                                      "GPIO is not configured");
            return;
        }
        if (state.mode != GpioMode::MODE_OUTPUT) {
            ControllerJson::sendError(server, 409, "GPIO_MODE_CONFLICT",
                                      "GPIO must be configured as OUTPUT");
            return;
        }
        JsonDocument request;
        const DeserializationError error = deserializeJson(request, server.arg("plain"));
        if (error || !request["value"].is<const char*>()) {
            ControllerJson::sendError(server, 400, "INVALID_JSON",
                                      "Expected JSON body with value");
            return;
        }
        const char* requestedValue = request["value"];
        bool value;
        if (strcmp(requestedValue, "HIGH") == 0) value = true;
        else if (strcmp(requestedValue, "LOW") == 0) value = false;
        else {
            ControllerJson::sendError(server, 400, "INVALID_VALUE",
                                      "Value must be HIGH or LOW");
            return;
        }
        if (!gpioManager->writePin(gpio, value)) {
            ControllerJson::sendError(server, 500, "GPIO_WRITE_FAILED",
                                      "Failed to write GPIO");
            return;
        }
        JsonDocument response;
        response["success"] = true;
        response["gpio"] = gpio;
        response["value"] = value ? "HIGH" : "LOW";
        ControllerJson::sendDocument(server, 200, response);
    }

    void sendGpioPin(uint8_t gpio) {
        if (gpioManager == nullptr) {
            ControllerJson::sendError(server, 500, "GPIO_MANAGER_UNAVAILABLE",
                                      "GPIO manager unavailable");
            return;
        }
        if (!isBoardPinExposed(gpio)) {
            ControllerJson::sendError(server, 404, "GPIO_NOT_FOUND",
                                      "GPIO is not exposed on this board");
            return;
        }
        const PinInfo* info = findBoardPin(gpio);
        GpioPinState state;
        if (!gpioManager->getPinState(gpio, state)) {
            ControllerJson::sendError(server, 404, "GPIO_NOT_FOUND", "GPIO not found");
            return;
        }
        uint8_t value = 0;
        const bool valueValid = !info->reserved && state.configured &&
                                gpioManager->readPin(gpio, value);
        JsonDocument response;
        response["success"] = true;
        response["gpio"] = gpio;
        response["mode"] = ControllerGpioManager::modeToString(state.mode);
        response["configured"] = state.configured;
        if (valueValid) response["value"] = value;
        else response["value"] = nullptr;
        ControllerJson::appendPinMetadata(
            response.as<JsonObject>(), *info, gpioManager->isRuntimeReserved(gpio)
        );
        peripheralApi.appendGpioDetails(response.as<JsonObject>(), *info, state);
        ControllerJson::sendDocument(server, 200, response);
    }
};

#endif // ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H
