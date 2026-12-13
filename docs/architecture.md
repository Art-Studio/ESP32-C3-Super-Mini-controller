# System Architecture

## 1. Overview

The ESP32-C3 is the device backend. It manages Wi-Fi, HTTP and WebSocket services, stores web settings and External Software Reset state in Preferences (NVS), exposes system/GPIO functionality through REST, publishes real-time state notifications, and serves an embedded settings page plus a dashboard HTML shell.

The browser loads dashboard CSS and JavaScript from externally hosted URLs. The ESP32 does not fetch or store those frontend files.

The GPIO hardware map is centralized in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`. JSON response helpers and shared GPIO metadata generation are in `firmware/arduino/ESP32-C3-Controller/core/JsonHelpers.h`.

## 2. Architecture layers

### 2.1 Hardware and GPIO layer

`ControllerGpioManager` owns GPIO configuration, digital reads/writes, runtime reservation, state tracking, input polling and a change callback.

Supported modes:

- `INPUT`
- `OUTPUT`
- `INPUT_PULLUP`
- `INPUT_PULLDOWN`

GPIO9 is permanently reserved for the BOOT function. It remains in the exposed board map for metadata reporting but cannot be configured, read or written as an ordinary GPIO.

GPIO10 is dynamically reserved while External Software Reset is enabled. Disabling the feature releases the pin for normal GPIO use.

The main `loop()` calls `gpioManager.pollChanges()`. Configured input pins are checked at the interval defined by `GPIO_UPDATE_INTERVAL_MS`; detected changes are sent through the registered callback and broadcast by WebSocket.

### 2.2 External Software Reset

`ControllerExternalReset` manages the GPIO10 reset input.

- GPIO: `10` (`EXTERNAL_RESET_GPIO`)
- NVS namespace: `external-reset`
- NVS key: `enabled`
- Default state: enabled (`true`)
- Active level: LOW
- Pin mode while enabled: `INPUT_PULLUP`
- Debounce interval: `50 ms`

When enabled, the manager reserves GPIO10 through `ControllerGpioManager`, configures the input pull-up and monitors the pin. A stable LOW state after debounce requests `ESP.restart()`. When disabled, GPIO10 is released and can be configured through the normal GPIO API.

Changing the setting updates the runtime reservation, persists the new value in NVS and invokes a callback. The WebSocket manager broadcasts `reset_changed` and a `gpio_changed` notification for GPIO10 so clients can refresh its metadata.

### 2.3 Settings layer

`ControllerWebSettings` stores external resource URLs in Preferences (NVS):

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

### 2.4 JSON handling

`ControllerJson` in `core/JsonHelpers.h` provides shared helpers to:

- Serialize an ArduinoJson document and send it as an HTTP JSON response.
- Generate root-level errors where that legacy shape is required.
- Generate legacy `success` / `message` responses for `/api/web-settings`.
- Generate structured API errors with `success: false` and `error.code` / `error.message`.
- Append the common GPIO hardware metadata to a JSON object.

REST handlers use ArduinoJson for JSON response construction and request deserialization. WebSocket messages are also built with ArduinoJson. Both communication layers call the shared GPIO metadata helper so labels, flags, recommendations, reservation status, function and restriction text stay consistent.

REST and WebSocket intentionally have different top-level envelopes: REST endpoints return endpoint-specific objects, while WebSocket messages use `event` and `data`.

## 3. Communication layer

HTTP and WebSocket are separate services:

| Service | Port | Responsibility |
|---|---:|---|
| HTTP (`WebServer`) | 80 | Settings, REST API, dashboard shell |
| WebSocket (`WebSocketsServer`) | 81 | Initial state and live notifications |

### 3.1 HTTP routes

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/` | Embedded settings page |
| `POST` | `/api/web-settings` | Validate and save CSS/JS URLs |
| `GET` | `/dashboard` | HTML shell with external assets |
| `GET` | `/api/health` | Health status |
| `GET` | `/api/system` | Device and system information |
| `GET` | `/api/system/reset` | External Software Reset state |
| `PUT` | `/api/system/reset` | Enable or disable External Software Reset |
| `POST` | `/api/system/restart` | Schedule a software restart |
| `GET` | `/api/gpio` | List exposed pins and metadata |
| `GET` | `/api/gpio/{pin}` | Read pin state and metadata |
| `PUT` | `/api/gpio/{pin}/mode` | Configure pin mode |
| `PUT` | `/api/gpio/{pin}/value` | Set output value |

