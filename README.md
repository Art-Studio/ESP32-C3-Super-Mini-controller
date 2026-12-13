# ESP32-C3 Super Mini Controller

A modular Wi-Fi controller for the ESP32-C3 Super Mini. The firmware provides Wi-Fi connectivity and power management, an HTTP REST API, WebSocket notifications, hardware-aware GPIO management, External Software Reset, onboard LED testing, and configurable Deep Sleep.

- Firmware version: `0.1.2`
- HTTP server: port `80`
- WebSocket server: port `81`
- Framework: Arduino Core for ESP32
- Tested Arduino IDE board profile: `ESP32C3 Dev Module`
- Tested Arduino-ESP32 Core: `4.0.0`

## Features

### Connectivity and power management

- Wi-Fi station connection and automatic reconnection.
- Configurable Wi-Fi Modem Sleep, enabled by default.
- Wi-Fi Sleep setting persisted in Preferences (NVS).
- Controlled Wi-Fi shutdown before Deep Sleep.
- Configurable Deep Sleep duration from 1 to 86400 seconds through REST API and Dashboard.
- Deep Sleep wake-up by timer or active-LOW button on GPIO0.
- Normal boot sequence after wake-up; Wi-Fi and network services initialize again.

### GPIO

- `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN` modes.
- Digital GPIO read and write operations.
- GPIO change callback and periodic input polling.
- Hardware metadata exposed through REST and WebSocket.
- Recommended, restricted and reserved pin identification.
- GPIO9 permanently reserved for the BOOT function.
- GPIO0 used by External Software Reset when enabled and by Deep Sleep wake-up.
- GPIO10 available for ordinary GPIO use.

GPIO input polling is performed by `GpioManager.pollChanges()` from the main loop. The polling interval is configured by `GPIO_UPDATE_INTERVAL_MS` in `config/Config.h`.

### External Software Reset (GPIO0)

External Software Reset is enabled by default and its state is stored in ESP32 Preferences (NVS).

- GPIO: `0`
- Active level: `LOW`
- Input mode while enabled: `INPUT_PULLUP`
- Debounce interval: `50 ms`
- A stable LOW signal requests `ESP.restart()`.
- The feature can be enabled or disabled through the Dashboard or REST API.
- While enabled, GPIO0 is runtime-reserved and cannot be configured as a normal GPIO.
- When disabled, GPIO0 is released for ordinary GPIO use, except while Deep Sleep is being prepared/entered.

Connect a momentary switch between GPIO0 and GND to request a software restart. The same physical input is used to wake the device from Deep Sleep. Do not apply 5 V to the pin.

### Deep Sleep

The Dashboard and REST API schedule Deep Sleep for a caller-specified duration.

- Endpoint: `POST /api/system/deep-sleep`
- Duration: integer seconds, `1`–`86400`.
- Timer wake-up is enabled for the requested duration.
- GPIO0 LOW wake-up is enabled.
- GPIO0 is reserved by the Deep Sleep manager while preparing for sleep, even if External Software Reset is disabled.
- The controller checks that the GPIO0 button is released before entering sleep.
- The HTTP response is sent before the controller shuts down the HTTP server and Wi-Fi.
- After wake-up, ESP32-C3 performs a normal boot; runtime state is initialized again and NVS settings are restored by their managers.

### Onboard LED test

- LED test uses GPIO8.
- The test blinks the pin four times.
- GPIO8 is temporarily reserved during the test.
- The test does not take over a pin already configured by the user or reserved by another function.
- GPIO8 is returned to input/high-impedance mode after the test.

## GPIO hardware policy

| GPIO | Hardware function | Controller policy |
|---|---|---|
| GPIO0 | ADC1_CH0 / External Software Reset / Deep Sleep wake-up | Runtime-reserved while Reset is enabled; temporarily reserved for Deep Sleep |
| GPIO1 | ADC1_CH1 / GPIO | Recommended |
| GPIO2 | ADC1_CH2 / strapping | Available with warning |
| GPIO3 | ADC1_CH3 / GPIO | Recommended |
| GPIO4 | ADC1_CH4 / JTAG | Available with warning |
| GPIO5 | ADC2_CH0 / JTAG | Available with warning |
| GPIO6 | JTAG | Available with warning |
| GPIO7 | JTAG | Available with warning |
| GPIO8 | Strapping / possible onboard LED | Available with warning; temporarily reserved during LED test |
| GPIO9 | BOOT button / strapping | Permanently reserved |
| GPIO10 | General-purpose GPIO | Available |
| GPIO20 | UART0 RX | Available with warning |
| GPIO21 | UART0 TX | Available with warning |

Important hardware notes:

