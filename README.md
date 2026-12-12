# ESP32-C3 Super Mini Controller

A modular Wi-Fi controller based on the ESP32-C3 Super Mini. The firmware provides Wi-Fi connectivity, HTTP and WebSocket services, GPIO management, a REST API, hardware-aware GPIO restrictions, and a configurable external dashboard.

## Implemented Features

### Connectivity

- Wi-Fi station connection and automatic reconnection.
- HTTP server on port `80`.
- WebSocket server on port `81`.
- `GET /api/health` — controller health status.
- `GET /api/system` — system information.

### GPIO Management

- `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN` modes.
- Digital GPIO read and write operations.
- GPIO configuration and control through the REST API.
- GPIO Manager change callback connected to WebSocket notifications.
- Physical input-change detection through periodic GPIO polling.
- GPIO state synchronization when a WebSocket client connects.
- Hardware metadata for exposed GPIO pins.
- Recommended, restricted and reserved pin identification.
- GPIO9 reserved for the BOOT function and excluded from normal GPIO operations.

GPIO polling is handled by `GpioManager.pollChanges()` from the main loop. The polling interval is configured in `Config.h`.

Pull-up/pull-down electrical behavior and physical input-change notifications still require additional hardware verification.

### GPIO Hardware Policy

The controller uses hardware metadata to describe pin functions and restrictions.

| GPIO | Hardware Function | Controller Policy |
|---|---|---|
| GPIO0 | ADC1 / GPIO | Recommended |
| GPIO1 | ADC1 / GPIO | Recommended |
| GPIO2 | Strapping pin | Available with warning |
| GPIO3 | ADC1 / GPIO | Recommended |
| GPIO4 | JTAG / ADC1 | Available with warning |
| GPIO5 | JTAG / ADC2 | Available with warning |
| GPIO6 | JTAG | Available with warning |
| GPIO7 | JTAG | Available with warning |
| GPIO8 | Strapping / possible onboard LED | Available with warning |
| GPIO9 | BOOT button / strapping | Reserved |
| GPIO10 | General-purpose GPIO | Recommended |
| GPIO20 | UART0 RX | Available with warning |
| GPIO21 | UART0 TX | Available with warning |

**Important:**

- GPIO9 is reserved for the BOOT function. Normal GPIO configuration, reading and writing are disabled.
- GPIO2 and GPIO8 are strapping pins. Their electrical state can affect the boot process.
- GPIO4–GPIO7 have JTAG-related functions.
- GPIO8 may also be connected to an onboard LED, depending on the board revision.
- GPIO20 and GPIO21 are associated with UART0.
- GPIO10 currently operates as a regular GPIO. External Software Reset functionality is not implemented yet.

The hardware metadata is defined in:

`firmware/arduino/ESP32-C3-Controller/config/Pins.h`

## HTTP REST API

### Endpoints

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/` | Embedded settings page |
| `POST` | `/api/web-settings` | Save external CSS/JS URLs |
| `GET` | `/dashboard` | Dashboard HTML shell |
| `GET` | `/api/health` | Health status |
| `GET` | `/api/system` | System information |
| `GET` | `/api/gpio` | List exposed GPIO pins and metadata |
| `GET` | `/api/gpio/{pin}` | Get GPIO state and metadata |
| `PUT` | `/api/gpio/{pin}/mode` | Configure GPIO mode |
| `PUT` | `/api/gpio/{pin}/value` | Set output to `HIGH` or `LOW` |

### GPIO Metadata

GPIO responses include hardware information:

- `gpio` — GPIO number.
- `label` — pin label.
- `flags` — hardware restriction flags.
- `recommended` — whether the pin is recommended for general use.
- `reserved` — whether the pin is reserved.
- `function` — hardware function.
- `restriction` — explanation of the pin restriction.

GPIO state responses also include configuration and value information.

The `value` field can be:

- `0` — `LOW`.
- `1` — `HIGH`.
- `null` — value unavailable or not applicable.

### Reserved GPIO Response

Attempts to configure or write to a reserved pin return HTTP `409 Conflict`.

Example:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_RESERVED",
    "message": "Reserved for the BOOT function. GPIO configuration is disabled."
  }
}
```

