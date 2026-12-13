# System Architecture

## 1. Overview

The ESP32-C3 is the device backend. It manages Wi-Fi, HTTP and WebSocket services, stores web settings and power/reset settings in Preferences (NVS), exposes system/GPIO functionality through REST, publishes real-time state notifications, and serves an embedded settings page plus a dashboard HTML shell.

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

GPIO0 is shared by two system functions:

- External Software Reset, enabled by default and persisted in NVS.
- Deep Sleep wake-up, active LOW.

When External Software Reset is enabled, GPIO0 is runtime-reserved and configured as `INPUT_PULLUP`. When Reset is disabled, GPIO0 is released for ordinary GPIO use. Before entering Deep Sleep, `ControllerDeepSleep` reserves GPIO0 regardless of the Reset setting and configures it for wake-up.

GPIO10 is not assigned to a system function and remains available for ordinary GPIO use.

The main `loop()` calls `gpioManager.pollChanges()`. Configured input pins are checked at the interval defined by `GPIO_UPDATE_INTERVAL_MS`; detected changes are sent through the registered callback and broadcast by WebSocket.

### 2.2 External Software Reset

`ControllerExternalReset` manages the GPIO0 reset input.

- GPIO: `0` (`EXTERNAL_RESET_GPIO`)
- NVS namespace: `external-reset`
- NVS key: `enabled`
- Default state: enabled (`true`)
- Active level: LOW
- Pin mode while enabled: `INPUT_PULLUP`
- Debounce interval: `50 ms`

When enabled, the manager reserves GPIO0 through `ControllerGpioManager`, configures the input pull-up and monitors the pin. A stable LOW state after debounce requests `ESP.restart()`. When disabled, GPIO0 is released and can be configured through the normal GPIO API, until Deep Sleep preparation reserves it.

Changing the setting updates the runtime reservation, persists the new value in NVS and invokes a callback. The WebSocket manager broadcasts `reset_changed` and a `gpio_changed` notification for GPIO0 so clients can refresh its metadata.

Connect a momentary switch between GPIO0 and GND to request a software restart. The same physical input is used as the Deep Sleep wake-up source.

### 2.3 Wi-Fi power management

`ControllerWiFiManager` configures Wi-Fi station mode, reconnection and Modem Sleep.

- NVS namespace: `wifi-power`
- NVS key: `sleep_enabled`
- Default: enabled (`true`)
- Runtime API: `WiFi.setSleep(sleepEnabled)`

Modem Sleep is a Wi-Fi power-save mode while the station remains connected. It is distinct from Deep Sleep.

Before Deep Sleep, `shutdownForDeepSleep()` disables auto-reconnect, disconnects Wi-Fi, and switches the Wi-Fi mode off. On wake-up, the chip performs a normal boot and the Wi-Fi manager initializes the station again.

### 2.4 Onboard LED test

`ControllerOnboardLed` manages a temporary GPIO8 test.

- GPIO: `8`
- Blink count: `4`
- Toggle interval: `250 ms`
- GPIO8 is reserved only for the duration of the test.

The manager refuses to start if GPIO8 is already configured, runtime-reserved or hardware-reserved. At completion, it returns GPIO8 to input/high-impedance mode and releases the runtime reservation.

GPIO8 is a strapping pin and may be connected to an onboard LED depending on board revision.

### 2.5 Deep Sleep manager

`ControllerDeepSleep` owns the Deep Sleep transition and wake-up configuration.

- Wake GPIO: GPIO0
- GPIO wake level: LOW
- Timer wake-up: enabled for the requested duration
- Minimum duration accepted by the manager: 1 second
- REST API duration range: 1–86400 seconds

The REST handler validates the request and schedules the transition. It responds with HTTP `202 Accepted`; after a short delay, the HTTP server is stopped, Wi-Fi is shut down, and the manager enters Deep Sleep.

Before entering sleep, the manager:

1. Checks that it is initialized and the duration is valid.
2. Reserves GPIO0 through `ControllerGpioManager`.
3. Configures GPIO0 as `INPUT_PULLUP`.
4. Checks that the wake-up button is not held LOW.
5. Configures timer wake-up.
6. Configures GPIO0 LOW wake-up.
7. Calls `esp_deep_sleep_start()`.

If GPIO0 is held LOW before sleep, the manager rejects the transition and reports the condition. This avoids immediately waking as soon as sleep starts.

Deep Sleep is not a pause/resume operation. Timer or GPIO wake-up restarts the chip through the normal boot sequence. Global variables and runtime manager state are initialized again; persistent settings are restored from NVS.

### 2.6 Settings layer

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

