# ESP32-C3 Super Mini Controller

A modular Wi-Fi controller for the ESP32-C3 Super Mini. The firmware provides Wi-Fi connectivity and power management, an HTTP REST API, WebSocket notifications, hardware-aware GPIO management, ADC monitoring, External Software Reset, onboard LED testing, and configurable Deep Sleep.

- Firmware version: `0.1.2`
- HTTP server: port `80`
- WebSocket server: port `81`
- Framework: Arduino Core for ESP32
- Tested Arduino IDE board profile: `ESP32C3 Dev Module`
- Tested Arduino-ESP32 Core: `4.0.0`

## Features

### Connectivity and power management

- Wi-Fi station connection and automatic reconnection.
- Configurable Wi-Fi Modem Sleep, enabled by default and persisted in Preferences (NVS).
- Controlled Wi-Fi shutdown before Deep Sleep.
- Configurable Deep Sleep duration from 1 to 86400 seconds through REST API.
- Deep Sleep wake-up by timer or active-LOW button on the GPIO selected in External Reset settings (GPIO0 by default).
- Normal boot sequence after wake-up; Wi-Fi and network services initialize again.

### GPIO

- `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN` modes.
- Digital GPIO read and write operations.
- GPIO change callback and periodic input polling.
- Hardware metadata exposed through REST and WebSocket.
- Recommended, restricted and reserved pin identification.
- GPIO9 permanently reserved for the BOOT function.
- The configured External Reset GPIO is runtime-reserved while Reset is enabled and is used as the Deep Sleep wake-up input.
- GPIO10 available for ordinary GPIO use.

GPIO input polling is performed by `GpioManager.pollChanges()` from the main loop.

### ADC

- Dedicated `AdcManager` for analog input monitoring.
- GPIO1 (`ADC1_CH1`) — Potentiometer 1.
- GPIO3 (`ADC1_CH3`) — Potentiometer 2.
- 12-bit raw readings, 16 samples averaged per measurement.
- Measurement interval: 100 ms.
- Calibrated millivolt readings through `analogReadMilliVolts()`.
- ADC pins are runtime-reserved through `GpioManager`.
- REST endpoint: `GET /api/adc`.
- WebSocket event: `adc_changed`.
- ADC measurements are included in WebSocket `initial_state`.

GPIO1 and GPIO3 are reserved while ADC monitoring is active and cannot be controlled through the ordinary GPIO API.

### Dynamic Peripheral Management

Users can assign supported peripheral functions and device names to available GPIO pins. The firmware stores desired assignments in NVS and exposes runtime state through REST and WebSocket.

The target architecture separates responsibilities:

- `GpioManager` — authoritative GPIO capabilities, availability and resource ownership.
- `PeripheralManager` — validates assignments and coordinates peripheral lifecycle operations.
- `PeripheralConfigStore` — stores versioned desired configuration in Preferences (NVS).
- `PeripheralRegistry` — exposes runtime devices and their current status.
- Specialized managers (`AdcManager`, `PwmManager`, `I2cManager`, `SpiManager`) — execute hardware-specific operations.

The Dashboard presents assignment and runtime information together in each GPIO card; there is no separate Peripherals navigation tab. The generic `/api/peripherals` model remains available to REST and WebSocket clients. I²C and SPI will use bus-level resource models rather than treating each bus signal as an independent peripheral.

**Status:** owner-aware GPIO resources, versioned peripheral configuration, runtime registry/manager, dynamic ADC channels, generic REST endpoints, peripheral WebSocket notifications and the device-centric Dashboard migration are implemented. Browser/hardware acceptance of the migrated Dashboard remains to be completed. PWM/LEDC execution and single-channel hardware acceptance are complete for Arduino-ESP32 Core 4.0.0; independent multi-channel testing remains additional coverage. I²C/SPI support remains future work. See [`docs/peripheral-management.md`](docs/peripheral-management.md) for the architecture and current contract.

### External Software Reset (configurable GPIO)

External Software Reset is enabled by default and its state is stored in ESP32 Preferences (NVS).

