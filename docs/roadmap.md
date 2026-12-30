# Development Roadmap

This roadmap reflects the current repository implementation, the hardware verification reported for the ESP32-C3 Super Mini Controller, and the approved target architecture for Dynamic Peripheral Management. A checked item means implemented; hardware-specific items are checked only when verified on the board. Future architecture items remain unchecked until implemented and tested.


## Phase 3 — Peripheral runtime expansion (current implementation track)

- [x] 3.1 Separate External Reset NVS configuration (`external-reset`) from GPIO runtime ownership.
- [x] 3.2 Integrate External Reset GPIO acquisition, `INPUT_PULLUP`, 50 ms debounce polling, reassignment rollback and release into `PeripheralManager`.
- [x] Preserve the legacy defaults (`enabled=true`, GPIO0) for devices without the new `gpio` NVS key.
- [x] Make Deep Sleep use and validate the configured External Reset GPIO as its active-LOW wake source.
- [ ] Verify Reset enable/disable, GPIO reassignment, conflict rollback, NVS restore and Deep Sleep on hardware.
- [x] 3.3 Implement `OUTPUT_OPEN_DRAIN` GPIO mode, assignment persistence, owner-aware runtime writes, REST control and Dashboard controls.
- [ ] 3.3 Verify open-drain electrical behavior, release state, persistence and regression behavior on hardware.
- [x] 3.4 Implement and accept PWM runtime on hardware (Arduino-ESP32 Core 4.0.0); see `phase-3.4-pwm-acceptance.md`.
- [x] 3.5 Define generic I²C / SPI / UART1 resource models, ownership, REST/WebSocket contract and Core 4.0.0 constraints; see `phase-3.5-bus-resource-models.md` and `phase-3.5-core-4.0.0-verification.md`.

## Phase 1 — Project foundation and connectivity

- [x] Initialize Arduino project.
- [x] Configure ESP32-C3 Arduino Core.
- [x] Configure Wi-Fi connection and reconnection.
- [ ] Initialize LittleFS (not currently required by the external-asset dashboard architecture).
- [x] Start HTTP web server.
- [x] Implement system information endpoint (`GET /api/system`).
- [x] Implement health endpoint (`GET /api/health`).

## Phase 2 — GPIO control and hardware metadata

- [x] Implement GPIO Manager.
- [x] Support `INPUT` and `OUTPUT` modes.
- [x] Implement `INPUT_PULLUP` and `INPUT_PULLDOWN` modes (electrical verification remains open).
- [x] Implement digital GPIO read/write methods.
- [x] Implement GPIO REST API and pin list/single-pin endpoints.
- [x] Implement GPIO mode and output value endpoints.
- [x] Validate API requests and error responses.
- [x] Implement centralized GPIO hardware metadata.
- [x] Reserve GPIO9 for the BOOT function.
- [x] Implement runtime GPIO reservation and release.
- [ ] Implement owner-aware GPIO acquisition and release.
- [ ] Implement dynamic user assignment model and capability validation.
- [ ] Verify all GPIO electrical behavior with external circuits.

## Phase 3 — Web settings and Dashboard

- [x] Implement Web Settings Manager.
- [x] Store external CSS and JavaScript URLs in Preferences (NVS).
- [x] Provide default CSS and JavaScript URLs.
- [x] Validate configured resource URLs.
- [x] Implement embedded settings page at `GET /`.
- [x] Implement settings save endpoint (`POST /api/web-settings`).
- [x] Implement dashboard HTML shell at `GET /dashboard`.
- [x] Load configured CSS and JavaScript resources in the browser.
- [x] Add dashboard frontend assets to the repository.
- [x] Implement dashboard navigation and page layout.
- [x] Implement GPIO control interface.
- [x] Implement system information and Reset status views.
- [x] Add frontend loading, connection and API error handling.
- [x] Add Wi-Fi Modem Sleep, onboard LED test, External Software Reset, restart and Deep Sleep controls.
- [x] Preserve System panel input state during periodic data refresh.
- [ ] Replace the GPIO control view with a dynamic assignment editor.
- [ ] Add device-centric Peripherals page.
- [ ] Add generic peripheral cards and type-specific live data views.

## Phase 4 — Real-time communication and system control

