#ifndef ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H
#define ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H

#include <Arduino.h>
#include <WebServer.h>
#include <ArduinoJson.h>

#include "../config/Config.h"
#include "../config/Pins.h"

#include "WebSettingsManager.h"
#include "WiFiManager.h"

#include "../modules/GpioManager.h"
#include "../modules/ExternalResetManager.h"

class ControllerWebServer {
public:
    void begin(
        const ControllerWiFiManager& wifi,
        ControllerGpioManager& gpio,
        ControllerWebSettings& settings,
        ControllerExternalReset& reset
    ){
        if (started) return;

        wifiManager = &wifi;
        webSettings = &settings;
        gpioManager = &gpio;
        externalReset = &reset;

        server.on("/", HTTP_GET, [this]() {
            sendSettingsPage();
        });

        server.on("/api/web-settings", HTTP_POST, [this]() {
            saveWebSettings();
        });

        server.on("/dashboard", HTTP_GET, [this]() {
            sendDashboard();
        });

        server.on("/api/health", HTTP_GET, [this]() {
            server.send(
                200,
                "application/json",
                "{\"status\":\"ok\",\"device\":\"ESP32-C3 Controller\"}"
            );
        });

        server.on("/api/system", HTTP_GET, [this]() {
            sendSystemInfo();
        });

        server.on("/api/system/reset", HTTP_GET, [this]() {
            sendResetSettings();
        });

        server.on("/api/system/reset", HTTP_PUT, [this]() {
            updateResetSettings();
        });

        server.on("/api/system/restart", HTTP_POST, [this]() {
            restartDevice();
        });

        server.on("/api/gpio", HTTP_GET, [this]() {
            sendGpioList();
        });

        server.onNotFound([this]() {
            handleNotFound();
        });

        server.begin();
        started = true;

        Serial.printf(
            "[HTTP] Server started on port %u\n",
            WEB_SERVER_PORT
        );
    }

    void loop() {
        if (!started) return;

        server.handleClient();

        if (restartPending &&
            millis() - restartRequestedAt >= RESTART_DELAY_MS) {

            Serial.println("[SYSTEM] Restarting device...");

            ESP.restart();
        }
    }

private:
    WebServer server{WEB_SERVER_PORT};

    const ControllerWiFiManager* wifiManager = nullptr;
    ControllerWebSettings* webSettings = nullptr;
    ControllerGpioManager* gpioManager = nullptr;
    ControllerExternalReset* externalReset = nullptr;

    bool started = false;

    bool restartPending = false;
    unsigned long restartRequestedAt = 0;

    static constexpr unsigned long RESTART_DELAY_MS = 300;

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

    // Append hardware metadata shared by REST GPIO responses.
    void appendPinMetadata(String& json, const PinInfo& pin) {
        const bool runtimeReserved =
            gpioManager != nullptr &&
            gpioManager->isRuntimeReserved(pin.gpio);

        json += "\"label\":\"";
        json += pin.label;
        json += "\",";

        json += "\"flags\":";
        json += String(pin.flags);
        json += ",";

        json += "\"recommended\":";
        json += pin.recommended ? "true" : "false";
        json += ",";

        json += "\"reserved\":";
        json += (pin.reserved || runtimeReserved) ? "true" : "false";
        json += ",";

        json += "\"function\":\"";

        if (runtimeReserved) {
            json += "External Software Reset";
        } else {
            json += pin.function;
        }

        json += "\",";

        json += "\"restriction\":\"";

        if (runtimeReserved) {
            json += "Reserved for External Software Reset on GPIO10.";
        } else {
            json += pin.restriction;
        }

        json += "\"";
    }

    void sendSettingsPage() {
        if (webSettings == nullptr || !webSettings->isReady()) {
            server.send(
                503,
                "text/plain; charset=utf-8",
                "Web settings unavailable."
            );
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

    <p>
        Settings are stored on device...
        <a href="/dashboard">DASHBOARD →</a>
    </p>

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

                if (!response.ok) {
                    throw new Error(result.message || 'Save failed');
                }

                status.textContent = 'Settings saved successfully.';
            } catch (error) {
                status.textContent = error.message;
            }
        });
    </script>
