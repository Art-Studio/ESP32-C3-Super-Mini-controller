# System Architecture

## 1. Overview

The ESP32-C3 is the device backend. It manages Wi-Fi, HTTP and WebSocket services, stores web settings and power/reset settings in Preferences (NVS), exposes system/GPIO/ADC functionality through REST, publishes real-time state notifications, and serves an embedded settings page plus a dashboard HTML shell.

The browser loads dashboard CSS and JavaScript from externally hosted URLs. The ESP32 does not fetch or store those frontend files.

The GPIO and ADC hardware map is centralized in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`. Shared JSON helpers are in `firmware/arduino/ESP32-C3-Controller/core/JsonHelpers.h`.

## 2. Architecture layers

### 2.1 Hardware and GPIO layer

`ControllerGpioManager` owns GPIO configuration, digital reads/writes, runtime reservation, state tracking, input polling and a change callback.

Supported modes: `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN`.

GPIO9 is permanently reserved for BOOT. GPIO0 is shared by External Software Reset and Deep Sleep wake-up. GPIO10 remains available for ordinary GPIO use.

The main `loop()` calls `gpioManager.pollChanges()`. Configured input pins are checked at the interval defined by `GPIO_UPDATE_INTERVAL_MS`; detected changes are sent through the registered callback and broadcast by WebSocket.

### 2.2 ADC manager

`ControllerAdcManager` manages analog input measurements independently from the GPIO manager.

The first implementation supports:

| GPIO | ADC Unit | ADC Channel | Name |
|---|---|---|---|
| GPIO1 | ADC1 | ADC1_CH1 | Potentiometer 1 |
| GPIO3 | ADC1 | ADC1_CH3 | Potentiometer 2 |

The manager:

- Validates GPIO-to-ADC mapping against `Pins.h`.
- Checks whether a pin is already runtime-reserved before attempting to reserve it.
- Reserves ADC pins through `ControllerGpioManager::reservePin()`.
- Prevents GPIO Manager from controlling pins used for analog input.
- Uses 12-bit ADC resolution and `ADC_11db` attenuation.
- Averages 16 samples per measurement.
- Updates measurements every 100 ms.
- Stores the latest raw and calibrated millivolt readings.
- Notifies subscribers when the raw reading changes by at least 8 counts from the last notified value.

ADC measurements are performed by `adcManager.loop()` from the main application loop. REST handlers read the latest stored measurements and do not trigger additional conversions.

The ADC manager does not change the behavior of GPIO, External Software Reset, Deep Sleep or onboard LED managers.

### 2.3 External Software Reset

`ControllerExternalReset` manages the GPIO0 reset input.

- GPIO: `0` (`EXTERNAL_RESET_GPIO`)
- NVS namespace: `external-reset`
- NVS key: `enabled`
- Default state: enabled (`true`)
- Active level: LOW
- Pin mode while enabled: `INPUT_PULLUP`
- Debounce interval: `50 ms`

When enabled, the manager reserves GPIO0 through `ControllerGpioManager`, configures the input pull-up and monitors the pin. A stable LOW state after debounce requests `ESP.restart()`. When disabled, GPIO0 is released until Deep Sleep preparation reserves it.

Changing the setting updates runtime reservation, persists the value in NVS and invokes a callback. WebSocket broadcasts `reset_changed` and updated GPIO0 metadata.

### 2.4 Wi-Fi power management

`ControllerWiFiManager` configures Wi-Fi station mode, reconnection and Modem Sleep.

- NVS namespace: `wifi-power`
- NVS key: `sleep_enabled`
- Default: enabled (`true`)
- Runtime API: `WiFi.setSleep(sleepEnabled)`

Modem Sleep is distinct from Deep Sleep. Before Deep Sleep, Wi-Fi auto-reconnect is disabled, the station disconnects and Wi-Fi mode is switched off.

### 2.5 Onboard LED test

`ControllerOnboardLed` manages a temporary GPIO8 test.

- GPIO: `8`
- Blink count: `4`
- Toggle interval: `250 ms`
- GPIO8 is reserved only for the duration of the test.

The manager refuses to start if GPIO8 is configured or reserved. At completion, it returns GPIO8 to input/high-impedance mode and releases the reservation.

### 2.6 Deep Sleep manager

`ControllerDeepSleep` owns the Deep Sleep transition and wake-up configuration.

- Wake GPIO: GPIO0
- GPIO wake level: LOW
- Timer wake-up: requested duration
- REST API duration range: 1–86400 seconds

The REST handler validates and schedules the transition, returning HTTP `202 Accepted`. The server then stops HTTP, shuts down Wi-Fi and enters Deep Sleep. GPIO0 is reserved and configured as `INPUT_PULLUP`; a held-LOW button prevents sleep entry. Timer or GPIO wake-up restarts the chip through the normal boot sequence.

### 2.7 Settings layer

`ControllerWebSettings` stores external resource URLs in Preferences (NVS):

- Namespace: `web-ui`
- `css_url`: stylesheet URL
- `js_url`: JavaScript URL
- Maximum URL length: 255 characters
- Accepted schemes: `http://` and `https://`