### 2.7 JSON handling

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
| `GET` | `/api/system/wifi-sleep` | Wi-Fi Modem Sleep state |
| `PUT` | `/api/system/wifi-sleep` | Enable or disable Wi-Fi Modem Sleep |
| `POST` | `/api/system/led-test` | Start GPIO8 LED test |
| `POST` | `/api/system/restart` | Schedule a software restart |
| `POST` | `/api/system/deep-sleep` | Schedule Deep Sleep |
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

Wi-Fi Modem Sleep request:

```json
{"enabled":true}
```

Deep Sleep request:

```json
{"duration_seconds":300}
```

`POST /api/system/restart`, `POST /api/system/led-test` and a valid `POST /api/system/deep-sleep` return HTTP `202 Accepted` when the requested operation is scheduled or started.

For Deep Sleep, the accepted duration is 1–86400 seconds. A duplicate or conflicting system transition is rejected with HTTP `409 Conflict`. The server waits briefly after sending the response, stops HTTP, disables Wi-Fi and calls the Deep Sleep manager.

### 3.2 REST response shapes

`GET /api/health`:

```json
{
  "status": "ok",
  "device": "ESP32-C3 Controller"
}
```

`GET /api/system` returns top-level `device`, `firmware_version`, `uptime_seconds`, `wifi`, `gpio` and `reset`. The `wifi` object contains `enabled`, `connected`, `ip`, `rssi_dbm` and `sleep_enabled`; `ip` and `rssi_dbm` are `null` while disconnected. The `gpio` object contains `available_count`. The `reset` object contains `enabled` and `gpio`.

`GET /api/system/wifi-sleep` returns the current `enabled` state. A successful `PUT` returns the updated state.

A successful Reset response contains `success`, `enabled` and `gpio`.

A successful Deep Sleep schedule response contains:

```json
{
  "success": true,
  "scheduled": true,
  "duration_seconds": 300,
  "wake_gpio": 0,
  "message": "Deep Sleep scheduled"
}
```

The exact message text is informational; clients should use HTTP status and response fields to determine whether scheduling succeeded.

`GET /api/gpio` returns `success`, `count` and `pins`. Each pin entry contains `gpio`, `mode`, `configured`, `value` and hardware metadata. `count` reflects the board pin count; the `pins` array contains the pin entries returned by the manager.

The GPIO metadata fields are:

- `label`
- `flags`
- `recommended`
- `reserved`
- `function`
- `restriction`

`value` is `0` for LOW, `1` for HIGH, or `null` when unavailable or not applicable. GPIO9 is always hardware-reserved. GPIO0 is runtime-reserved while External Software Reset is enabled and during Deep Sleep preparation.

Most API errors use:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_RESERVED",
    "message": "GPIO is temporarily reserved by a system function."
  }
}
```

The legacy `/api/web-settings` endpoint intentionally retains the `success` and `message` response format. The system-info unavailable path also retains a root-level `error` string. These endpoint-specific formats are preserved for compatibility.

Common API errors include `GPIO_RESERVED`, `GPIO_NOT_FOUND`, `GPIO_NOT_CONFIGURED`, `GPIO_MODE_CONFLICT`, `INVALID_GPIO`, `INVALID_JSON`, `INVALID_MODE` and `INVALID_VALUE`. Deep Sleep additionally validates duration and rejects a held GPIO0 wake button or another pending system transition.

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

#### `reset_changed`

Broadcast when External Software Reset is enabled or disabled. Its `data` object contains `enabled` and `gpio` (GPIO0). The firmware also sends `gpio_changed` for GPIO0 with updated reservation metadata.

When a pin is reserved, its reported `value` is `null`.

### 3.4 Heartbeat and browser reconnect

WebSocket server heartbeat:

- Ping interval: `15000` ms.
- Pong timeout: `3000` ms.
- Disconnect after `2` failed checks.

The browser WebSocket client reconnects with exponential backoff starting at 1 second and capped at 30 seconds.

WebSocket carries state and notifications, not commands. Clients use REST for GPIO configuration, output writes, Reset settings, Wi-Fi Sleep settings, LED test, restart and Deep Sleep requests.

During Deep Sleep entry, Wi-Fi is turned off. The active WebSocket connection therefore disconnects and clients can reconnect after the controller boots and reconnects to Wi-Fi.

## 4. User interface layer

The embedded settings page is served by `GET /` and works independently of the external frontend host. The dashboard shell is served by `GET /dashboard` and loads configured external CSS and JavaScript assets.

The frontend uses native JavaScript ES Modules:

- `web/js/api.js` centralizes REST requests, JSON parsing and HTTP error conversion.
- `web/js/websocket.js` connects, parses messages and reconnects.
- `web/js/app.js` coordinates refresh and WebSocket events.
- `web/js/modules/gpio.js` renders GPIO cards and applies live updates.
- `web/js/modules/system.js` renders system controls and updates dynamic system fields.

The Dashboard refreshes system information through REST every 5 seconds. The System panel is rendered once; subsequent refreshes update the dynamic values instead of replacing the panel's HTML. This preserves input values, focus and in-progress UI state, including the Deep Sleep duration field. GPIO and Reset changes are delivered through WebSocket. The frontend uses backend metadata to distinguish recommended, warning and reserved pins. Reserved pins are displayed without normal GPIO controls.

## 5. Communication flow

```text
Browser
  ├── HTTP :80
  │     ├── Settings page / save
  │     ├── Dashboard shell
  │     └── REST API ─────────────────────┐
  │                                       ▼
  └── WebSocket :81                ESP32 communication services
        ├── initial_state                  │
        ├── gpio_changed                   │
        └── reset_changed                  ▼
                                    System / GPIO managers
                         ┌──────────────┼───────────────┐
                         │              │               │
                    GPIO manager   Power managers   Reset manager
                         │              │               │
                    Pins.h map     Wi-Fi Sleep       GPIO0
                                   Deep Sleep       NVS state
                                   LED test
