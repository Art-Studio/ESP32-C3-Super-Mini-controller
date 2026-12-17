# System Architecture

## 1. Overview

The ESP32-C3 is the device backend. It manages Wi-Fi, HTTP and WebSocket services, system functions, GPIO resources and peripheral devices. Preferences (NVS) stores persistent settings and the user-defined GPIO/peripheral configuration.

The browser loads dashboard CSS and JavaScript from externally hosted URLs. The ESP32 serves the settings page and dashboard HTML shell; it does not fetch or store those frontend assets.

The board pin map and hardware restrictions are centralized in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`. Shared JSON helpers are in `firmware/arduino/ESP32-C3-Controller/core/JsonHelpers.h`.

The firmware is moving from fixed peripheral assignments to **Dynamic Peripheral Management**. This is an approved target architecture, not yet an implemented feature. The current code still contains the fixed ADC assignment described in Section 8.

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
| `PwmManager` | LEDC channel setup, frequency, resolution and duty cycle |
| `I2cManager` | I²C bus setup, SDA/SCL ownership and device operations |
| `SpiManager` | SPI bus setup, signal ownership and device operations |

They receive validated assignments from `PeripheralManager`, acquire resources through `GpioManager` (or a coordinated bus resource for grouped interfaces), expose runtime state and stop cleanly when asked.

### 3.4 Configuration store and runtime registry

`PeripheralConfigStore` is responsible for reading/writing versioned configuration in Preferences (NVS). It does not start hardware.

`PeripheralRegistry` represents devices that are currently known to the runtime system and their states. It is not a second configuration source. The persisted desired configuration remains authoritative after reboot.

## 4. GPIO and hardware policy

- GPIO9 is permanently reserved for BOOT.
- GPIO0 is used by External Software Reset and Deep Sleep wake-up according to system configuration.
- RESET is enabled by default in the current firmware. While enabled, GPIO0 is unavailable to user peripherals. When disabled and not required by a sleep transition, it may be assigned to a user peripheral.
- Deep Sleep preparation may temporarily acquire GPIO0 as a system resource.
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

## 8. Current implementation status (baseline)

The following describes the code currently in the repository and must not be mistaken for the target design:

- `ControllerGpioManager` manages digital GPIO state, polling, callbacks and a boolean runtime reservation array.
- `ControllerAdcManager` statically assigns GPIO1 / ADC1_CH1 to Potentiometer 1 and GPIO3 / ADC1_CH3 to Potentiometer 2.
- ADC reserves both pins through `ControllerGpioManager::reservePin()`, samples at 100 ms intervals, averages 16 samples and reports raw and millivolt readings.
- `ControllerExternalReset` reserves GPIO0 while enabled and persists its enabled state in the `external-reset` Preferences namespace.
- `ControllerDeepSleep` uses GPIO0 for LOW-level wake-up and reserves it during sleep preparation.
- The onboard LED test temporarily reserves GPIO8.
- `WebServerManager` directly receives GPIO and ADC manager references. `WebSocketManager` subscribes separately to GPIO, ADC and Reset callbacks.
- Existing REST routes include `/api/gpio`, `/api/gpio/{pin}`, `/api/gpio/{pin}/mode`, `/api/gpio/{pin}/value` and `/api/adc`.
- Existing WebSocket events include `initial_state`, `gpio_changed`, `reset_changed` and `adc_changed`.

These current interfaces will be migrated in stages. Existing tested Reset, Deep Sleep, GPIO and ADC behavior must remain operational during the transition.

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

The exact ordering of Reset and Deep Sleep initialization must ensure GPIO0 cannot be assigned to a user peripheral while a system function owns it. Web services should expose the final startup state, including peripherals that failed to start.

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

The Peripherals page must be data-driven from the registry/API. Adding PWM, I²C or SPI devices should not require redesigning the page's core device list.

## 11. Communication layer

HTTP server: port 80. WebSocket server: port 81.

Current REST and WebSocket contracts are documented as implemented in the repository. The following are target additions and are not yet implemented:

- Read complete GPIO assignment configuration.
- Create/update/delete a GPIO assignment through `PeripheralManager`.
- Read the peripheral registry.
- Publish peripheral lifecycle and value changes.

Target WebSocket event names (subject to final API implementation):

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