- GPIO9 is reserved; normal GPIO configuration, reading and writing are disabled.
- GPIO0 has two system functions: External Software Reset and Deep Sleep wake-up.
- GPIO2 and GPIO8 are strapping pins. External circuits can affect boot behavior.
- GPIO4–GPIO7 have JTAG-related functions.
- GPIO8 may be connected to an onboard LED, depending on board revision.
- GPIO20 and GPIO21 are associated with UART0.
- GPIO12–GPIO17 are used by SPI flash; GPIO18–GPIO19 are used by USB Serial/JTAG and are not exposed by this board map.

The authoritative pin metadata is in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`.

## REST API

All API routes use HTTP on port `80`. JSON request bodies must use `Content-Type: application/json`.

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/api/health` | Health status |
| `GET` | `/api/system` | Device, Wi-Fi, GPIO and Reset status |
| `GET` | `/api/gpio` | List exposed GPIO pins and metadata |
| `GET` | `/api/gpio/{pin}` | Get one GPIO state and metadata |
| `PUT` | `/api/gpio/{pin}/mode` | Configure GPIO mode |
| `PUT` | `/api/gpio/{pin}/value` | Set output to `HIGH` or `LOW` |
| `GET` | `/api/system/reset` | Get External Software Reset state |
| `PUT` | `/api/system/reset` | Enable or disable External Software Reset |
| `GET` | `/api/system/wifi-sleep` | Get Wi-Fi Modem Sleep state |
| `PUT` | `/api/system/wifi-sleep` | Enable or disable Wi-Fi Modem Sleep |
| `POST` | `/api/system/led-test` | Start onboard LED test on GPIO8 |
| `POST` | `/api/system/restart` | Schedule a software restart |
| `POST` | `/api/system/deep-sleep` | Schedule Deep Sleep |
| `POST` | `/api/web-settings` | Save external CSS/JavaScript URLs |

The embedded settings page is available at `/`, and the dashboard shell at `/dashboard`.

### GPIO modes and values

Supported mode request:

```json
{"mode":"OUTPUT"}
```

Supported modes: `INPUT`, `OUTPUT`, `INPUT_PULLUP`, `INPUT_PULLDOWN`.

Supported output request:

```json
{"value":"HIGH"}
```

Supported values: `HIGH` and `LOW`.

### External Software Reset API

Get current state:

```http
GET /api/system/reset
```

Enable or disable:

```http
PUT /api/system/reset
Content-Type: application/json

{"enabled":false}
```

The response contains `success`, `enabled` and `gpio`. The setting is persisted in NVS under namespace `external-reset`, key `enabled`; the default is `true` when no value has been saved.

### Wi-Fi Modem Sleep API

Get current state:

```http
GET /api/system/wifi-sleep
```

Enable or disable:

```http
PUT /api/system/wifi-sleep
Content-Type: application/json

{"enabled":true}
```

The setting is stored in NVS under namespace `wifi-power`, key `sleep_enabled`. The default is `true`. This setting controls Wi-Fi modem power saving while the device is connected; it is separate from Deep Sleep.

### Onboard LED test API

```http
POST /api/system/led-test
```

A successful request returns HTTP `202 Accepted` when the GPIO8 test has been started. The test is asynchronous and completes after four blinks.

### Deep Sleep API

Schedule Deep Sleep:

```http
POST /api/system/deep-sleep
Content-Type: application/json

{"duration_seconds":300}
```

A successful request returns HTTP `202 Accepted` and indicates that Deep Sleep is scheduled. The accepted duration is an integer from `1` through `86400` seconds.

The controller waits briefly so the response can reach the client, then stops the HTTP server, disables Wi-Fi and enters Deep Sleep. Wake-up sources are:

- Timer: the requested duration.
- GPIO0: active LOW, using a momentary switch to GND.

If GPIO0 is already LOW when the controller prepares to sleep, the transition is rejected so the device does not immediately wake again. GPIO0 must be released before the sleep request is processed.

After either wake-up source triggers, the chip restarts through the normal boot sequence. This is expected Deep Sleep behavior; it does not resume the previous execution context.

### Restart API

```http
POST /api/system/restart
```

A successful request returns HTTP `202 Accepted`. A second request while a restart is already pending returns HTTP `409 Conflict`. The firmware schedules `ESP.restart()` after a short response delay.

### Error responses

Most REST API errors use this structure:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_RESERVED",
    "message": "GPIO is temporarily reserved by a system function."
  }
}
```

Attempts to configure or write a reserved GPIO return HTTP `409 Conflict`. The legacy `/api/web-settings` endpoint retains its `success` and `message` response format for compatibility.

## WebSocket

The WebSocket server listens on port `81`.

```javascript
const ws = new WebSocket('ws://<device-ip>:81');