- Default GPIO: `0` (stored in NVS namespace `external-reset`, key `gpio`).
- Active level: `LOW`
- Input mode while enabled: `INPUT_PULLUP`
- Debounce interval: `50 ms`
- A stable LOW signal requests `ESP.restart()`.
- The feature can be enabled or disabled through the REST API.
- While enabled, the configured GPIO is runtime-reserved by `PeripheralManager` as `EXTERNAL_RESET`.
- The GPIO can be changed through `PUT /api/system/reset`; the new pin is acquired and configured before the old pin is released. A conflict leaves the previous assignment intact.
- Existing devices without the `gpio` NVS key continue to use GPIO0.

Connect a momentary switch between the configured GPIO and GND. When the selected pin supports ESP32-C3 wake-up, it is also used by Deep Sleep. Do not apply 5 V to the pin.

### Deep Sleep

- Endpoint: `POST /api/system/deep-sleep`
- Duration: integer seconds, `1`–`86400`.
- Timer and active-LOW wake-up on the configured External Reset GPIO are enabled.
- The wake GPIO is validated before scheduling; Deep Sleep shares the Reset owner when Reset is enabled, or temporarily acquires the pin when it is otherwise free.
- HTTP response is sent before HTTP and Wi-Fi are shut down.
- Wake-up causes a normal boot; runtime state is initialized again and NVS settings are restored.

### Onboard LED test

- LED test uses GPIO8.
- The test blinks the pin four times.
- GPIO8 is temporarily reserved during the test.
- The manager does not take over a pin already configured or reserved.
- GPIO8 is returned to input/high-impedance mode after the test.

## GPIO hardware policy

| GPIO | Hardware function | Controller policy |
|---|---|---|
| GPIO0 | ADC1_CH0 / default External Software Reset / Deep Sleep wake-up | Runtime-reserved while assigned to enabled Reset; otherwise available subject to current ownership |
| GPIO1 | ADC1_CH1 / GPIO | Runtime-reserved while ADC is active |
| GPIO2 | ADC1_CH2 / strapping | Available with warning |
| GPIO3 | ADC1_CH3 / GPIO | Runtime-reserved while ADC is active |
| GPIO4 | ADC1_CH4 / JTAG | Available with warning |
| GPIO5 | ADC2_CH0 / JTAG | Available with warning |
| GPIO6 | JTAG | Available with warning |
| GPIO7 | JTAG | Available with warning |
| GPIO8 | Strapping / possible onboard LED | Available with warning; temporarily reserved during LED test |
| GPIO9 | BOOT button / strapping | Permanently reserved |
| GPIO10 | General-purpose GPIO | Available |
| GPIO20 | UART0 RX | Available with warning |
| GPIO21 | UART0 TX | Available with warning |

GPIO2 and GPIO8 are strapping pins. GPIO4–GPIO7 have JTAG-related functions. GPIO20 and GPIO21 are associated with UART0. GPIO12–GPIO17 are used by SPI flash; GPIO18–GPIO19 are used by USB Serial/JTAG and are not exposed by this board map.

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
| `PUT` | `/api/gpio/{pin}/value` | Set output to `HIGH` or `LOW` (legacy GPIO API) |
| `PUT` | `/api/gpio/{pin}/assignment` | Create or replace a peripheral assignment |
| `DELETE` | `/api/gpio/{pin}/assignment` | Remove a peripheral assignment |
| `GET` | `/api/peripherals` | List configured peripherals and runtime state |
| `GET` | `/api/peripherals/{id}` | Read one peripheral (`id` format: `gpio-N`) |
| `PUT` | `/api/peripherals/{id}/enabled` | Enable or disable a configured peripheral |
| `GET` | `/api/adc` | Read latest ADC measurements (legacy compatibility) |
| `GET` | `/api/system/reset` | Get External Software Reset state |
| `PUT` | `/api/system/reset` | Enable/disable External Software Reset and optionally change its GPIO |
| `GET` | `/api/system/wifi-sleep` | Get Wi-Fi Modem Sleep state |
| `PUT` | `/api/system/wifi-sleep` | Enable or disable Wi-Fi Modem Sleep |
| `POST` | `/api/system/led-test` | Start onboard LED test on GPIO8 |
| `POST` | `/api/system/restart` | Schedule a software restart |
| `POST` | `/api/system/deep-sleep` | Schedule Deep Sleep |
| `POST` | `/api/web-settings` | Save external CSS/JavaScript URLs |

