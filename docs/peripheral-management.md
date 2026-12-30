# Peripheral Management Specification

**Status:** Backend implementation and the merged GPIO-card Dashboard are in place: versioned NVS config, runtime registry/manager, dynamic ADC migration, REST API, WebSocket peripheral notifications and type-specific live values inside GPIO cards. There is no separate Peripherals navigation tab. Browser/hardware acceptance of all four peripheral events remains open. Open-drain GPIO runtime is implemented. PWM/LEDC execution is implemented for Arduino-ESP32 Core 4.0.0; hardware acceptance is pending. I²C/SPI bus management remains future work.
**Target platform:** ESP32-C3 Super Mini, Arduino-ESP32.
**Configuration storage:** ESP32 Preferences API (NVS).

## 1. Purpose

Replace fixed peripheral-to-GPIO assignments with user-configurable assignments. The user chooses the function and name of each available GPIO. `GpioManager` owns the GPIO configuration and resource state. `PeripheralManager` dispatches assignments to specialized managers and coordinates their lifecycle.

The Peripherals section of the Dashboard represents devices, not a second GPIO list.

## 2. Responsibilities and authority

| Component | Owns / decides | Must not do |
|---|---|---|
| GpioManager | Board pin metadata, user assignment validation, physical pin state, runtime ownership | Implement ADC/PWM/I²C/SPI device behavior |
| PeripheralManager | Apply/update/remove operations, manager dispatch, lifecycle, rollback, registry coordination | Bypass GpioManager or persist hardware-specific state itself |
| PeripheralConfigStore | Versioned NVS serialization and migration | Start or stop hardware |
| PeripheralRegistry | Runtime device records and status | Become a second persistent configuration source |
| AdcManager | ADC setup, sampling and measurement values | Hard-code user GPIO assignments or save user configuration |
| PwmManager | PWM/LEDC setup and output control using Arduino-ESP32 Core 4.0.0 | Claim GPIO outside GpioManager |
| I2cManager | I²C bus lifecycle and device operations | Treat SDA/SCL as unrelated standalone devices |
| SpiManager | SPI bus lifecycle and device operations | Claim pins outside the resource model |
| System managers | Request system-owned resources (Reset, Deep Sleep, LED test) | Silently override active user assignments |

## 3. GPIO assignment model

A basic single-pin assignment contains:

| Field | Type | Meaning |
|---|---|---|
| `gpio` | unsigned integer | Physical GPIO number |
| `type` | enum/string | `INPUT`, `OUTPUT`, `OUTPUT_OPEN_DRAIN`, `ADC`, `PWM`, etc. |
| `name` | string | User-visible device name |
| `enabled` | boolean | Whether the assignment should be started |
| `settings` | object | Type-specific configuration |

Example:

```json
{
  "gpio": 1,
  "type": "ADC",
  "name": "Potentiometer 1",
  "enabled": true,
  "settings": {}
}
```

PWM configuration, REST duty semantics and hardware acceptance are specified in [`pwm.md`](pwm.md).

Initial supported assignment types:

- `INPUT`
- `OUTPUT`
- `OUTPUT_OPEN_DRAIN`
- `INPUT_PULLUP`
- `INPUT_PULLDOWN`
- `ADC`
- `PWM`

I²C and SPI are planned but require bus-level models. A bus configuration should identify a bus instance and its signal GPIOs (for example SDA/SCL or MOSI/MISO/SCLK/CS). A bus may host multiple device records. Do not implement I²C/SPI by assigning each signal as an independent user peripheral.

`NONE` means no user assignment. An unassigned exposed GPIO is available unless a hardware/system reservation or active runtime owner prevents it.

## External Reset integration (Phase 3.1–3.2)

External Software Reset is a system function, not a user peripheral, and is never stored in `devices-cfg`.

