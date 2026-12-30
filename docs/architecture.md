# System Architecture

## 1. Overview

The ESP32-C3 is the device backend. It manages Wi-Fi, HTTP and WebSocket services, system functions, GPIO resources and peripheral devices. Preferences (NVS) stores persistent settings and the user-defined GPIO/peripheral configuration.

The browser loads dashboard CSS and JavaScript from externally hosted URLs. The ESP32 serves the settings page and dashboard HTML shell; it does not fetch or store those frontend assets.

The board pin map and hardware restrictions are centralized in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`. Shared JSON helpers are in `firmware/arduino/ESP32-C3-Controller/core/JsonHelpers.h`.

The firmware uses **Dynamic Peripheral Management** for GPIO assignments, ADC and PWM. The generic lifecycle, registry, REST/WebSocket contracts and Dashboard are implemented. I²C/SPI bus management remains planned.

## 2. Architecture principles

1. `GpioManager` is the single source of truth for physical GPIO availability, logical assignment and runtime ownership.
2. `PeripheralManager` is the central dispatcher and lifecycle coordinator for user-configured peripheral devices.
3. Specialized managers (`AdcManager`, `PwmManager`, `I2cManager`, `SpiManager`) execute hardware operations. They do not own user configuration or persist it.
4. Desired configuration and actual runtime state are separate.
5. System functions (Reset, Deep Sleep preparation, onboard LED test, USB/UART and boot-critical hardware) must participate in the same resource-conflict model.
6. REST is used for commands and requested data. WebSocket is used for initial state and live notifications.
7. Hardware restrictions are not the same as reservations: a strapping/JTAG/UART warning does not automatically make a pin unavailable.

## 3. Target architecture

```text
                         Dashboard
                             |
                       HTTP / WebSocket
                             |
                    WebServer / WebSocket
                             |
                    PeripheralManager
                     /       |       \
                    /        |        \
             AdcManager  PwmManager  I2cManager ... SpiManager
                    \        |        /
                     \       |       /
                       GpioManager
                    /       |       \
             GPIO state  Ownership  Validation
                       |
                PeripheralConfigStore
                       |
                  Preferences (NVS)

