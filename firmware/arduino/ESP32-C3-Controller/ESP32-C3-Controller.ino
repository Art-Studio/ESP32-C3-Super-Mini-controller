#include <Arduino.h>

#include "config/Config.h"
#include "config/Pins.h"
#include "secrets.h"

#include "modules/GpioManager.h"
#include "modules/AdcManager.h"
#include "modules/OnboardLedManager.h"
#include "modules/ExternalResetManager.h"
#include "modules/DeepSleepManager.h"
#include "modules/PeripheralConfig.h"
#include "modules/PeripheralConfigStore.h"
#include "modules/PeripheralRegistry.h"
#include "modules/PeripheralManager.h"
#include "modules/InterfaceResourceManager.h"
#include "modules/InterfaceConfig.h"
#include "modules/InterfaceConfigStore.h"

#include "core/WebSettingsManager.h"
#include "core/WiFiManager.h"
#include "core/WebServerManager.h"
#include "core/WebSocketManager.h"

ControllerWebSettings webSettings;
ControllerWiFiManager wifiManager;
ControllerWebServer webServer;
ControllerWebSocket webSocket;
ControllerGpioManager gpioManager;
ControllerAdcManager adcManager;
ControllerOnboardLed onboardLed;
ControllerExternalReset externalReset;
ControllerDeepSleep deepSleep;

ControllerPeripheralConfigStore peripheralConfigStore;
PeripheralConfig peripheralConfig;
ControllerPeripheralManager peripheralManager;
ControllerInterfaceResourceManager interfaceResourceManager;
ControllerInterfaceConfigStore interfaceConfigStore;
InterfaceConfig interfaceConfig;

static unsigned long lastStatusUpdate = 0;

void printSystemInfo() {
    Serial.println();
    Serial.println("================================");
    Serial.println(DEVICE_NAME);
    Serial.println("Firmware version: " FIRMWARE_VERSION);
    Serial.println("Hardware: ESP32-C3 Super Mini");
    Serial.printf("Available GPIO pins: %u\n",
        static_cast<unsigned int>(BOARD_PIN_COUNT));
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
            if (inputBuffer == "wifi off") wifiManager.setEnabled(false);
            else if (inputBuffer == "wifi on") wifiManager.setEnabled(true);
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
            else if (inputBuffer == "gpio 10 output") {
                Serial.println(gpioManager.configurePin(10, GpioMode::MODE_OUTPUT)
                    ? "[GPIO] GPIO10 is OUTPUT." : "[GPIO] Configuration failed.");
            }
            else if (inputBuffer == "gpio 10 high") {
                Serial.println(gpioManager.writePin(10, HIGH)
                    ? "[GPIO] GPIO10 = HIGH" : "[GPIO] Write failed.");
            }
            else if (inputBuffer == "gpio 10 low") {
                Serial.println(gpioManager.writePin(10, LOW)
                    ? "[GPIO] GPIO10 = LOW" : "[GPIO] Write failed.");
            }
            else if (inputBuffer == "gpio 10 input") {
                Serial.println(gpioManager.configurePin(10, GpioMode::MODE_INPUT)
                    ? "[GPIO] GPIO10 is INPUT." : "[GPIO] Configuration failed.");
            }
            else if (inputBuffer == "gpio 10 read") {
                uint8_t value;
                if (gpioManager.readPin(10, value))
                    Serial.printf("[GPIO] GPIO10 = %s\n", value ? "HIGH" : "LOW");
                else Serial.println("[GPIO] Read failed.");
            }
            else if (inputBuffer.length() > 0) {
                Serial.println("[Serial] Unknown command.");
                Serial.println("[Serial] Available commands:");
                Serial.println("  wifi off");
                Serial.println("  wifi on");
                Serial.println("  wifi status");
            }
            inputBuffer = "";
        } else if (inputBuffer.length() < 64) inputBuffer += c;
    }
}

void setup() {
    Serial.begin(SERIAL_BAUD_RATE);
    delay(500);
    printSystemInfo();

    gpioManager.begin();
    if (!interfaceResourceManager.begin(gpioManager))
        Serial.println("[InterfaceResources] Initialization failed.");

    if (interfaceConfigStore.begin()) {
        const InterfaceConfigLoadResult result = interfaceConfigStore.load(interfaceConfig);
        if (result == InterfaceConfigLoadResult::OK ||
            result == InterfaceConfigLoadResult::EMPTY) {
            Serial.printf("[InterfaceConfig] Loaded %u interface configuration(s).\n",
                static_cast<unsigned int>(interfaceConfig.count));
        } else {
            Serial.printf("[InterfaceConfig] Stored configuration rejected (code %u).\n",
                static_cast<unsigned int>(result));
            interfaceConfig.clear();
        }
    } else {
        Serial.println("[InterfaceConfig] Store unavailable; interfaces remain unconfigured.");
    }

    // ADC manager now initializes the ADC subsystem only. ADC GPIO channels
    // are created dynamically from the saved peripheral assignments below.
    adcManager.begin(gpioManager);
    onboardLed.begin(gpioManager);
    externalReset.begin();
    deepSleep.begin(gpioManager);

    if (peripheralConfigStore.begin()) {
        if (!peripheralManager.begin(gpioManager, adcManager, peripheralConfigStore, externalReset))
            Serial.println("[PeripheralManager] Initialization completed with configuration errors.");
    } else {
        Serial.println("[PeripheralConfig] Store unavailable; peripherals were not restored.");
    }

    webSettings.begin();
    wifiManager.begin(WIFI_SSID, WIFI_PASSWORD);
    webServer.begin(wifiManager, gpioManager, adcManager, webSettings,
                    externalReset, onboardLed, deepSleep, peripheralManager,
                    interfaceResourceManager, interfaceConfig, interfaceConfigStore);
    webSocket.begin(wifiManager, gpioManager, adcManager, externalReset, peripheralManager);

    Serial.println("[SYSTEM] Initialization completed.");
    Serial.println("[Serial] Type 'wifi status' to check Wi-Fi.");
}

void loop() {
    const unsigned long currentMillis = millis();
    processSerialCommands();
    wifiManager.loop();
    webServer.loop();
    webSocket.loop();
    gpioManager.pollChanges();
    adcManager.loop();
    peripheralManager.loop();
    onboardLed.loop();

    if (currentMillis - lastStatusUpdate >= SYSTEM_INFO_UPDATE_INTERVAL_MS) {
        lastStatusUpdate = currentMillis;
        Serial.printf("[SYSTEM] Uptime: %lu seconds\n", currentMillis / 1000);
        if (wifiManager.isConnected()) {
            Serial.print("[SYSTEM] IP: ");
            Serial.println(wifiManager.localIP());
            Serial.print("[SYSTEM] RSSI: ");
            Serial.print(wifiManager.rssi());
            Serial.println(" dBm");
        } else Serial.println("[SYSTEM] Wi-Fi: Disconnected");
    }
    delay(10);
}