- `ExternalResetManager` stores `enabled` and `gpio` in the existing `external-reset` NVS namespace. `enabled` defaults to `true`; `gpio` defaults to `0`, preserving existing installations that do not have the new key.
- `PeripheralManager` is the sole runtime owner of the selected Reset GPIO. It acquires the pin as `GpioOwner::EXTERNAL_RESET`, configures `INPUT_PULLUP`, polls it with the 50 ms debounce interval, and calls the Reset manager's restart action after a stable LOW.
- Reassignment validates the exposed/non-reserved pin, acquires and configures the new pin first, persists the new settings, and then releases the previous pin. If acquisition or persistence fails, the previous assignment remains active.
- Disabling Reset persists the disabled state and releases its GPIO. The saved GPIO selection remains available for the next enable operation and as the Deep Sleep wake-pin selection.
- Deep Sleep uses the configured Reset GPIO, validates that it is a supported ESP32-C3 wake-up pin, and shares the Reset owner when Reset is enabled. If Reset is disabled, Deep Sleep may temporarily acquire the pin only when it is otherwise free.
- REST compatibility is preserved: `GET /api/system/reset` still returns `enabled` and `gpio`; `PUT` accepts the existing `enabled` property and an optional `gpio` property.

## 4. Hardware and system reservations

- GPIO9 is permanently reserved for BOOT.
- The configured External Reset GPIO defaults to GPIO0. It is runtime-reserved while Reset is enabled; when Reset is disabled, it may be assigned to a user peripheral unless another system transition owns it. Deep Sleep uses this configured GPIO as its wake source.
- GPIO8 can be temporarily owned by the onboard LED test.
- GPIO2 is a strapping pin; GPIO4–GPIO7 have JTAG functions; GPIO20–GPIO21 have UART0 functions. These should be exposed as hardware warnings/capabilities, not automatically treated as permanent reservations.
- The authoritative exposed pin list and capabilities come from `Pins.h`.
- Pins not exposed by the selected board configuration must be rejected even if a client submits their GPIO number.

System ownership must use explicit owner identity. `releasePin(gpio)` without an owner check is not sufficient for the target architecture.

## 5. Runtime ownership

The current boolean `runtimeReserved[]` model is insufficient for multiple independent managers. The target resource model records at least:

- GPIO number
- owner kind / manager identity
- owner instance or peripheral ID where applicable
- current hardware mode
- reservation scope (permanent, user assignment, temporary system use)
- optional diagnostic reason

Acquisition must fail if another owner holds the pin. Release must fail if the caller is not the current owner. A manager must release only resources it successfully acquired.

The logical user assignment and runtime ownership are related but distinct. A configured ADC pin can have an ADC user assignment while the ADC manager owns it at runtime. A temporary system function may prevent a user assignment from starting.

## 6. Device lifecycle contract

The central manager needs operations equivalent to:

```cpp
bool begin();
bool applyAssignment(const PeripheralConfig& config);
bool removeAssignment(uint8_t gpio);
bool setEnabled(uint8_t gpio, bool enabled);
void loop();
bool getDeviceState(const char* id, PeripheralState& state) const;
```

This is a conceptual contract, not final source code. Exact types and method signatures should be finalized against the repository's C++ conventions and ArduinoJson version before implementation.

Lifecycle states:

- `stopped`
- `starting`
- `running`
- `stopping`
- `error`

Each runtime record should include stable identity, type, display name, GPIO or bus reference, status, and optional error code/message and device-specific data.

### Apply/change sequence

1. Validate request shape, type, name and settings.
2. Validate that GPIOs exist, are exposed and support the requested peripheral.
3. Check permanent restrictions and system/runtime ownership.
4. Capture previous configuration and runtime state.
5. Stop the previous device if it exists.
6. Release its resources with owner verification.
7. Acquire required resources for the new assignment.
8. Initialize the specialized manager.
9. Persist desired configuration.
10. Update registry and publish state notifications.

Persistence ordering must be made power-loss safe. Prefer validating and preparing the new runtime first, then committing the versioned desired configuration and publishing the new state. If commit fails, stop the new runtime and restore the previous runtime when possible. If startup or rollback fails, report `error` and leave resources in a safe state.