System managers (Reset, Deep Sleep, LED test) request/release
GPIO resources through GpioManager using explicit owner identities.
```

### 3.1 GpioManager

`GpioManager` remains the authority for the physical pins exposed by the selected board. It is responsible for:

- Board pin lookup and hardware capability metadata.
- Permanent hardware reservations, including BOOT on GPIO9.
- User assignment records and their validation.
- Runtime ownership and safe acquire/release operations.
- GPIO mode, digital read/write and input change tracking where applicable.
- Preventing two managers or system functions from owning the same pin.
- Reporting availability, restrictions, assignment and owner information.

A peripheral manager must never bypass `GpioManager` to claim a pin. Existing `reservePin()` / `releasePin()` behavior must be evolved carefully: release must verify the owner, so one manager cannot release another manager's resource.

### 3.2 PeripheralManager

`PeripheralManager` is the single entry point for user peripheral lifecycle operations:

- Apply a complete configuration or a configuration change.
- Validate the requested assignment with `GpioManager`.
- Stop the previous runtime instance when replacing/removing a device.
- Acquire resources for the new instance.
- Start the appropriate specialized manager.
- Update the runtime registry and publish lifecycle events.
- Roll back to the previous runtime configuration when possible.
- Report a clear error state if rollback or startup fails.

It coordinates specialized managers; it does not implement ADC/PWM/I²C/SPI electrical operations itself.

### 3.3 Specialized managers

Specialized managers are executors:

| Manager | Responsibility |
|---|---|
| `AdcManager` | ADC channel setup, sampling, filtering and measurement state |
| `PwmManager` | LEDC channel setup, frequency, resolution and duty cycle (Arduino-ESP32 Core 4.0.0 pin-based API) |
| `I2cManager` | I²C bus setup, SDA/SCL ownership and device operations |
| `SpiManager` | SPI bus setup, signal ownership and device operations |

They receive validated assignments from `PeripheralManager`, acquire resources through `GpioManager` (or a coordinated bus resource for grouped interfaces), expose runtime state and stop cleanly when asked.

### 3.4 Configuration store and runtime registry

`PeripheralConfigStore` is responsible for reading/writing versioned configuration in Preferences (NVS). It does not start hardware.

`PeripheralRegistry` represents devices that are currently known to the runtime system and their states. It is not a second configuration source. The persisted desired configuration remains authoritative after reboot.

## 4. GPIO and hardware policy

- GPIO9 is permanently reserved for BOOT.
- External Software Reset defaults to GPIO0 but persists its selected GPIO in the separate `external-reset` namespace (`enabled` and `gpio`).
- `ExternalResetManager` owns only Reset configuration persistence and the restart action. `PeripheralManager` owns the selected GPIO, configures `INPUT_PULLUP`, polls/debounces it, and releases it when disabled or reassigned.
- While Reset is enabled, its selected GPIO is unavailable to user peripherals. Reassignment acquires/configures the new pin before persistence and releases the previous pin only after the new configuration is committed.
- Deep Sleep uses the configured Reset GPIO as its active-LOW wake pin. It shares the Reset owner when active; otherwise it temporarily acquires a free pin. The wake pin is checked for ESP32-C3 wake capability before the sleep transition.
- GPIO8 may be temporarily acquired by the onboard LED test.
- GPIO2 is a strapping pin; GPIO4–GPIO7 have JTAG functions; GPIO20–GPIO21 have UART0 functions. These are hardware warnings/capabilities, not blanket software reservations.
- GPIO11 is not exposed by this board configuration. GPIO12–GPIO17 are used for flash; GPIO18–GPIO19 are used by USB Serial/JTAG.
- Actual exposed pins and capabilities must always come from `Pins.h`, not from a hard-coded list in the Dashboard.

A hardware warning should be exposed to the user before assignment. The firmware may reject assignments that conflict with an active system function or an unsupported peripheral capability.

## 5. Configuration model

The target model separates a GPIO assignment from a peripheral runtime instance.

Example desired configuration:

```json
{
  "version": 1,
  "pins": [
    { "gpio": 1, "type": "ADC", "name": "Potentiometer 1", "enabled": true, "settings": {} },
    { "gpio": 2, "type": "PWM", "name": "LED Dimmer", "enabled": true,
      "settings": { "frequency": 5000, "resolution": 12 } },
    { "gpio": 10, "type": "OUTPUT", "name": "Relay 1", "enabled": true, "settings": {} }
  ]
}
```

The example is illustrative. I²C and SPI require grouped bus configuration because each bus uses multiple signals and may serve multiple devices. They must not be modelled as unrelated independent peripherals on each pin.

`type: NONE` (or removal of the assignment) means the user assignment is cleared. `enabled: false` retains the desired configuration but does not start the device.

## 6. Runtime state

Desired configuration and runtime state must not be conflated.

Example runtime state:

```json
{
  "id": "gpio-1",
  "gpio": 1,
  "type": "ADC",
  "name": "Potentiometer 1",
  "status": "running",
  "data": {
    "raw": 2048,
    "voltage_mv": 1650,
    "valid": true
  }
}
```

Recommended lifecycle states:

- `stopped` — configured but not running or disabled.
- `starting` — resources are being acquired and hardware is initialized.
- `running` — device is operating normally.
- `stopping` — device is being shut down.
- `error` — startup, operation or shutdown failed; an error code/message is available.

If startup fails, keep the desired configuration for diagnosis and retry policy, but report the runtime device as `error`. Do not report a device as running merely because its configuration was saved.

## 7. Lifecycle and transactional updates

All user assignment changes must pass through `PeripheralManager`.

Target sequence:

1. Validate the request and hardware capability.
2. Check system reservations and conflicts.
3. Snapshot the previous desired and runtime state.
4. Stop the old device and release its resources using owner-checked operations.
5. Start the new device and acquire its resources.
6. Persist the new desired configuration.
7. Update the runtime registry.
8. Publish REST response and WebSocket lifecycle/state notifications.

If startup fails, restore the previous runtime configuration when possible. If restoration also fails, leave the pin safely unclaimed, preserve an explicit error state and return a failure response. The implementation must define persistence ordering so a power loss cannot silently produce a configuration/runtime mismatch. NVS writes should be minimized and configuration updates should be atomic at the document/record level where practical.

Removing an assignment stops the device, releases resources and removes the user configuration. Disabling a device stops it but retains its desired configuration.

## 8. Current implementation status

The current firmware includes:

- `ControllerGpioManager` with owner-aware GPIO acquisition/release and owner identity checks.
- `ControllerPeripheralConfigStore` with versioned Preferences (NVS) persistence.
- `ControllerPeripheralRegistry` and `ControllerPeripheralManager` for desired assignments, runtime lifecycle and rollback-aware configuration operations.
- Dynamic ADC channel registration through `PeripheralManager`; the legacy default assignments on GPIO1 and GPIO3 are seeded only on a clean NVS.
- Generic REST routes for GPIO assignment and peripheral registry operations, while preserving legacy GPIO and ADC routes.
- `WebSocketManager` subscriptions to GPIO, ADC, Reset and PeripheralManager callbacks.
- WebSocket `initial_state` data containing `system`, `gpio`, `adc` and `peripherals`, plus peripheral lifecycle/value notifications.

`OUTPUT_OPEN_DRAIN` is implemented as a GpioManager mode and a PeripheralManager assignment. LOW sinks the line; HIGH releases it (high impedance), so a 3.3 V external pull-up is required for a stable HIGH. PWM uses the Core 4.0.0 pin-based LEDC API through `PwmManager`, with runtime ownership, settings persistence, duty control and WebSocket telemetry. I²C/SPI bus management remain future work. The Dashboard now consumes the generic GPIO assignment and Peripherals models; its browser/hardware acceptance is tracked separately. Existing Reset, Deep Sleep, GPIO and ADC behavior must remain operational.

## 9. Target startup sequence

```text
Boot
  |
