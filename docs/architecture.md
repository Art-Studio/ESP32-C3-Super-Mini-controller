# System Architecture

## 1. Overview

The ESP32-C3 acts as the device backend. It manages Wi-Fi, HTTP and WebSocket
services, stores web settings in NVS, exposes system/GPIO functionality
through REST, publishes real-time state notifications, and serves an
embedded settings page plus a dashboard HTML shell.

The browser loads dashboard CSS and JavaScript from externally hosted URLs.
The ESP32 does not fetch or store those frontend files.

The GPIO hardware map is defined centrally in
`firmware/arduino/ESP32-C3-Controller/config/Pins.h`. Shared JSON response,
error and GPIO metadata helpers live in
`firmware/arduino/ESP32-C3-Controller/core/JsonHelpers.h`, so REST and
WebSocket expose the same hardware metadata rules.

## 2. Architecture Layers

### 2.1 Hardware layer

`ControllerGpioManager` owns GPIO configuration, digital reads/writes, state
tracking, input polling and a change callback.

Supported modes:
- `INPUT`
- `OUTPUT`
- `INPUT_PULLUP`
- `INPUT_PULLDOWN`

GPIO9 is reserved for the BOOT function. The manager rejects configuration,
read and write operations on reserved pins. GPIO9 remains present in the
board map and can be reported as metadata, but is not an ordinary GPIO.

The main `loop()` calls `gpioManager.pollChanges()`. Configured input pins are
checked periodically; detected value changes are sent to the registered
callback and can be broadcast through WebSocket.

GPIO10 has been tested in OUTPUT (`HIGH`/`LOW`) and INPUT modes. Pull-up and
pull-down electrical behavior still requires hardware testing.

### 2.2 Settings layer

`ControllerWebSettings` stores external resource URLs using ESP32 Preferences
(NVS):
- Namespace: `web-ui`
- `css_url`: stylesheet URL
- `js_url`: JavaScript URL
- Maximum URL length: 255 characters
- Accepted schemes: `http://` and `https://`

Default URLs:

```text
https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.css
https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.js
```

### 2.3 Communication layer

The services are separate:

| Service | Port | Responsibility |
|---|---:|---|
| HTTP (`WebServer`) | 80 | Settings, REST API, dashboard shell |
| WebSocket (`WebSocketsServer`) | 81 | Initial state and live notifications |

#### HTTP routes

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/` | Embedded settings page |
| `POST` | `/api/web-settings` | Validate and save CSS/JS URLs |
| `GET` | `/dashboard` | HTML shell with external assets |
| `GET` | `/api/health` | Health status |
| `GET` | `/api/system` | Device/system information |
| `GET` | `/api/system/reset` | External Software Reset settings |
| `PUT` | `/api/system/reset` | Enable or disable External Software Reset |
| `POST` | `/api/system/restart` | Schedule a software restart (HTTP 202) |
| `GET` | `/api/gpio` | List exposed pins and hardware metadata |
| `GET` | `/api/gpio/{pin}` | Read pin state and hardware metadata |
| `PUT` | `/api/gpio/{pin}/mode` | Configure pin mode |
| `PUT` | `/api/gpio/{pin}/value` | Set output value |

Mode request:

```json
{"mode":"OUTPUT"}
```

Supported modes: `INPUT`, `OUTPUT`, `INPUT_PULLUP`, `INPUT_PULLDOWN`.

Value request:

```json
{"value":"HIGH"}
```

Supported values: `HIGH` and `LOW`.

External Software Reset settings use:

```http
GET /api/system/reset
PUT /api/system/reset
Content-Type: application/json

{"enabled":false}
```

The reset response contains `success`, `enabled` and `gpio`. A restart is
scheduled with `POST /api/system/restart`; a successful request returns HTTP
`202 Accepted`, while a duplicate pending request returns `409 Conflict`.

Structured API errors use `success: false` and an `error` object containing
`code` and `message`. The legacy `/api/web-settings` endpoint intentionally
retains its `success` and `message` response shape for compatibility.

GPIO list entries include `gpio`, `mode`, `configured`, `value` and the
hardware metadata fields `label`, `flags`, `recommended`, `reserved`,
`function` and `restriction`. The single-pin endpoint returns the same
metadata. Unavailable values are represented by `null`; reserved GPIO9 is
reported with `value: null`.

Attempts to configure or write a reserved pin return HTTP `409 Conflict`:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_RESERVED",
    "message": "Reserved for the BOOT function. GPIO configuration is disabled."
  }
}
```

Other validation failures use appropriate HTTP error responses and codes,
including `GPIO_NOT_FOUND`, `GPIO_NOT_CONFIGURED` and `GPIO_MODE_CONFLICT`.

#### WebSocket protocol

Connect using:

```javascript
const ws = new WebSocket('ws://<device-ip>:81');

ws.onmessage = event => {
    const message = JSON.parse(event.data);
    console.log(message);
};
```

**`initial_state`** is sent individually after a client connects. Its `data`
object contains:
- `system`: device name, firmware version, uptime, Wi-Fi state and `reset` state (`enabled`, `gpio`).
- `gpio`: available pin count and the exposed pin list.