### Removal

Removal stops the runtime instance, releases resources, removes the desired assignment and updates the registry. It must be idempotent where practical.

### Disable

Disabling stops the device and releases runtime resources but retains the desired configuration with `enabled: false`.

### Startup restore

At boot, load and validate the desired configuration, initialize system resource owners, then restore enabled user assignments. Invalid or conflicting entries must not prevent unrelated devices from starting. Report per-device errors.

## 7. NVS persistence

Use the ESP32 Preferences API. Proposed namespace:

`devices-cfg`

Proposed keys:

- `version` — schema version.
- `config` — serialized configuration document, or a documented chunked representation if the chosen Preferences value-size limit requires it.

The initial schema version is `1`. Configuration must include only desired user assignments and their settings, not volatile readings or runtime status.

Requirements:

- Validate all loaded data before applying it.
- Handle missing, malformed and unsupported versions safely.
- Provide migration hooks for future schema versions.
- Avoid writing NVS on every ADC/PWM value update.
- Commit configuration changes only after validation.
- Define a recovery/default behavior for corrupt data; never invent active assignments from malformed input.
- Keep system settings such as External Reset in their existing namespaces unless a deliberate migration is designed.

The serialized JSON shown in this document is illustrative. The final storage encoding must respect Preferences/NVS size limits and ArduinoJson memory constraints.

## 8. Peripheral examples

### ADC

Desired assignment:

```json
{ "gpio": 1, "type": "ADC", "name": "Potentiometer 1", "enabled": true, "settings": {} }
```

Runtime data:

```json
{
  "id": "gpio-1",
  "type": "ADC",
  "gpio": 1,
  "name": "Potentiometer 1",
  "status": "running",
  "data": { "raw": 2048, "voltage_mv": 1650, "valid": true }
}
```

ADC sampling remains in `AdcManager`. The manager must support dynamically registered channels rather than a fixed `CHANNEL_COUNT = 2` and hard-coded GPIO1/GPIO3 table.

### Open-drain output

`OUTPUT_OPEN_DRAIN` is a GPIO peripheral mode. LOW actively pulls the line
toward GND; HIGH releases the output transistor and leaves the line
high-impedance. HIGH does not source 3.3 V. A suitable external pull-up to
3.3 V is required for a stable HIGH level. Never connect an ESP32-C3 GPIO
directly to 5 V.

The mode uses the normal `PERIPHERAL` GPIO owner, NVS assignment model and
`PUT /api/peripherals/gpio-{gpio}/value` endpoint. The initial runtime command
state is HIGH (released), rather than a read of the potentially floating line.
The Dashboard exposes **PULL LOW** and **RELEASE (HIGH)** controls.

### PWM

A PWM assignment contains settings such as frequency, resolution and duty cycle. The implementation must validate ESP32-C3 LEDC resource availability and avoid channel/timer conflicts. The user-facing device appears in Peripherals.

### I²C and SPI

These are bus resources, not just pin modes. The configuration model must represent bus identity, signal mapping, bus settings and attached device addresses/chip-selects. Validate the complete bus assignment before acquiring any of its pins.

## 9. REST API target