GPIO9 remains visible through the API so that clients can display its hardware metadata, but it cannot be configured as a regular GPIO.

## WebSocket

The WebSocket server listens on port `81`.

Connect using:

```javascript
const ws = new WebSocket('ws://<device-ip>:81');
```

Use `wss://` when the deployment provides a secure WebSocket endpoint.

### Events

#### `initial_state`

Sent when a client connects.

Contains the current:

- System state.
- Wi-Fi state.
- GPIO states and hardware metadata.

#### `gpio_changed`

Broadcast when a GPIO mode or value changes.

Example:

```json
{
  "event": "gpio_changed",
  "data": {
    "gpio": 10,
    "mode": "OUTPUT",
    "configured": true,
    "value": 0,
    "mode_changed": false,
    "value_changed": true
  }
}
```

GPIO events include hardware metadata. Reserved GPIO9 is reported with `value: null`.

### Heartbeat

- Ping interval: 15 seconds.
- Pong timeout: 3 seconds.
- Disconnect after 2 consecutive heartbeat failures.

### Communication Model

REST and WebSocket have separate responsibilities:

- REST is used for commands and explicit data requests.
- WebSocket provides initial state synchronization and real-time updates.
- GPIO state is not periodically polled by the frontend through REST.
- Physical GPIO input changes are detected by the firmware polling routine and propagated through the GPIO change callback.

## Web Settings and Dashboard

The controller supports an externally hosted frontend.

### Settings

Open:

`http://<device-ip>/`

The embedded settings page allows the user to configure external CSS and JavaScript URLs.

`POST /api/web-settings` validates and saves the URLs in ESP32 Preferences (NVS).

### Dashboard

Open:

`http://<device-ip>/dashboard`

The ESP32 returns an HTML shell that loads the configured external CSS and JavaScript assets.

The ESP32 does not download or store external frontend files.

### Default External Assets

```text
https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.css
https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.js
```

## Frontend Architecture

The frontend uses native JavaScript ES Modules without a build system.

Main structure:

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

The frontend is responsible for:

- Dashboard rendering.
- REST API requests.
- WebSocket connection and reconnection.
- GPIO controls and state updates.
- Displaying hardware warnings and reserved pin information.

## Hardware and Development

- Board: ESP32-C3 Super Mini.
- Microcontroller: ESP32-C3.
- Framework: Arduino Core for ESP32.
- Development environment: Arduino IDE 2.x / Visual Studio Code.
- Logic voltage: 3.3 V.

**Warning:** Never apply 5 V directly to ESP32-C3 GPIO pins.

For hardware details, pin definitions and restrictions, see:

- `docs/hardware.md`
- `firmware/arduino/ESP32-C3-Controller/config/Pins.h`

## Development Status

### Implemented

- Wi-Fi connectivity and automatic reconnection.
- HTTP server and REST API.
- WebSocket server and heartbeat.
- GPIO configuration and control.
- GPIO change callbacks and physical input polling.
- GPIO hardware metadata.
- Reserved BOOT pin protection for GPIO9.
- REST error handling for reserved GPIO.
- WebSocket state synchronization and GPIO notifications.
- Dashboard frontend with REST and WebSocket integration.
- Persistent external CSS/JS settings using Preferences (NVS).

### Remaining Verification and Planned Features

- Additional hardware verification of GPIO input behavior.
- Pull-up/pull-down electrical behavior verification.
- External Software Reset functionality on GPIO10.
- ADC support.
- PWM support.
- I2C support.
- SPI support.
- Authentication.
- MQTT integration.
- Home Assistant integration.

See `docs/roadmap.md` for development plans.

## Security

The REST API and WebSocket server currently have no authentication.

Use the controller only on a trusted network.

The configured external JavaScript is trusted code and can issue requests to the controller. Only use external assets from sources you trust.

Do not commit credentials, passwords or API secrets to the repository.