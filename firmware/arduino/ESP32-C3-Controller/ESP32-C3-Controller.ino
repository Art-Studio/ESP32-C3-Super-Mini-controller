#include <Arduino.h>

#include "config/Config.h"
#include "config/Pins.h"
#include "secrets.h"

#include "core/WiFiManager.h"
#include "core/WebServerManager.h"

ControllerWiFiManager wifiManager;
ControllerWebServer webServer;

static unsigned long lastStatusUpdate = 0;

void printSystemInfo() {
    Serial.println();
    Serial.println("================================");
    Serial.println(DEVICE_NAME);
    Serial.println("Firmware version: " FIRMWARE_VERSION);
    Serial.println("Hardware: ESP32-C3 Super Mini");

    Serial.printf(
        "Available GPIO pins: %u\n",
        static_cast<unsigned int>(BOARD_PIN_COUNT)
    );

    Serial.println("================================");
}

void processSerialCommands() {
    static String inputBuffer;

    while (Serial.available()) {
        const char c = static_cast<char>(Serial.read());

        if (c == '\r') continue;

        if (c == '\n') {
            inputBuffer.trim();
            inputBuffer.toLowerCase();

            if (inputBuffer == "wifi off") {
                wifiManager.setEnabled(false);
            }
            else if (inputBuffer == "wifi on") {
                wifiManager.setEnabled(true);
            }
            else if (inputBuffer == "wifi status") {
                Serial.print("[WiFi] Enabled: ");
                Serial.println(wifiManager.isEnabled() ? "Yes" : "No");

                Serial.print("[WiFi] Connected: ");
                Serial.println(wifiManager.isConnected() ? "Yes" : "No");

                if (wifiManager.isConnected()) {
                    Serial.print("[WiFi] IP: ");
                    Serial.println(wifiManager.localIP());

                    Serial.print("[WiFi] RSSI: ");
                    Serial.print(wifiManager.rssi());
                    Serial.println(" dBm");
                }
            }
            else if (inputBuffer.length() > 0) {
                Serial.println("[Serial] Unknown command.");
                Serial.println("[Serial] Available commands:");
                Serial.println("  wifi off");
                Serial.println("  wifi on");
                Serial.println("  wifi status");
            }

            inputBuffer = "";
        }
        else if (inputBuffer.length() < 64) {
            inputBuffer += c;
        }
    }
}

void setup() {
    Serial.begin(SERIAL_BAUD_RATE);
    delay(500);

    printSystemInfo();

    wifiManager.begin(WIFI_SSID, WIFI_PASSWORD);
    webServer.begin(wifiManager);

    Serial.println("[SYSTEM] Initialization completed.");
    Serial.println("[Serial] Type 'wifi status' to check Wi-Fi.");
}

void loop() {
    const unsigned long currentMillis = millis();

    processSerialCommands();

    wifiManager.loop();
    webServer.loop();

    if (currentMillis - lastStatusUpdate >=
        SYSTEM_INFO_UPDATE_INTERVAL_MS) {

        lastStatusUpdate = currentMillis;

        Serial.printf(
            "[SYSTEM] Uptime: %lu seconds\n",
            currentMillis / 1000
        );

        if (wifiManager.isConnected()) {
            Serial.print("[SYSTEM] IP: ");
            Serial.println(wifiManager.localIP());

            Serial.print("[SYSTEM] RSSI: ");
            Serial.print(wifiManager.rssi());
            Serial.println(" dBm");
        }
        else {
            Serial.println("[SYSTEM] Wi-Fi: Disconnected");
        }
    }

    delay(10);
}