Implemented REST contract (the legacy GPIO and ADC routes remain available for compatibility):

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/api/gpio` | List exposed pins, capabilities, assignments and availability |
| `GET` | `/api/gpio/{pin}` | Read one pin and its assignment |
| `PUT` | `/api/gpio/{pin}/assignment` | Create or replace a user assignment |
| `DELETE` | `/api/gpio/{pin}/assignment` | Remove user assignment |
| `GET` | `/api/peripherals` | List runtime peripheral devices |
| `GET` | `/api/peripherals/{id}` | Read one device and its state |
| `PUT` | `/api/peripherals/{id}/enabled` | Enable/disable a configured device |

A successful configuration response should include the accepted desired assignment and actual runtime status. A saved assignment whose hardware startup failed must return a clear failure/status representation; it must not be presented as running.

Use structured errors with stable codes, for example:

- `GPIO_NOT_FOUND`
- `GPIO_NOT_EXPOSED`
- `GPIO_HARDWARE_WARNING`
- `GPIO_RESERVED`
- `GPIO_OWNED`
- `PERIPHERAL_UNSUPPORTED`
- `PERIPHERAL_CONFIG_INVALID`
- `PERIPHERAL_START_FAILED`
- `PERIPHERAL_STOP_FAILED`
- `NVS_SAVE_FAILED`

Legacy routes are retained during the Dashboard migration; the generic assignment editor uses the routes listed above.

## 10. WebSocket target

Keep the current `{ "event": "...", "data": {} }` envelope.

Proposed events:

| Event | Meaning |
|---|---|
| `peripheral_added` | A runtime device was created |
| `peripheral_removed` | A runtime device was removed |
| `peripheral_changed` | Assignment or lifecycle state changed |
| `peripheral_value_changed` | Live device data changed |
| `gpio_changed` | GPIO availability, ownership or metadata changed |

Implemented in Phase 5.2: `initial_state.data` contains a `peripherals` collection in addition to the legacy `gpio` and `adc` data. Each entry contains the stable `id`, `gpio`, desired `assignment` and current `runtime` snapshot. Assignment settings are exposed as a JSON object, matching the REST assignment model.

The manager publishes `peripheral_added`, `peripheral_removed`, `peripheral_changed` and `peripheral_value_changed` only after successful configuration persistence. ADC value notifications are thresholded at 8 raw counts (and also report validity transitions); the internal runtime snapshot is still refreshed on every ADC sample. The existing `adc_changed` event and `initial_state.data.adc` remain unchanged for compatibility.

WebSocket is notification-only. Configuration commands remain REST operations. PWM currently reports an executor-unavailable runtime error; it does not produce live PWM values.

## 11. Dashboard behavior

### GPIO page

Display exposed physical GPIOs, hardware warnings, system reservations, runtime owner, current assignment and controls for changing/removing assignments.

### GPIO cards (current Dashboard)

The Dashboard has one GPIO view. Each physical GPIO card contains its assignment editor and, when assigned, the corresponding runtime values and controls. The separate Peripherals navigation tab is removed. The `/api/peripherals` endpoint and WebSocket peripheral event contract remain available for the frontend's data model and compatibility.

Example:

```text
Potentiometer 1
  Type: ADC
  GPIO: 1
  Status: Running
  Raw: 2048
  Voltage: 1650 mV
