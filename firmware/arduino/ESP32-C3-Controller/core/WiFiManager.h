#ifndef ESP32_C3_CONTROLLER_WIFI_MANAGER_H
#define ESP32_C3_CONTROLLER_WIFI_MANAGER_H

#include <Arduino.h>
#include <WiFi.h>

#include "../config/Config.h"

class ControllerWiFiManager {
public:
    void begin(const char* ssid, const char* password) {
        if (started) return;

        savedSsid = ssid;
        savedPassword = password;

        Serial.println("[WiFi] Initializing...");

        WiFi.mode(WIFI_STA);
        WiFi.setAutoReconnect(true);
        WiFi.begin(savedSsid.c_str(), savedPassword.c_str());

        lastReconnectAttempt = millis();
        started = true;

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
        WiFi.setAutoReconnect(true);
        WiFi.begin(savedSsid.c_str(), savedPassword.c_str());

        lastReconnectAttempt = millis();

        Serial.println("[WiFi] Enabling connection...");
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

    String savedSsid;
    String savedPassword;

    unsigned long lastReconnectAttempt = 0;
};

#endif