- [x] Implement WebSocket server on port `81`.
- [x] Send `initial_state` to newly connected clients.
- [x] Implement GPIO change callback in GPIO Manager.
- [x] Broadcast `gpio_changed` events to connected clients.
- [x] Call GPIO input polling from the main application loop.
- [x] Integrate WebSocket client into the Dashboard.
- [x] Synchronize GPIO state from WebSocket events without periodic GPIO REST polling.
- [x] Implement WebSocket heartbeat and browser reconnection.
- [x] Implement External Software Reset on GPIO0.
- [x] Persist External Software Reset state in NVS (default enabled).
- [x] Broadcast `reset_changed` and updated GPIO0 metadata.
- [x] Implement `POST /api/system/restart`.
- [x] Verify REST Reset controls, runtime GPIO0 reservation and restart behavior.
- [x] Implement configurable Wi-Fi Modem Sleep with NVS persistence.
- [x] Implement GPIO8 onboard LED test with temporary pin reservation.
- [x] Implement Deep Sleep manager and GPIO0 LOW / timer wake-up.
- [x] Implement `POST /api/system/deep-sleep` with a duration range of 1–86400 seconds.
- [x] Stop HTTP and Wi-Fi before entering Deep Sleep.
- [x] Verify timer wake-up on hardware.
- [x] Verify GPIO0 button wake-up on hardware.
- [x] Verify normal boot and Wi-Fi reconnection after wake-up.
- [ ] Add real-time Wi-Fi/system status events beyond initial state and periodic REST refresh.

## Phase 5 — JSON contract and documentation

- [x] Use ArduinoJson for REST JSON response construction.
- [x] Add shared JSON response and error helpers.
- [x] Share GPIO metadata generation between REST and WebSocket.
- [x] Add shared ADC channel JSON serialization.
- [x] Preserve endpoint-specific response shapes for compatibility.
- [x] Verify REST health, system, GPIO, Reset and ADC endpoints.
- [x] Verify reserved GPIO error status and payload.
- [x] Document current REST endpoints and response structures.
- [x] Document current WebSocket events and payload structure.
- [x] Document Wi-Fi Modem Sleep and Deep Sleep behavior.
- [x] Document GPIO0 reset/wake-up sharing and GPIO8 LED test.
- [x] Document current ADC architecture, API and hardware configuration.
- [x] Approve Dynamic Peripheral Management target architecture.
- [x] Specify target configuration, lifecycle, NVS and API contracts.
- [x] Implement the generic peripheral configuration, lifecycle, REST and WebSocket contracts.
- [ ] Complete end-to-end hardware verification of the generic peripheral events and assignment lifecycle.

## Phase 6 — Dynamic Peripheral Management foundation (backend)

- [x] Introduce explicit GPIO owner identity and owner-checked acquire/release.
- [x] Separate hardware warnings, permanent reservations, user assignments and runtime ownership.
- [x] Implement `PeripheralConfigStore` using Preferences (NVS).
- [x] Add versioned configuration schema and migration/recovery behavior.
- [x] Implement `PeripheralRegistry` for runtime device states.
- [x] Implement `PeripheralManager` as the only user peripheral lifecycle dispatcher.
- [x] Implement apply/change/remove/disable operations with rollback handling.
- [x] Integrate system managers (Reset, Deep Sleep, onboard LED test) with owner-aware resources.
- [x] Restore enabled assignments at boot and report individual runtime errors.

### Phase 6 Dashboard migration (frontend)

- [x] Replace raw GPIO mode controls with physical-pin availability and assignment management.
- [x] Add assignment create/update/remove controls using the existing REST API.
- [x] Add device-centric Peripherals cards populated from REST and WebSocket initial state.
- [x] Add enable/disable controls for configured peripherals.
- [x] Consume `peripheral_added`, `peripheral_removed`, `peripheral_changed` and `peripheral_value_changed`.
- [x] Add a visible event monitor with counters and recent event details.
- [x] Keep legacy `gpio_changed`, `reset_changed` and `adc_changed` compatibility handling.
- [ ] Verify all four peripheral events end-to-end in the browser against the ESP32-C3.
- [ ] Verify Dashboard state recovery after WebSocket reconnect.

## Phase 7 — ADC migration and generic API

### ADC