### 2.8 JSON handling

`ControllerJson` in `core/JsonHelpers.h` provides shared helpers to serialize HTTP JSON responses, generate structured and legacy errors, append GPIO metadata and append ADC channel state.

REST handlers use ArduinoJson for response construction and request deserialization. WebSocket messages are also built with ArduinoJson.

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
| `GET` | `/dashboard` | Dashboard shell |
| `GET` | `/api/health` | Health status |
| `GET` | `/api/system` | Device and system information |
| `GET` | `/api/system/reset` | External Software Reset state |
| `PUT` | `/api/system/reset` | Enable or disable External Software Reset |
| `GET` | `/api/system/wifi-sleep` | Wi-Fi Modem Sleep state |
| `PUT` | `/api/system/wifi-sleep` | Enable or disable Wi-Fi Modem Sleep |
| `POST` | `/api/system/led-test` | Start GPIO8 LED test |
| `POST` | `/api/system/restart` | Schedule software restart |
| `POST` | `/api/system/deep-sleep` | Schedule Deep Sleep |
| `GET` | `/api/gpio` | List exposed pins and metadata |
| `GET` | `/api/gpio/{pin}` | Read pin state and metadata |
| `PUT` | `/api/gpio/{pin}/mode` | Configure pin mode |
| `PUT` | `/api/gpio/{pin}/value` | Set output value |
| `GET` | `/api/adc` | Read latest ADC measurements |

GPIO mode request: `{"mode":"OUTPUT"}`. Supported modes are `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN`. GPIO output request: `{"value":"HIGH"}`. Supported values are `HIGH` and `LOW`.

### 3.2 REST response shapes

`GET /api/adc` returns `success`, `count` and `channels`. Each channel contains:

- `gpio`
- `channel`
- `name`
- `raw`
- `voltage_mv`
- `valid`

The endpoint returns the latest state stored by `AdcManager`; it does not initiate conversions. If the manager is unavailable, it returns HTTP `503` with error code `ADC_UNAVAILABLE`.

`GET /api/gpio` returns `success`, `count` and `pins`. Pin entries contain state fields and hardware metadata. GPIO1 and GPIO3 report runtime reservation while ADC is active, and normal GPIO operations are rejected for those pins.