</body>
</html>
)HTML");

        server.send(
            200,
            "text/html; charset=utf-8",
            html
        );
    }

    void saveWebSettings() {
        if (webSettings == nullptr || !webSettings->isReady()) {
            server.send(
                503,
                "application/json",
                "{\"success\":false,\"message\":\"Settings unavailable\"}"
            );
            return;
        }

        JsonDocument doc;

        const DeserializationError error = deserializeJson(
            doc,
            server.arg("plain")
        );

        if (error ||
            !doc["css_url"].is<const char*>() ||
            !doc["js_url"].is<const char*>()) {

            server.send(
                400,
                "application/json",
                "{\"success\":false,\"message\":\"Invalid JSON or missing URL\"}"
            );
            return;
        }

        const String cssUrl = doc["css_url"].as<String>();
        const String jsUrl = doc["js_url"].as<String>();

        if (!webSettings->isValidConfiguration(cssUrl, jsUrl)) {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"message\":\"Invalid URL\"}"
            );
            return;
        }

        if (!webSettings->save(cssUrl, jsUrl)) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"message\":\"Failed to save settings\"}"
            );
            return;
        }

        server.send(
            200,
            "application/json",
            "{\"success\":true,\"message\":\"Settings saved\"}"
        );
    }

    void sendDashboard() {
        if (webSettings == nullptr || !webSettings->isReady()) {
            server.send(
                503,
                "text/plain; charset=utf-8",
                "Dashboard settings unavailable."
            );
            return;
        }

        String html;
        html.reserve(700);

        html += F(
            "<!DOCTYPE html>"
            "<html lang=\"en\">"
            "<head>"
            "<meta charset=\"UTF-8\">"
            "<meta name=\"viewport\" content=\"width=device-width, initial-scale=1\">"
            "<title>ESP32 Dashboard</title>"
            "<link rel=\"stylesheet\" href=\""
        );

        html += escapeHtml(webSettings->getCssUrl());
        html += F("\">");
        html += F("<script type=\"module\" src=\"");
        html += escapeHtml(webSettings->getJsUrl());

        html += F(
            "\" defer></script>"
            "</head>"
            "<body>"
            "<div id=\"app\"></div>"
            "</body>"
            "</html>"
        );

        server.sendHeader(
            "Cache-Control",
            "no-store, no-cache, must-revalidate"
        );

        server.send(
            200,
            "text/html; charset=utf-8",
            html
        );
    }

    void sendSystemInfo() {
        if (wifiManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"error\":\"System information unavailable\"}"
            );
            return;
        }

        const bool wifiConnected = wifiManager->isConnected();

        String json;
        json.reserve(256);

        json += "{";

        json += "\"device\":\"";
        json += DEVICE_NAME;
        json += "\",";

        json += "\"firmware_version\":\"";
        json += FIRMWARE_VERSION;
        json += "\",";

        json += "\"uptime_seconds\":";
        json += String(millis() / 1000);
        json += ",";

        json += "\"wifi\":{";

        json += "\"enabled\":";
        json += wifiManager->isEnabled() ? "true" : "false";
        json += ",";

        json += "\"connected\":";
        json += wifiConnected ? "true" : "false";
        json += ",";

        json += "\"ip\":";

        if (wifiConnected) {
            json += "\"";
            json += wifiManager->localIP().toString();
            json += "\"";
        } else {
            json += "null";
        }

        json += ",";

        json += "\"rssi_dbm\":";

        if (wifiConnected) {
            json += String(wifiManager->rssi());
        } else {
            json += "null";
        }

        json += "},";

        json += "\"gpio\":{";
        json += "\"available_count\":";
        json += String(BOARD_PIN_COUNT);
        json += "}";

        json += ",";

        json += "\"reset\":{";
        json += "\"enabled\":";
        json += externalReset->isEnabled() ? "true" : "false";
        json += ",";
        json += "\"gpio\":";
        json += String(externalReset->getGpio());
        json += "}";

        json += "}";

        server.send(200, "application/json", json);
    }

    void sendResetSettings() {
        if (externalReset == nullptr) {
            server.send(
                503,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"RESET_UNAVAILABLE\",\"message\":\"External Reset unavailable\"}}"
            );
            return;
        }

        String json;
        json.reserve(100);

        json += "{";
        json += "\"success\":true,";
        json += "\"enabled\":";
        json += externalReset->isEnabled() ? "true" : "false";
        json += ",";
        json += "\"gpio\":";
        json += String(externalReset->getGpio());
        json += "}";

        server.send(200, "application/json", json);
    }

    void restartDevice() {
        if (restartPending) {
            server.send(
                409,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"RESTART_PENDING\",\"message\":\"Device restart is already scheduled\"}}"
            );
            return;
        }

        restartPending = true;
        restartRequestedAt = millis();

        server.send(
            202,
            "application/json",
            "{\"success\":true,\"message\":\"Device restart scheduled\"}"
        );

        Serial.println("[SYSTEM] Software restart scheduled.");
    }

    void updateResetSettings() {
        if (externalReset == nullptr) {
            server.send(
                503,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"RESET_UNAVAILABLE\",\"message\":\"External Reset unavailable\"}}"
            );
            return;
        }

        JsonDocument doc;

        const DeserializationError error = deserializeJson(
            doc,
            server.arg("plain")
        );

        if (error || !doc["enabled"].is<bool>()) {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_JSON\",\"message\":\"Expected boolean enabled\"}}"
            );
            return;
        }

        const bool enabled = doc["enabled"].as<bool>();

        if (!externalReset->setEnabled(enabled)) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"RESET_UPDATE_FAILED\",\"message\":\"Failed to update External Reset\"}}"
            );
            return;
        }

        String json;
        json.reserve(100);

        json += "{";
        json += "\"success\":true,";
        json += "\"enabled\":";
        json += externalReset->isEnabled() ? "true" : "false";
        json += ",";
        json += "\"gpio\":";
        json += String(externalReset->getGpio());
        json += "}";

        server.send(200, "application/json", json);
    }

    void sendGpioList() {
        if (gpioManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MANAGER_UNAVAILABLE\",\"message\":\"GPIO manager unavailable\"}}"
            );
            return;
        }

        String json;
        json.reserve(2500);

        json += "{";
        json += "\"success\":true,";
        json += "\"count\":";
        json += String(BOARD_PIN_COUNT);
        json += ",";
        json += "\"pins\":[";

        bool firstPin = true;

        for (size_t i = 0; i < BOARD_PIN_COUNT; i++) {
            const PinInfo& info = BOARD_PINS[i];

            GpioPinState state;

            if (!gpioManager->getPinState(info.gpio, state)) {
                continue;
            }

            if (!firstPin) json += ",";
            firstPin = false;

            json += "{";

            json += "\"gpio\":";
            json += String(state.gpio);
            json += ",";

            json += "\"mode\":\"";
            json += ControllerGpioManager::modeToString(state.mode);
            json += "\",";

            json += "\"configured\":";
            json += state.configured ? "true" : "false";
            json += ",";

            json += "\"value\":";

            uint8_t value = 0;

            if (!info.reserved &&
                state.configured &&
                gpioManager->readPin(state.gpio, value)) {
                json += String(value);
            } else {
                json += "null";
            }

            json += ",";

            appendPinMetadata(json, info);

            json += "}";
        }

        json += "]";
        json += "}";

        server.send(200, "application/json", json);
    }

    void handleNotFound() {
        const String uri = server.uri();
        const String prefix = "/api/gpio/";

        if (!uri.startsWith(prefix)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"NOT_FOUND\",\"message\":\"Endpoint not found\"}}"
            );
            return;
        }

        const String resource = uri.substring(prefix.length());

        const int slashIndex = resource.indexOf('/');

        const String pinText = slashIndex >= 0
            ? resource.substring(0, slashIndex)
            : resource;

        const String action = slashIndex >= 0
            ? resource.substring(slashIndex + 1)
            : "";

        if (pinText.length() == 0) {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_GPIO\",\"message\":\"Invalid GPIO number\"}}"
            );
            return;
        }

        unsigned int gpio = 0;

        for (size_t i = 0; i < pinText.length(); i++) {
            const char c = pinText.charAt(i);

            if (c < '0' || c > '9') {
                server.send(
                    400,
                    "application/json",
                    "{\"success\":false,\"error\":{\"code\":\"INVALID_GPIO\",\"message\":\"GPIO must be a number\"}}"
                );
                return;
            }

            gpio = gpio * 10 + (c - '0');

            if (gpio > 255) {
                server.send(
                    400,
                    "application/json",
                    "{\"success\":false,\"error\":{\"code\":\"INVALID_GPIO\",\"message\":\"GPIO number out of range\"}}"
                );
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
            server.send(
                405,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"METHOD_NOT_ALLOWED\",\"message\":\"Method not allowed\"}}"
            );
            return;
        }

        server.send(
            404,
            "application/json",
            "{\"success\":false,\"error\":{\"code\":\"NOT_FOUND\",\"message\":\"GPIO endpoint not found\"}}"
        );
    }

    void sendReservedError(uint8_t gpio) {
        const PinInfo* pin = findBoardPin(gpio);
        const bool runtimeReserved =
            gpioManager != nullptr &&
            gpioManager->isRuntimeReserved(gpio);

        String json;
        json.reserve(220);

        json += "{";
        json += "\"success\":false,";
        json += "\"error\":{";
        json += "\"code\":\"GPIO_RESERVED\",";
        json += "\"message\":\"";

        json += runtimeReserved
            ? "Reserved for External Software Reset."
            : pin != nullptr
                ? pin->restriction
                : "GPIO is reserved";

        json += "\"}";
        json += "}";

        server.send(409, "application/json", json);
    }

    void setGpioMode(uint8_t gpio) {
        if (gpioManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MANAGER_UNAVAILABLE\",\"message\":\"GPIO manager unavailable\"}}"
            );
            return;
        }

        if (!isBoardPinExposed(gpio)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO is not exposed on this board\"}}"
            );
            return;
        }

        if (isPinReserved(gpio) || gpioManager->isRuntimeReserved(gpio)) {
            sendReservedError(gpio);
            return;
        }

        JsonDocument doc;

        const DeserializationError error = deserializeJson(
            doc,
            server.arg("plain")
        );

        if (error || !doc["mode"].is<const char*>()) {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_JSON\",\"message\":\"Expected JSON body with mode\"}}"
            );
            return;
        }

        const char* mode = doc["mode"];

        GpioMode gpioMode;

        if (strcmp(mode, "INPUT") == 0) {
            gpioMode = GpioMode::MODE_INPUT;
        }
        else if (strcmp(mode, "OUTPUT") == 0) {
            gpioMode = GpioMode::MODE_OUTPUT;
        }
        else if (strcmp(mode, "INPUT_PULLUP") == 0) {
            gpioMode = GpioMode::MODE_INPUT_PULLUP;
        }
        else if (strcmp(mode, "INPUT_PULLDOWN") == 0) {
            gpioMode = GpioMode::MODE_INPUT_PULLDOWN;
        }
        else {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_MODE\",\"message\":\"Unsupported GPIO mode\"}}"
            );
            return;
        }

        if (!gpioManager->configurePin(gpio, gpioMode)) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_CONFIG_FAILED\",\"message\":\"Failed to configure GPIO\"}}"
            );
            return;
        }

        String json;
        json.reserve(120);

        json += "{";
        json += "\"success\":true,";
        json += "\"gpio\":";
        json += String(gpio);
        json += ",";
        json += "\"mode\":\"";
        json += ControllerGpioManager::modeToString(gpioMode);
        json += "\",";
        json += "\"configured\":true";
        json += "}";

        server.send(200, "application/json", json);
    }

    void setGpioValue(uint8_t gpio) {
        if (gpioManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MANAGER_UNAVAILABLE\",\"message\":\"GPIO manager unavailable\"}}"
            );
            return;
        }

        if (!isBoardPinExposed(gpio)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO is not exposed on this board\"}}"
            );
            return;
        }

        if (isPinReserved(gpio) || gpioManager->isRuntimeReserved(gpio)) {
            sendReservedError(gpio);
            return;
        }

        GpioPinState state;

        if (!gpioManager->getPinState(gpio, state)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO not found\"}}"
            );
            return;
        }

        if (!state.configured) {
            server.send(
                409,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_CONFIGURED\",\"message\":\"GPIO is not configured\"}}"
            );
            return;
        }

        if (state.mode != GpioMode::MODE_OUTPUT) {
            server.send(
                409,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MODE_CONFLICT\",\"message\":\"GPIO must be configured as OUTPUT\"}}"
            );
            return;
        }

        JsonDocument doc;

        const DeserializationError error = deserializeJson(
            doc,
            server.arg("plain")
        );

        if (error || !doc["value"].is<const char*>()) {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_JSON\",\"message\":\"Expected JSON body with value\"}}"
            );
            return;
        }

        const char* requestedValue = doc["value"];

        bool value;

        if (strcmp(requestedValue, "HIGH") == 0) {
            value = true;
        }
        else if (strcmp(requestedValue, "LOW") == 0) {
            value = false;
        }
        else {
            server.send(
                400,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"INVALID_VALUE\",\"message\":\"Value must be HIGH or LOW\"}}"
            );
            return;
        }

        if (!gpioManager->writePin(gpio, value)) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_WRITE_FAILED\",\"message\":\"Failed to write GPIO\"}}"
            );
            return;
        }

        String json;
        json.reserve(100);

        json += "{";
        json += "\"success\":true,";
        json += "\"gpio\":";
        json += String(gpio);
        json += ",";
        json += "\"value\":\"";
        json += value ? "HIGH" : "LOW";
        json += "\"";
        json += "}";

        server.send(200, "application/json", json);
    }

    void sendGpioPin(uint8_t gpio) {
        if (gpioManager == nullptr) {
            server.send(
                500,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_MANAGER_UNAVAILABLE\",\"message\":\"GPIO manager unavailable\"}}"
            );
            return;
        }

        if (!isBoardPinExposed(gpio)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO is not exposed on this board\"}}"
            );
            return;
        }

        const PinInfo* info = findBoardPin(gpio);

        GpioPinState state;

        if (!gpioManager->getPinState(gpio, state)) {
            server.send(
                404,
                "application/json",
                "{\"success\":false,\"error\":{\"code\":\"GPIO_NOT_FOUND\",\"message\":\"GPIO not found\"}}"
            );
            return;
        }

        uint8_t value = 0;
        const bool valueValid =
            !info->reserved &&
            state.configured &&
            gpioManager->readPin(gpio, value);

        String json;
        json.reserve(400);

        json += "{";
        json += "\"success\":true,";
        json += "\"gpio\":";
        json += String(gpio);
        json += ",";
        json += "\"mode\":\"";
        json += ControllerGpioManager::modeToString(state.mode);
        json += "\",";
        json += "\"configured\":";
        json += state.configured ? "true" : "false";
        json += ",";
        json += "\"value\":";

        if (valueValid) {
            json += String(value);
        } else {
            json += "null";
        }

        json += ",";

        appendPinMetadata(json, *info);

        json += "}";

        server.send(200, "application/json", json);
    }
};

#endif // ESP32_C3_CONTROLLER_WEB_SERVER_MANAGER_H