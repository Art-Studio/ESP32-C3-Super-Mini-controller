#ifndef ESP32_C3_CONTROLLER_CONFIG_H
#define ESP32_C3_CONTROLLER_CONFIG_H

#define DEVICE_NAME "ESP32-C3 Controller"

#define FIRMWARE_VERSION "0.1.0"

#define WIFI_CONNECT_TIMEOUT_MS 20000

#define WEB_SERVER_PORT 80

#define WEBSOCKET_PORT 81

#define SERIAL_BAUD_RATE 115200

#define GPIO_UPDATE_INTERVAL_MS 1000

#define SYSTEM_INFO_UPDATE_INTERVAL_MS 5000

#define WIFI_RECONNECT_INTERVAL_MS 10000

// External Dashboard
#define WEB_SETTINGS_NAMESPACE "web-ui"

#define DASHBOARD_DEFAULT_CSS_URL \
    "https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.css"

#define DASHBOARD_DEFAULT_JS_URL \
    "https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.js"

#define DASHBOARD_MAX_URL_LENGTH 255

#endif // ESP32_C3_CONTROLLER_CONFIG_H