Most API errors use the structure:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_RESERVED",
    "message": "GPIO is temporarily reserved by a system function."
  }
}
```

The legacy `/api/web-settings` endpoint retains its `success` / `message` response format.

### 3.3 WebSocket protocol

All WebSocket messages use the envelope:

```json
{
  "event": "event_name",
  "data": {}
}
```

#### `initial_state`

Sent individually after a client connects.

- `data.system`: device, firmware version, uptime, Wi-Fi and Reset state.
- `data.gpio`: `available_count` and `pins`.
- `data.adc`: `count` and `channels`.

Each ADC channel contains `gpio`, `channel`, `name`, `raw`, `voltage_mv` and `valid`.

#### `gpio_changed`

Broadcast when the GPIO manager reports a mode or value change. The data includes GPIO state, metadata and `mode_changed` / `value_changed` flags.

#### `reset_changed`

Broadcast when External Software Reset is enabled or disabled. The data contains `enabled` and `gpio`. The firmware also sends `gpio_changed` for GPIO0 with updated reservation metadata.

#### `adc_changed`

Broadcast when an ADC channel raw reading changes by at least 8 counts from its last notified value. The data contains `gpio`, `channel`, `name`, `raw`, `voltage_mv` and `valid`.

WebSocket heartbeat uses a 15-second ping interval, a 3-second pong timeout and disconnects after two consecutive failures. The browser client reconnects with increasing delay up to 30 seconds.

WebSocket carries state and notifications, not commands. Clients use REST for GPIO configuration and system commands.

## 4. User interface layer

The embedded settings page is served by `GET /`; the dashboard shell is served by `GET /dashboard` and loads configured external CSS and JavaScript assets.

The frontend uses native JavaScript ES Modules. ADC backend support is implemented; Dashboard ADC presentation remains a separate frontend task.

## 5. Communication flow

```text
Browser
  ├── HTTP :80
  │     └── REST API ─────────────────────┐
  └── WebSocket :81                       ▼
        ├── initial_state          ESP32 communication services
        ├── gpio_changed                    │
        ├── reset_changed                   ▼
        └── adc_changed          System / GPIO / ADC managers
                                  ┌──────────┼───────────┐
                                  │          │           │
                             GPIO manager  Power      ADC manager
                                  │       managers     GPIO1 / GPIO3
                               Pins.h      Reset       ADC1
                                           Sleep
                                           LED
```

GPIO operations remain inside `ControllerGpioManager`. ADC operations remain inside `ControllerAdcManager`, which reserves its pins through the GPIO manager. HTTP handlers invoke managers or return stored state. WebSocket subscribes to callbacks and broadcasts updates. Board metadata remains centralized in `Pins.h`.

## 6. Implementation and verification status

Implemented:

- Wi-Fi connection and reconnection, configurable Modem Sleep.
- HTTP server, REST API and embedded settings page.
- Dashboard shell and external frontend integration.
- WebSocket server, heartbeat, per-client initial state and live events.
- GPIO configuration, digital read/write, callbacks and periodic input polling.
- Central GPIO metadata and GPIO9 BOOT reservation.
- GPIO0 External Software Reset and runtime reservation.
- GPIO8 onboard LED test with temporary reservation.
- Deep Sleep timer wake-up and GPIO0 LOW wake-up.
- ADC monitoring on GPIO1 and GPIO3.
- ADC pin reservation, REST endpoint and WebSocket integration.

Verified on the user's ESP32-C3 Super Mini:

- Wi-Fi Modem Sleep and reconnection.
- Onboard LED test and External Software Reset.
- Deep Sleep timer and GPIO0 button wake-up.
- ADC readings respond independently to both potentiometers.
- ADC operates while Wi-Fi is connected.
- REST and WebSocket ADC integration passed the user's tests.

ADC voltage accuracy across the full input range remains to be verified. Additional electrical testing is recommended for external GPIO loads, input wiring and pull-up/pull-down behavior.

## 7. Security

REST and WebSocket currently have no authentication or authorization. Keep the controller on a trusted network until access control is implemented. Only configure trusted external JavaScript sources.

## 8. Hardware safety

- ESP32-C3 GPIO uses 3.3 V logic; never apply 5 V directly.
- Use suitable level shifters or voltage dividers for external signals.
- Use appropriate drivers for relays, motors and other high-current loads.
- Avoid external circuits that alter strapping pin levels during reset.
- GPIO9 is reserved for BOOT; GPIO0 is used by Reset and Deep Sleep; GPIO8 is a strapping pin and may connect to an onboard LED.
- Check `Pins.h` metadata before connecting external circuits.

## 9. Development principles

- Keep hardware operations inside the relevant manager modules.
- Keep board pin metadata centralized in `Pins.h`.
- Use shared JSON helpers for REST and WebSocket data.
- Preserve endpoint-specific REST response contracts.
- Use REST for commands and requested data; use WebSocket for initial state and live notifications.
- Verify electrical behavior before relying on a hardware feature.