Initialize board metadata and GpioManager
  |
Initialize system resource owners / system managers
  |
Load and validate versioned peripheral configuration from NVS
  |
Initialize PeripheralManager and specialized managers
  |
Restore enabled peripheral assignments
  |
Start HTTP and WebSocket services
  |
Main loop: manager loops + network service loops
```

Reset configuration is loaded before user assignments are restored, and `PeripheralManager` acquires its selected GPIO before restoring user peripherals. This prevents an enabled Reset pin from being assigned to a user peripheral. Web services should expose the final startup state, including peripherals that failed to start.

## 10. Target Dashboard model

The UI separates physical pin configuration from connected devices:

- **GPIO**: all exposed pins, hardware warnings, availability, current assignment and assignment editor.
- **Peripherals**: configured/active devices, type, name, GPIO or bus, runtime status and device-specific live values.

Example Peripherals card:

```text
Potentiometer 1
  Type: ADC
  GPIO: 1
  Status: Running
  Raw: 2048
  Voltage: 1650 mV
```

The GPIO-card Dashboard must be data-driven from the registry/API. Adding PWM, I²C or SPI devices should not require redesigning the shared card structure; type-specific runtime details belong inside the relevant GPIO card. The separate Peripherals navigation tab has been removed.

## 11. Communication layer

HTTP server: port 80. WebSocket server: port 81.

Current REST and WebSocket contracts are implemented. The Dashboard uses REST for initial snapshots and commands, and WebSocket for live lifecycle/value updates. PWM software execution is implemented; hardware acceptance remains open. I²C and SPI executors remain future work.

Implemented WebSocket events include:

- `peripheral_added`
- `peripheral_removed`
- `peripheral_changed`
- `peripheral_value_changed`
- `gpio_changed` for physical pin availability/metadata changes

WebSocket carries notifications, not commands. Clients use REST for configuration changes.

## 12. Development and safety principles

- Keep hardware operations inside specialized managers.
- Keep board pin metadata centralized in `Pins.h`.
- Route all resource ownership through `GpioManager`.
- Route all user peripheral lifecycle operations through `PeripheralManager`.
- Keep desired configuration separate from runtime state.
- Keep NVS access in the configuration store and system-specific stores; avoid duplicate configuration authorities.
- Preserve current REST compatibility while migrating clients.
- Validate all assignments against board capabilities and active system resources.
- Never apply 5 V directly to ESP32-C3 GPIO or ADC pins.
- Use suitable drivers for relays, motors and other high-current loads.
- Keep the controller on a trusted network until authentication and authorization are implemented.