```

GPIO operations remain inside `ControllerGpioManager`. External Software Reset owns GPIO0 behavior through the manager's runtime reservation API. Deep Sleep temporarily reserves GPIO0 for wake-up. The onboard LED manager temporarily reserves GPIO8 during its test. HTTP handlers validate requests and invoke the managers. WebSocket subscribes to callbacks and broadcasts state changes. Board metadata remains centralized in `Pins.h`.

## 6. Implementation and verification status

Implemented:

- Wi-Fi connection and reconnection.
- Configurable Wi-Fi Modem Sleep with NVS persistence.
- HTTP server, REST API and embedded settings page.
- Dashboard shell and external frontend integration.
- WebSocket server, heartbeat, per-client initial state and live events.
- GPIO configuration, digital read/write, callbacks and periodic input polling.
- Central GPIO hardware metadata in `Pins.h`.
- Permanent GPIO9 BOOT reservation.
- GPIO0 External Software Reset, NVS persistence and runtime reservation.
- GPIO8 onboard LED test with temporary runtime reservation.
- Deep Sleep timer wake-up and GPIO0 LOW wake-up.
- Delayed network shutdown before Deep Sleep.
- Dashboard controls for Wi-Fi Sleep, LED test, Reset, restart and Deep Sleep.
- Dashboard refresh that preserves the Deep Sleep duration input.

Verified on the user's ESP32-C3 Super Mini:

- Wi-Fi Modem Sleep setting and reconnection behavior.
- Onboard LED test.
- External Software Reset on GPIO0.
- Deep Sleep timer wake-up (10-second test).
- Deep Sleep wake-up by pressing the GPIO0 button.
- Normal boot and Wi-Fi reconnection after both wake-up paths.
- GPIO0 held-button guard and Deep Sleep behavior with External Software Reset disabled (reported by user).
- Dashboard Deep Sleep duration input remains editable during periodic refresh.

Additional electrical testing is still recommended for external GPIO loads, input wiring and pull-up/pull-down behavior. ADC, PWM, I2C and SPI functionality is not yet implemented.

## 7. Security

REST and WebSocket currently have no authentication or authorization. Any reachable client may issue GPIO/system commands or receive broadcast state updates. Keep the controller on a trusted network until access control is implemented.

External JavaScript is trusted code and can call the controller API. Configure only trusted sources. Do not commit credentials or API secrets.

## 8. Hardware safety

- ESP32-C3 GPIO uses 3.3 V logic; never apply 5 V directly.
- Use appropriate level shifters or voltage dividers for external signals.
- Use suitable drivers for relays, motors and other high-current loads.
- Avoid external circuits that alter strapping pin levels during reset.
- GPIO9 is reserved for BOOT.
- GPIO0 is used by External Software Reset and Deep Sleep wake-up.
- GPIO8 is a strapping pin and may be connected to an onboard LED.
- Check `Pins.h` metadata before connecting external circuits.

## 9. Development principles

- Keep hardware operations inside the relevant manager modules.
- Keep board pin metadata centralized in `Pins.h`.
- Use shared JSON helpers for REST response construction and common GPIO metadata.
- Preserve endpoint-specific REST response contracts for compatibility.
- Use REST for commands and requested data; use WebSocket for initial state and live notifications.
- Verify electrical behavior before relying on a hardware feature.