ws.onmessage = event => {
    const message = JSON.parse(event.data);
    console.log(message.event, message.data);
};
```

Use `wss://` when the deployment provides a secure WebSocket endpoint.

### Events

- `initial_state` — sent to a client after connection. Its `data` contains `system` (including Wi-Fi and Reset state) and `gpio` (available count and pin list).
- `gpio_changed` — broadcast when a GPIO mode or value changes. Includes state, hardware metadata and `mode_changed` / `value_changed` flags.
- `reset_changed` — broadcast when External Software Reset is enabled or disabled. Includes `enabled` and `gpio`. A corresponding `gpio_changed` event updates GPIO0 reservation metadata.

Reserved pins report `value: null`.

Heartbeat configuration:

- Ping interval: 15 seconds.
- Pong timeout: 3 seconds.
- Disconnect after 2 consecutive heartbeat failures.

WebSocket is used for state synchronization and notifications; GPIO commands and system configuration use REST.

## Dashboard and frontend

Open:

- Settings: `http://<device-ip>/`
- Dashboard: `http://<device-ip>/dashboard`

The settings page stores external CSS and JavaScript URLs in Preferences (NVS). The ESP32 serves the dashboard HTML shell but does not download or store the frontend assets.

Default assets:

```text
https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.css
https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.js
```

The frontend uses native JavaScript ES Modules without a build system. Main structure:

```text
web/
├── web.js
├── web.css
└── js/
    ├── app.js
    ├── api.js
    ├── tabs.js
    ├── websocket.js
    └── modules/
        ├── system.js
        ├── gpio.js
        ├── network.js
        ├── peripherals.js
        └── about.js
```

The Dashboard uses REST for system data and commands, and WebSocket for GPIO and Reset updates. System information is refreshed every 5 seconds. The System panel is rendered once and subsequent refreshes update its dynamic fields without replacing the panel, preserving user input such as the Deep Sleep duration field. The WebSocket client reconnects with an increasing delay, up to 30 seconds.

## Setup and development

1. Install Arduino IDE 2.x and the Arduino Core for ESP32.
2. Select the `ESP32C3 Dev Module` board profile.
3. Install the libraries required by the sketch, including ArduinoJson and WebSocketsServer, if they are not already available through the selected ESP32 Core/library setup.
4. Open `firmware/arduino/ESP32-C3-Controller/ESP32-C3-Controller.ino`.
5. Create `secrets.h` from `secrets.example.h` and enter the local Wi-Fi credentials. Do not commit the real credentials.
6. Build and upload the firmware.
7. Open Serial Monitor at `115200` baud and note the IP address printed by the controller.
8. Open `http://<device-ip>/`, configure external CSS/JS URLs if needed, then open `/dashboard`.

The project is based on 3.3 V logic. Never apply 5 V directly to ESP32-C3 GPIO pins. Use suitable drivers for relays, motors and other high-current loads.

## Documentation

- `docs/architecture.md` — firmware layers, REST contract, WebSocket protocol, power managers and data flow.
- `docs/hardware.md` — board pinout, GPIO assignments, wake-up wiring and electrical safety.
- `docs/roadmap.md` — implementation and verification status.

## Development status

Implemented and verified:

- Wi-Fi connection, automatic reconnection and configurable Modem Sleep.
- HTTP server, REST API and embedded settings page.
- Dashboard shell and external frontend integration.
- WebSocket server, heartbeat, initial state and live GPIO/Reset notifications.
- GPIO modes, digital read/write, callbacks and periodic input polling.
- Central GPIO hardware metadata and GPIO9 protection.
- GPIO0 External Software Reset with NVS persistence and runtime reservation.
- GPIO8 onboard LED test with temporary pin reservation.
- Deep Sleep timer wake-up and GPIO0 active-LOW wake-up, tested on hardware.
- Automatic normal boot and Wi-Fi reconnection after Deep Sleep.
- Dashboard controls for Wi-Fi Sleep, LED test, External Software Reset, restart and Deep Sleep.
- Dashboard refresh without losing the entered Deep Sleep duration.

Still requiring additional hardware verification or implementation:

- Electrical verification of GPIO input and pull-up/pull-down behavior with external circuits.
- ADC and PWM support.
- I2C and SPI support.
- Authentication and authorization.
- MQTT and Home Assistant integration.

## Security

The REST API and WebSocket server currently have no authentication or authorization. Use the controller only on a trusted network.

The configured external JavaScript is trusted code and can issue requests to the controller. Only use external assets from sources you trust. Do not commit credentials, passwords or API secrets.