### ADC API

Read the latest stored ADC measurements:

```http
GET /api/adc
```

Example response:

```json
{
  "success": true,
  "count": 2,
  "channels": [
    {"gpio": 1, "channel": 1, "name": "Potentiometer 1", "raw": 2137, "voltage_mv": 1599, "valid": true},
    {"gpio": 3, "channel": 3, "name": "Potentiometer 2", "raw": 1969, "voltage_mv": 1476, "valid": true}
  ]
}
```

The endpoint returns the latest values stored by `AdcManager`; it does not trigger additional conversions. Each channel contains `gpio`, `channel`, `name`, `raw`, `voltage_mv` and `valid`. The raw value is a 12-bit reading averaged across 16 samples. `voltage_mv` is the averaged calibrated millivolt reading.

If the ADC manager is unavailable, the endpoint returns HTTP `503` with error code `ADC_UNAVAILABLE`.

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

Get current state with `GET /api/system/reset`. Enable or disable with:

```http
PUT /api/system/reset
Content-Type: application/json

{"enabled":false}
```

The optional `gpio` field changes the Reset pin in the same request, for example `{"enabled":true,"gpio":10}`. The pin must be exposed and not hardware-reserved or owned by another component. The response includes the active `gpio`.

The settings are persisted in NVS namespace `external-reset`: `enabled` defaults to `true`, and `gpio` defaults to `0` for backward compatibility. GPIO runtime ownership and debounce polling are managed by `PeripheralManager`, not by the configuration manager.

### Wi-Fi Modem Sleep API

Get current state with `GET /api/system/wifi-sleep`. Update with:

```http
PUT /api/system/wifi-sleep
Content-Type: application/json

{"enabled":true}
```

The setting is stored in NVS under namespace `wifi-power`, key `sleep_enabled`. The default is `true`.

### Deep Sleep API

```http
POST /api/system/deep-sleep
Content-Type: application/json

{"duration_seconds":300}
```

A successful request returns HTTP `202 Accepted`. Accepted duration is 1–86400 seconds. Wake-up sources are the timer and the configured External Reset GPIO active LOW; the request is rejected if that pin is not wake-capable or is owned by another component. Deep Sleep restarts the chip through the normal boot sequence.

### Error responses

Most REST API errors use:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_RESERVED",
    "message": "GPIO is temporarily reserved by a system function."
  }
}
```

Attempts to configure or write a reserved GPIO return HTTP `409 Conflict`. The legacy `/api/web-settings` endpoint retains its `success` and `message` response format.

## WebSocket

The WebSocket server listens on port `81`.

```javascript
const ws = new WebSocket('ws://<device-ip>:81');