Each GPIO entry includes state fields (`gpio`, `mode`, `configured`,
`value`) and hardware metadata (`label`, `flags`, `recommended`, `reserved`,
`function`, `restriction`).

**`reset_changed`** is broadcast when External Software Reset is enabled or disabled. Its `data` object contains `enabled` and `gpio`. The firmware also broadcasts a `gpio_changed` event for that GPIO so clients receive updated reservation metadata.

**`gpio_changed`** is broadcast when the GPIO Manager reports a pin
configuration or value change. Its `data` object includes the changed pin's
state, hardware metadata and change indicators:

```json
{
  "event": "gpio_changed",
  "data": {
    "gpio": 10,
    "mode": "OUTPUT",
    "configured": true,
    "value": 1,
    "label": "GPIO10",
    "flags": 0,
    "recommended": true,
    "reserved": false,
    "function": "General-purpose GPIO",
    "restriction": "",
    "mode_changed": false,
    "value_changed": true
  }
}
```

`value` is `0` for LOW, `1` for HIGH, or `null` when unavailable. The two
change flags identify whether mode or value changed. Reserved pins report
`value: null`.

The GPIO callback uses a function pointer plus context pointer. This avoids
converting a capturing lambda to a plain function pointer and does not
require `std::function`.

Heartbeat configuration:
- Ping interval: `15000` ms.
- Pong timeout: `3000` ms.
- Disconnect after `2` failed checks.

WebSocket carries notifications, not commands. Clients continue to use REST
for GPIO configuration and output writes.

### 2.4 User interface layer

The embedded settings page is served by `GET /` and works independently of
the external frontend host. The dashboard shell is served by `GET /dashboard`
and loads the configured external CSS and JavaScript assets.

The frontend uses:
- REST for requested data and GPIO commands.
- WebSocket for initial state and real-time GPIO updates.
- `web/js/modules/gpio.js` to render GPIO cards and update them when
  `gpio_changed` events arrive.

GPIO cards use backend metadata to distinguish recommended pins, usable pins
with hardware warnings, and reserved pins. Reserved pins are displayed
without GPIO controls. Metadata labels and restriction messages are inserted
as text rather than interpreted as HTML.

## 3. Communication Flow

```text
Browser
  ├── HTTP :80
  │     ├── Settings page / save
  │     ├── Dashboard shell
  │     └── REST API ───────────────────┐
  │                                     ▼
  └── WebSocket :81              ESP32 communication services
        ├── initial_state                │
        └── gpio_changed ◄── callback    │
                                         ▼
                                   GPIO Manager
                                  ┌──────┴──────┐
                                  │             │
                              Pin metadata   ESP32-C3 GPIO
                              (Pins.h)       hardware
```

The GPIO Manager owns hardware operations. HTTP handlers validate requests
and call the manager. The WebSocket manager subscribes through the GPIO
callback and broadcasts notifications. Pin metadata is sourced from the
central board map rather than duplicated in communication handlers.

## 4. Implementation and Verification

Implemented:
- Wi-Fi connection and reconnection.
- HTTP server and REST API.
- Embedded settings page, NVS persistence and dashboard shell.
- WebSocket server on port 81 and heartbeat.
- Per-client `initial_state`.
- GPIO change callback and broadcast `gpio_changed`.
- GPIO input polling through `pollChanges()`.
- Central GPIO hardware metadata in `Pins.h`.
- Metadata in REST GPIO list and single-pin responses.
- Metadata in WebSocket `initial_state` and `gpio_changed`.
- GPIO9 reservation enforced by the GPIO manager and REST API.
- Dashboard indicators for recommended, restricted and reserved pins.

Verified by the user:
- Browser WebSocket connection.
- `initial_state` includes system, Wi-Fi and all 13 GPIO entries with
  hardware metadata.
- GPIO9 is reported as reserved with `value: null`.
- Attempting to configure GPIO9 returns HTTP `409 Conflict` and
  `GPIO_RESERVED`.
- Dashboard displays pin restrictions and recommendations.
- GPIO Dashboard controls continue to work for usable pins.

Still requiring hardware verification:
- Electrical behavior of GPIO input and output under real external loads.
- ADC measurements.
- PWM.
- I2C.
- SPI.
- INPUT_PULLUP and INPUT_PULLDOWN electrical behavior.

## 5. Security

REST and WebSocket currently have no authentication or authorization. Any
reachable client may issue GPIO commands or receive broadcast state updates.
Keep the controller on a trusted network until access control is implemented.

External JavaScript is trusted code and can call the controller API.
Configure only trusted sources. Do not commit credentials or API secrets.

## 6. Hardware Safety

- Validate GPIO numbers against the board pin map.
- Prevent conflicting peripheral assignments.
- Respect ESP32-C3 pin restrictions and metadata in `Pins.h`.
- GPIO logic is 3.3 V; never apply 5 V directly.
- GPIO9 is reserved for the BOOT function and is not available for ordinary
  GPIO configuration.
- Treat strapping, UART, JTAG and board-specific pins with care.

## 7. Development Principles

- Modular architecture and separation of hardware/communication logic.
- REST for commands and requested state.
- WebSocket for initial state and real-time notifications.
- Keep hardware operations inside GPIO/peripheral managers.
- Keep board pin metadata centralized in `Pins.h`.
- Verify hardware behavior before exposing new features.
