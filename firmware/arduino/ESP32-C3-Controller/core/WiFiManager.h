#ifndef ESP32_C3_CONTROLLER_WIFI_MANAGER_H
#define ESP32_C3_CONTROLLER_WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>
#include <Preferences.h>

#include "../config/Config.h"

#define WIFI_POWER_NAMESPACE "wifi-power"

class ControllerWiFiManager {
public:
    void begin(const char* ssid, const char* password) {
        if (started) return;

        savedSsid = ssid;
        savedPassword = password;

        if (!preferences.begin(WIFI_POWER_NAMESPACE, false)) {
            Serial.println("[WiFi] Preferences initialization failed.");
        } else {
            preferencesReady = true;
            sleepEnabled = preferences.getBool("sleep_enabled", true);
        }

        Serial.println("[WiFi] Initializing...");

        WiFi.mode(WIFI_STA);

        if (!WiFi.setSleep(sleepEnabled)) {
            Serial.println("[WiFi] Failed to configure power save mode.");
        }

        WiFi.setAutoReconnect(true);
        WiFi.begin(savedSsid.c_str(), savedPassword.c_str());

        lastReconnectAttempt = millis();
        started = true;

        Serial.printf(
            "[WiFi] Modem Sleep: %s\n",
            sleepEnabled ? "Enabled" : "Disabled"
        );

        Serial.println("[WiFi] Connection started.");
    }

    void loop() {
        if (!started || manuallyDisabled) return;

        const bool connected = isConnected();

        if (connected && !wasConnected) {
            wasConnected = true;

            Serial.println("[WiFi] Connected.");
            Serial.print("[WiFi] IP address: ");
            Serial.println(WiFi.localIP());
            Serial.print("[WiFi] Signal strength: ");
            Serial.print(WiFi.RSSI());
            Serial.println(" dBm");
        }

        if (!connected && wasConnected) {
            wasConnected = false;
            Serial.println("[WiFi] Connection lost.");
        }

        const unsigned long now = millis();

        if (!connected &&
            now - lastReconnectAttempt >= WIFI_RECONNECT_INTERVAL_MS) {

            lastReconnectAttempt = now;

            Serial.println("[WiFi] Reconnecting...");
            WiFi.reconnect();
        }
    }

    void setEnabled(bool enabled) {
        if (!started) return;

        if (!enabled) {
            if (manuallyDisabled) return;

            manuallyDisabled = true;
            wasConnected = false;

            WiFi.setAutoReconnect(false);
            WiFi.disconnect(false, false);

            Serial.println("[WiFi] Disabled manually.");
            return;
        }

        if (!manuallyDisabled) return;

        manuallyDisabled = false;

        WiFi.mode(WIFI_STA);
        WiFi.setSleep(sleepEnabled);
        WiFi.setAutoReconnect(true);
        WiFi.begin(savedSsid.c_str(), savedPassword.c_str());

        lastReconnectAttempt = millis();

        Serial.println("[WiFi] Enabling connection...");
    }

    void shutdownForDeepSleep() {
        if (!started) return;

        manuallyDisabled = true;
        wasConnected = false;

        WiFi.setAutoReconnect(false);
        WiFi.disconnect(true, false);
        WiFi.mode(WIFI_OFF);

        Serial.println("[WiFi] Disabled for Deep Sleep.");
    }

    bool setSleepEnabled(bool enabled) {
        if (!started || !preferencesReady) {
            return false;
        }

        if (!WiFi.setSleep(enabled)) {
            Serial.println("[WiFi] Failed to change Modem Sleep.");
            return false;
        }

        if (preferences.putBool("sleep_enabled", enabled) == 0) {
            WiFi.setSleep(sleepEnabled);

            Serial.println("[WiFi] Failed to save power settings.");
            return false;
        }

        sleepEnabled = enabled;

        Serial.printf(
            "[WiFi] Modem Sleep: %s\n",
            enabled ? "Enabled" : "Disabled"
        );

        return true;
    }

    bool isSleepEnabled() const {
        return sleepEnabled;
    }

    bool isConnected() const {
        return WiFi.status() == WL_CONNECTED;
    }

    bool isEnabled() const {
        return started && !manuallyDisabled;
    }

    IPAddress localIP() const {
        return WiFi.localIP();
    }

    int32_t rssi() const {
        return isConnected() ? WiFi.RSSI() : 0;
    }

private:
    bool started = false;
    bool wasConnected = false;
    bool manuallyDisabled = false;

    bool sleepEnabled = true;
    bool preferencesReady = false;

    Preferences preferences;

    String savedSsid;
    String savedPassword;

    unsigned long lastReconnectAttempt = 0;
};

#endif