GPIO mode request:

```json
{"mode":"OUTPUT"}
```

Supported modes: `INPUT`, `OUTPUT`, `INPUT_PULLUP`, `INPUT_PULLDOWN`.

GPIO output request:

```json
{"value":"HIGH"}
```

Supported values: `HIGH` and `LOW`.

Reset settings request:

```json
{"enabled":false}
```

`GET /api/system/reset` and successful `PUT /api/system/reset` responses contain `success`, `enabled` and `gpio`.

`POST /api/system/restart` returns HTTP `202 Accepted` when a restart is scheduled. A duplicate request while a restart is pending returns HTTP `409 Conflict` with code `RESTART_PENDING`. The HTTP manager performs `ESP.restart()` after a short delay so the response can be sent.

### 3.2 REST response shapes

`GET /api/health`:

```json
{
  "status": "ok",
  "device": "ESP32-C3 Controller"
}
```

`GET /api/system` returns top-level `device`, `firmware_version`, `uptime_seconds`, `wifi`, `gpio` and `reset`. The `wifi` object contains `enabled`, `connected`, `ip` and `rssi_dbm`; `ip` and `rssi_dbm` are `null` while disconnected. The `gpio` object contains `available_count`. The `reset` object contains `enabled` and `gpio`.

`GET /api/gpio` returns `success`, `count` and `pins`. Each pin entry contains `gpio`, `mode`, `configured`, `value` and hardware metadata. `count` reflects the board pin count; the `pins` array contains the pin entries returned by the manager.

The GPIO metadata fields are:

- `label`
- `flags`
- `recommended`
- `reserved`
- `function`
- `restriction`

`value` is `0` for LOW, `1` for HIGH, or `null` when unavailable or not applicable. GPIO9 is always hardware-reserved. GPIO10 is runtime-reserved while External Software Reset is enabled.

Most API errors use:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_RESERVED",
    "message": "Reserved for the BOOT function. GPIO configuration is disabled."
  }
}
```

The legacy `/api/web-settings` endpoint intentionally retains the `success` and `message` response format. The system-info unavailable path also retains a root-level `error` string. These endpoint-specific formats are preserved for compatibility.

Common GPIO error codes include `GPIO_RESERVED`, `GPIO_NOT_FOUND`, `GPIO_NOT_CONFIGURED`, `GPIO_MODE_CONFLICT`, `INVALID_GPIO`, `INVALID_JSON`, `INVALID_MODE` and `INVALID_VALUE`.

### 3.3 WebSocket protocol

Connect using:

```javascript
const ws = new WebSocket('ws://<device-ip>:81');

ws.onmessage = event => {
    const message = JSON.parse(event.data);
    console.log(message.event, message.data);
};
```

All WebSocket messages use the envelope:

```json
{
  "event": "event_name",
  "data": {}
}
```

#### `initial_state`

Sent individually to a client after connection.

`data.system` contains:

- `device`
- `firmware_version`
- `uptime_seconds`
- `wifi`: `enabled`, `connected`, `ip`, `rssi_dbm`
- `reset`: `enabled`, `gpio`

`data.gpio` contains `available_count` and `pins`. Each pin includes state fields (`gpio`, `mode`, `configured`, `value`) and the shared hardware metadata fields.

#### `gpio_changed`

Broadcast when the GPIO manager reports a mode or value change. The `data` object contains:

- `gpio`, `mode`, `configured`, `value`
- GPIO metadata: `label`, `flags`, `recommended`, `reserved`, `function`, `restriction`
- `mode_changed`, `value_changed`

Example:

```json
{
  "event": "gpio_changed",
  "data": {
    "gpio": 10,
    "mode": "OUTPUT",
    "configured": true,
    "label": "GPIO10",
    "flags": 0,
    "recommended": true,
    "reserved": false,
    "function": "General-purpose GPIO",
    "restriction": "",
    "value": 1,
    "mode_changed": false,
    "value_changed": true
  }
}
```

#### `reset_changed`

Broadcast when External Software Reset is enabled or disabled. Its `data` object contains `enabled` and `gpio`. The firmware also sends `gpio_changed` for GPIO10 with updated reservation metadata.

When a pin is reserved, its reported `value` is `null`.

### 3.4 Heartbeat and browser reconnect

WebSocket server heartbeat:

- Ping interval: `15000` ms.
- Pong timeout: `3000` ms.
- Disconnect after `2` failed checks.

The browser WebSocket client reconnects with exponential backoff starting at 1 second and capped at 30 seconds.

WebSocket carries state and notifications, not commands. Clients use REST for GPIO configuration, output writes, Reset settings and restart requests.

## 4. User interface layer

The embedded settings page is served by `GET /` and works independently of the external frontend host. The dashboard shell is served by `GET /dashboard` and loads configured external CSS and JavaScript assets.

The frontend uses native JavaScript ES Modules:

- `web/js/api.js` centralizes REST requests, JSON parsing and HTTP error conversion.
- `web/js/websocket.js` connects, parses messages and reconnects.
- `web/js/app.js` handles `initial_state`, `gpio_changed` and `reset_changed`.
- `web/js/modules/gpio.js` renders GPIO cards and applies live updates.
- `web/js/modules/system.js` renders system/Reset status and restart controls.

The Dashboard refreshes system information through REST every 5 seconds. GPIO and Reset changes are delivered through WebSocket. The frontend uses backend metadata to distinguish recommended, warning and reserved pins. Reserved pins are displayed without normal GPIO controls.

## 5. Communication flow

```text
Browser
  ├── HTTP :80
  │     ├── Settings page / save
  │     ├── Dashboard shell
  │     └── REST API ───────────────────┐
  │                                     ▼
  └── WebSocket :81              ESP32 communication services
        ├── initial_state                │
        ├── gpio_changed                 │
        └── reset_changed                ▼
                                  GPIO / Reset managers
                                  ┌──────────┴──────────┐
                                  │                     │
                              Pin metadata         ESP32-C3 GPIO
                              (Pins.h)              hardware