```

Implemented: the list is populated from `/api/peripherals` and `initial_state.data.peripherals`, then updated by WebSocket events. The UI includes enable/disable controls and a WebSocket event monitor with counters and recent event details for `peripheral_added`, `peripheral_removed`, `peripheral_changed` and `peripheral_value_changed`. GPIO assignment editing and removal use the existing REST assignment endpoints. New peripheral types should register their own data renderer without changing the common registry model. The current generic API does not yet expose runtime write control for a `DIGITAL_OUTPUT` assignment; the Dashboard therefore reports the configured output without presenting a non-functional HIGH/LOW control. PWM remains unavailable until its executor is implemented.

## 12. Implementation phases

1. **Resource model:** owner-aware GPIO acquire/release, capabilities and assignment types. Preserve existing behavior.
2. **Persistence:** versioned `PeripheralConfigStore`, validation and safe startup loading.
3. **Dispatcher:** `PeripheralManager`, runtime registry and lifecycle/rollback.
4. **ADC migration:** replace fixed GPIO1/GPIO3 channels with dynamic ADC assignments; preserve existing measurements and notifications.
5. **API and WebSocket:** generic assignment and peripheral endpoints/events; retain compatibility during frontend migration.
6. **Dashboard:** merge assignment configuration and peripheral runtime presentation into the corresponding GPIO cards; no separate Peripherals navigation tab.
7. **PWM:** implement Core 4.0.0 LEDC executor, REST duty control, runtime telemetry and GPIO-card controls; complete hardware acceptance.
8. **I²C/SPI:** add bus-level configuration, ownership and device discovery/management.
9. **Security and resilience:** authentication/authorization, corrupted NVS tests, power-loss and conflict tests.

## 13. Acceptance criteria

- No specialized manager can claim or release a GPIO behind GpioManager's back.
- Two owners cannot acquire the same GPIO.
- GPIO9 remains unavailable to user assignments.
- GPIO0 cannot be assigned while External Reset or a system sleep transition owns it.
- A GPIO assignment survives normal reboot.
- Invalid/corrupt configuration cannot crash startup or block unrelated peripherals.
- Changing ADC to OUTPUT stops ADC and releases its resources before GPIO output starts.
- Removing/disabling a peripheral stops it and releases runtime ownership.
- Failed startup is visible as an error, never as a running device.
- Existing Reset, Deep Sleep, GPIO and ADC behavior remains functional during migration.
- Dashboard GPIO cards combine physical pin assignment controls with the corresponding peripheral runtime state; no separate Peripherals navigation tab is present.


## GPIO Dashboard UI — Phase 1

The dashboard presents GPIO assignment and peripheral runtime information in a
single GPIO view. The separate Peripherals navigation tab is removed; the
existing `/api/gpio` and `/api/peripherals` endpoints and WebSocket event
contract remain in use.

Changing the peripheral type, device name, or enabled checkbox is a local
form edit only. No assignment API request is sent until **Attach** (new
assignment) or **Save** (existing assignment) is submitted. The form shows a
type-specific preview while editing. **Detach** remains an explicit,
confirmation-protected operation.

This phase intentionally exposes only the peripheral types currently accepted
by the firmware assignment API: `INPUT`, `OUTPUT`, `INPUT_PULLUP`,
`INPUT_PULLDOWN`, `OUTPUT_OPEN_DRAIN`, `ADC`, and `PWM`. Bus-level
modes must not be offered until the firmware API and runtime support them.

The browser warns before leaving with unsaved form edits. Runtime values are
shown inside the corresponding GPIO card when the peripheral snapshot provides
them. This UI phase does not add output-value controls or change firmware
ownership/runtime behavior.


## ESP32-C3 stack safety for assignment updates

`PeripheralConfig` contains a fixed array sized for every exposed board pin. It is
therefore a multi-kilobyte object and must not be copied into nested HTTP-handler
stack frames. `ControllerPeripheralManager` keeps candidate and rollback snapshots
as manager-owned scratch members and reuses them for apply, remove and enable
operations. Validation of an update skips the GPIO being replaced without creating
a temporary filtered configuration. This avoids exhausting the Arduino `loopTask`
stack while handling `PUT /api/gpio/{gpio}/assignment`.

## GPIO Dashboard Runtime — Phase 2

The GPIO cards now render the runtime state for the supported digital and
analog assignments. ADC cards show raw and millivolt readings. INPUT,
INPUT_PULLUP and INPUT_PULLDOWN cards show the live HIGH/LOW state. OUTPUT cards expose LOW/HIGH controls, while `OUTPUT_OPEN_DRAIN` cards
expose PULL LOW / RELEASE (HIGH) controls, only while the assignment is enabled
and its runtime state is `running`.

Digital output commands use `PUT /api/peripherals/gpio-{gpio}/value` with
`{ "value": true|false }`. The PeripheralManager performs the write through
`GpioManager::writePinOwned` using the exact `PERIPHERAL` owner and per-GPIO
owner ID. The legacy unowned GPIO write API is not used.

For open-drain outputs, the runtime value represents the commanded output state:
LOW means sinking and HIGH means released; it is not a measurement of the bus voltage.

Digital input state is sampled by PeripheralManager through
`GpioManager::readPinOwned` at a 50 ms interval. Value-change notifications
are published only when the state changes. ADC sampling and telemetry remain
owned by AdcManager and are mirrored into the same card runtime model.