ws.onmessage = event => {
    const message = JSON.parse(event.data);
    console.log(message.event, message.data);
};
```

All messages use an `event` / `data` envelope.

### Events

- `initial_state` — sent to a client after connection. Its `data` contains `system`, `gpio`, `adc` and `peripherals`.
- `gpio_changed` — broadcast when a GPIO mode or value changes.
- `reset_changed` — broadcast when External Software Reset enabled state or GPIO assignment changes.
- `adc_changed` — broadcast when a channel's raw reading changes by at least 8 ADC counts from its last notified value.
- `peripheral_added` — broadcast after a new peripheral assignment is successfully persisted.
- `peripheral_removed` — broadcast after a peripheral assignment is successfully removed.
- `peripheral_changed` — broadcast after an existing assignment or its enabled state changes.
- `peripheral_value_changed` — broadcast when ADC telemetry becomes valid/invalid or changes by at least 8 raw counts.

`data.adc` in `initial_state` contains `count` and `channels`. Each channel contains `gpio`, `channel`, `name`, `raw`, `voltage_mv` and `valid`. The same channel fields are sent in `adc_changed`.

Each entry in `data.peripherals` and each peripheral event's `data` contains `id`, `gpio`, `assignment` and `runtime`. `assignment` contains `gpio`, `type`, `name`, `enabled` and `settings` (the settings object). `runtime` contains lifecycle `status`, nullable error fields, generic value fields and ADC telemetry fields. The legacy `adc` collection and `adc_changed` event remain available for compatibility.

WebSocket is used for state synchronization and notifications; commands and requested data use REST.

## Dashboard and frontend

Open `/` for settings and `/dashboard` for the dashboard shell. The ESP32 serves the shell but loads CSS and JavaScript from configured external URLs.

The frontend uses native JavaScript ES Modules without a build system. REST provides initial snapshots and configuration commands. WebSocket provides live GPIO, Reset and peripheral lifecycle/value updates. The GPIO view manages physical pin assignments and displays runtime values in the same cards, including the peripheral event monitor. Runtime write control for generic digital-output assignments is not yet exposed by the API. Upload updated files from `web/` to the configured static host, preserving the directory structure.

## Setup and development

1. Install Arduino IDE 2.x and the Arduino Core for ESP32.
2. Select the `ESP32C3 Dev Module` board profile.
3. Install the required libraries, including ArduinoJson and WebSocketsServer.
4. Open `firmware/arduino/ESP32-C3-Controller/ESP32-C3-Controller.ino`.
5. Create `secrets.h` from `secrets.example.h` and enter local Wi-Fi credentials. Do not commit real credentials.
6. Build and upload the firmware.
7. Open Serial Monitor at `115200` baud and note the controller IP address.
8. Open `http://<device-ip>/`, configure external CSS/JS URLs if needed, then open `/dashboard`.

The project uses 3.3 V logic. Never apply 5 V directly to ESP32-C3 GPIO or ADC pins.

## Documentation

- `docs/architecture.md` — firmware layers, REST contract, WebSocket protocol, managers and data flow.
- `docs/peripheral-management.md` — implemented peripheral configuration/API/WebSocket model, Dashboard behavior and remaining hardware acceptance.
- `docs/hardware.md` — board pinout, GPIO/ADC assignments, wiring and electrical safety.
- `docs/roadmap.md` — implementation and verification status.
- `docs/testing.md` — hardware test bench and recorded test status.

## Development status

Implemented:

- Wi-Fi connection, automatic reconnection and configurable Modem Sleep.
- HTTP server, REST API and embedded settings page.
- Dashboard shell and external frontend integration.
- WebSocket server, heartbeat, initial state and live GPIO/Reset/ADC/peripheral notifications.
- GPIO modes, digital read/write, callbacks and periodic input polling.
- Central GPIO hardware metadata and GPIO9 protection.
- External Software Reset settings in the dedicated `external-reset` NVS namespace, with GPIO ownership/runtime/debounce coordinated by `PeripheralManager`.
- GPIO8 onboard LED test with temporary pin reservation.
- Deep Sleep timer and active-LOW wake-up on the configured External Reset GPIO.
- Dynamic peripheral assignments with NVS persistence, owner-aware GPIO lifecycle and generic REST endpoints.
- Device-centric GPIO and Peripherals Dashboard views with WebSocket-driven lifecycle/value updates and an event monitor.
- ADC monitoring through dynamically registered channels, REST endpoint and WebSocket integration.
- PWM/LEDC execution for Arduino-ESP32 Core 4.0.0, including persistent frequency/resolution settings, REST duty writes and WebSocket runtime telemetry; single-channel hardware acceptance passed.
- Independent potentiometer operation and ADC operation while Wi-Fi is connected, verified on hardware.

Planned / not yet implemented:

- Independent simultaneous PWM multi-channel verification (single-channel hardware acceptance is complete).
- I²C and SPI bus-level resource management and device integration.

Still requiring additional verification or implementation:

- Browser/hardware acceptance of all four peripheral WebSocket events through the updated Dashboard.
- ADC voltage accuracy across the full input range.
- Electrical verification of GPIO input and pull-up/pull-down behavior with external circuits.
- Authentication and authorization.
- MQTT and Home Assistant integration.

## Security

The REST API and WebSocket server currently have no authentication or authorization. Use the controller only on a trusted network. The configured external JavaScript is trusted code and can issue requests to the controller. Only use external assets from trusted sources. Do not commit credentials, passwords or API secrets.
