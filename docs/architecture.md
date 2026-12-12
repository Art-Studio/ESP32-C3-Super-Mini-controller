# System Architecture

## 1. Overview

The ESP32-C3 acts as the device backend. It manages Wi-Fi, HTTP and WebSocket services, stores web settings in NVS, exposes system/GPIO functionality through REST, publishes real-time state notifications, and serves an embedded settings page plus a dashboard HTML shell.

The browser loads dashboard CSS and JavaScript from externally hosted URLs. The ESP32 does not fetch or store those frontend files.

## 2. Architecture Layers

### 2.1 Hardware layer

`ControllerGpioManager` owns GPIO configuration, digital reads/writes, state tracking and a change callback.

Supported modes:
- `INPUT`
- `OUTPUT`
- `INPUT_PULLUP`
- `INPUT_PULLDOWN`

GPIO10 has been tested in OUTPUT (`HIGH`/`LOW`) and INPUT modes. Pull-up and pull-down electrical behavior still requires hardware testing.

**Polling limitation:** `pollChanges()` exists in `GpioManager`, but the current main `loop()` does not call it. Physical input transitions are therefore not yet confirmed to generate WebSocket events. REST-triggered changes have been verified.

### 2.2 Settings layer

`ControllerWebSettings` stores external resource URLs using ESP32 Preferences (NVS):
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
| `GET` | `/api/gpio` | List exposed pins |
| `GET` | `/api/gpio/{pin}` | Read configured pin |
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

GPIO list entries contain `gpio`, `mode`, `configured` and `value`. Unavailable values are represented by `null`.

#### WebSocket protocol

Connect using:

```javascript
const ws = new WebSocket('ws://<device-ip>:81');
ws.onmessage = event => {
    const message = JSON.parse(event.data);
    console.log(message);
};
```

**`initial_state`** is sent individually after a client connects. Its `data` object contains:
- `system`: device, firmware version, uptime and Wi-Fi state.
- `gpio`: available pin count and the exposed pin list.

**`gpio_changed`** is broadcast to connected clients when the GPIO Manager reports a pin configuration/value change:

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

`value` is `0` for LOW, `1` for HIGH, or `null` when unavailable. The two flags identify whether mode or value changed.

The GPIO callback uses a function pointer plus context pointer. This avoids converting a capturing lambda to a plain function pointer and does not require `std::function`.

Heartbeat configuration:
- Ping interval: `15000` ms.
- Pong timeout: `3000` ms.
- Disconnect after `2` failed checks.

WebSocket carries notifications, not commands. Clients continue to use REST for GPIO reads and writes.

### 2.4 User interface layer

The embedded settings page is served by `GET /` and works independently of the external frontend host. The dashboard shell is served by `GET /dashboard`, loads configured external assets, and uses REST for commands/data. It can use WebSocket for real-time updates.

The frontend WebSocket integration is not yet complete.

## 3. Communication flow

```text
Browser
  ├── HTTP :80
  │     ├── Settings page / save
  │     ├── Dashboard shell
  │     └── REST API ───────────────┐
  │                                 ▼
  └── WebSocket :81          ESP32 communication services
        ├── initial_state           │
        └── gpio_changed ◄── callback
                                   │
                              GPIO Manager
                                   │
                              ESP32-C3 GPIO
```

The GPIO Manager owns hardware operations. HTTP handlers validate requests and call the manager. The WebSocket manager subscribes through the GPIO callback and broadcasts notifications.

## 4. Implementation and verification

Implemented:
- Wi-Fi connection/reconnection.
- HTTP server and REST API.
- Embedded settings page, NVS persistence and dashboard shell.
- WebSocket server on port 81 and heartbeat.
- Per-client `initial_state`.
- GPIO change callback and broadcast `gpio_changed`.
- GPIO10 REST output switching and input reading.

Verified by the user:
- Browser WebSocket connection.
- Initial state containing system, Wi-Fi and GPIO information.
- GPIO10 switched LOW and HIGH through REST.
- Matching `gpio_changed` events with correct `value`, `mode_changed` and `value_changed`.

Not yet verified:
- Physical input transitions through `pollChanges()`; the main loop currently does not call it.
- Electrical behavior of INPUT_PULLUP and INPUT_PULLDOWN.
- Dashboard frontend WebSocket integration.

## 5. Security

REST and WebSocket currently have no authentication or authorization. Any reachable client may issue GPIO commands or receive broadcast state updates. Keep the controller on a trusted network until access control is implemented.

External JavaScript is trusted code and can call the controller API. Configure only trusted sources. Do not commit credentials or API secrets.

## 6. Hardware safety

- Validate GPIO numbers against the board pin map.
- Prevent conflicting peripheral assignments.
- Respect ESP32-C3 pin restrictions.
- GPIO logic is 3.3 V; never apply 5 V directly.
- Treat strapping, UART, JTAG and board-specific pins with care.

## 7. Development principles

- Modular architecture and separation of hardware/communication logic.
- REST for commands and requested state.
- WebSocket for real-time notifications.
- Keep hardware operations inside GPIO/peripheral managers.
- Verify hardware behavior before exposing new features.