```

GPIO operations remain inside `ControllerGpioManager`; External Software Reset owns its GPIO10 behavior through the same manager's runtime reservation API. HTTP handlers validate requests and invoke the managers. WebSocket subscribes to callbacks and broadcasts state changes. Board metadata remains centralized in `Pins.h`.

## 6. Implementation and verification status

Implemented:

- Wi-Fi connection and reconnection.
- HTTP server, REST API and embedded settings page.
- Dashboard shell and external frontend integration.
- WebSocket server, heartbeat, per-client initial state and live events.
- GPIO configuration, digital read/write, callbacks and periodic input polling.
- Central GPIO hardware metadata in `Pins.h`.
- Permanent GPIO9 BOOT reservation.
- GPIO10 External Software Reset, NVS persistence and runtime reservation.
- Shared JSON response/error helpers and GPIO metadata generation.
- Dashboard handling for GPIO and Reset WebSocket events.

Verified by the user:

- REST health, system, Reset and GPIO endpoints return the expected JSON and HTTP status codes.
- GPIO9 configuration is rejected with HTTP `409 Conflict` and `GPIO_RESERVED`.
- GPIO10 can be configured when External Software Reset is disabled and becomes reserved when enabled.
- Reset enable/disable operations work.
- Restart endpoint returns HTTP `202 Accepted` and device restart behavior has been confirmed.
- WebSocket initial state and GPIO/Reset events work in the Dashboard.

Additional electrical testing is still recommended for external GPIO loads, input wiring and pull-up/pull-down behavior. ADC, PWM, I2C and SPI functionality is not yet implemented.

## 7. Security

REST and WebSocket currently have no authentication or authorization. Any reachable client may issue GPIO commands or receive broadcast state updates. Keep the controller on a trusted network until access control is implemented.

External JavaScript is trusted code and can call the controller API. Configure only trusted sources. Do not commit credentials or API secrets.

## 8. Hardware safety

- ESP32-C3 GPIO uses 3.3 V logic; never apply 5 V directly.
- Use appropriate level shifters or voltage dividers for external signals.
- Use suitable drivers for relays, motors and other high-current loads.
- Avoid external circuits that alter strapping pin levels during reset.
- GPIO9 is reserved for BOOT.
- GPIO10 is reserved for External Software Reset while that feature is enabled.
- Check `Pins.h` metadata before connecting external circuits.

## 9. Development principles

- Keep hardware operations inside the relevant manager modules.
- Keep board pin metadata centralized in `Pins.h`.
- Use shared JSON helpers for REST response construction and common GPIO metadata.
- Preserve endpoint-specific REST response contracts for compatibility.
- Use REST for commands and requested data; use WebSocket for initial state and live notifications.
- Verify electrical behavior before relying on a hardware feature.