- [x] Validate ESP32-C3 ADC channel mapping against the selected Arduino Core and board.
- [x] Implement dedicated ADC Manager.
- [x] Implement ADC monitoring on GPIO1 (ADC1_CH1).
- [x] Implement ADC monitoring on GPIO3 (ADC1_CH3).
- [x] Reserve analog pins through GpioManager.
- [x] Implement averaged 12-bit ADC measurements.
- [x] Implement calibrated millivolt readings.
- [x] Implement REST endpoint (`GET /api/adc`).
- [x] Implement WebSocket `adc_changed` event.
- [x] Include ADC measurements in WebSocket `initial_state`.
- [x] Verify independent potentiometer operation on hardware.
- [x] Verify ADC operation while Wi-Fi is connected.
- [ ] Verify voltage measurement accuracy across the full input range.
- [x] Replace fixed ADC GPIO1/GPIO3 mapping with dynamically registered ADC channels.
- [x] Route ADC start/stop/reconfiguration through PeripheralManager.
- [x] Expose ADC devices through PeripheralRegistry.
- [x] Add generic `/api/peripherals` REST endpoints and lifecycle notifications.
- [x] Add assignment create/update/delete endpoints.
- [x] Add WebSocket `peripheral_added`, `peripheral_removed`, `peripheral_changed` and `peripheral_value_changed` events.
- [x] Include peripheral assignments and runtime snapshots in WebSocket `initial_state`.
- [x] Preserve legacy ADC API/events alongside the generic peripheral model.
- [ ] Verify generic peripheral WebSocket events on hardware.
- [x] Migrate the Dashboard to consume the generic peripheral model (Phase 6 frontend subphase).
- [ ] Verify the complete lifecycle/value event flow through the updated Dashboard on hardware.

## Phase 8 — PWM

- [x] Implement PWM executor using ESP32-C3 LEDC and Arduino-ESP32 Core 4.0.0 API.
- [x] Validate frequency, resolution and duty-cycle bounds; LEDC attach validates hardware allocation.
- [x] Route PWM lifecycle through PeripheralManager and GpioManager ownership.
- [x] Add PWM runtime state and WebSocket updates.
- [x] Verify LED brightness, duty-cycle adjustment and two frequency/resolution configurations on hardware.
- [ ] Verify independent operation of multiple simultaneous PWM channels on hardware (additional coverage).

## Phase 9 — I²C and SPI

### I²C
- [ ] Define bus-level configuration for SDA/SCL.
- [ ] Implement I²C bus ownership and conflict validation.
- [ ] Implement I²C scanner and device registry integration.
- [ ] Test SSD1306 OLED and BME280 sensor.

### SPI
- [ ] Define bus-level configuration for SCLK/MOSI/MISO and CS pins.
- [ ] Implement SPI bus ownership and conflict validation.
- [ ] Integrate SPI devices with PeripheralRegistry.
- [ ] Test MicroSD SPI module and card.

## Phase 10 — Integrations and security

- [ ] Implement API token authentication.
- [ ] Define authorization rules for state-changing endpoints.
- [ ] Define WebSocket access control.
- [ ] Implement MQTT.
- [ ] Add Home Assistant integration.
- [ ] Create OpenAPI documentation.

## Phase 11 — Additional hardware verification

- [ ] Verify GPIO input change notifications with physical external signals.
- [ ] Verify pull-up and pull-down electrical behavior.
- [ ] Verify GPIO output behavior under intended external loads.
- [ ] Verify ADC voltage accuracy.
- [ ] Verify dynamic reassignment while running.
- [ ] Verify conflicting assignments and system resource arbitration.
- [ ] Verify NVS restore after reboot and recovery from malformed configuration.
- [ ] Verify independent operation of multiple simultaneous PWM channels.
- [ ] Verify I2C.
- [ ] Verify SPI.

## Next development priorities

1. Complete browser/hardware acceptance of the Phase 6 Dashboard and all peripheral WebSocket events.
2. Verify ADC voltage accuracy across the effective input range.
3. Verify independent operation of multiple simultaneous PWM channels.
4. Add I²C and SPI bus-level resource management.
5. Implement authentication, authorization and external integrations.


### GPIO Dashboard UI consolidation — Phase 1

- [x] Remove the separate Peripherals dashboard tab.
- [x] Show assignment controls and available runtime values in each GPIO card.
- [x] Use `USED`, `AVAILABLE`, and `RESERVED` status labels.
- [x] Keep edits local until explicit Attach/Save.
- [x] Warn before navigating away with unsaved GPIO edits.
- [ ] Verify on-device UI behavior and API request timing before starting Runtime phase.


### GPIO Dashboard Runtime — Phase 2

- [x] Render ADC raw/voltage telemetry in GPIO cards.
- [x] Add owner-checked OUTPUT LOW/HIGH runtime control.
- [x] Add owner-checked INPUT / INPUT_PULLUP / INPUT_PULLDOWN live sampling.
- [x] Publish digital value changes through the existing peripheral WebSocket event.
- [ ] Verify output control and input sampling on the physical board.
