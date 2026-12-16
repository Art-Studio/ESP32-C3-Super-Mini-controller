# Development Roadmap

This roadmap reflects the current repository implementation and the verification reported for the ESP32-C3 Super Mini Controller. A checked item means the functionality is implemented; hardware-specific items are checked only when their behavior has been verified on the board.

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
- [ ] Add ADC controls and live readings to the Dashboard.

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
- [x] Document REST endpoints and response structures.
- [x] Document WebSocket events and payload structure.
- [x] Document Wi-Fi Modem Sleep and Deep Sleep behavior.
- [x] Document GPIO0 reset/wake-up sharing and GPIO8 LED test.
- [x] Document ADC architecture, API and hardware configuration.

## Phase 6 — ADC and PWM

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

### PWM

- [ ] Implement PWM configuration.
- [ ] Support frequency and duty-cycle control.

## Phase 7 — Hardware peripherals

- [ ] Implement I2C scanner.
- [ ] Implement SPI configuration.
- [ ] Add peripheral conflict management.

## Phase 8 — Integrations and security

- [ ] Implement API token authentication.
- [ ] Define authorization rules for state-changing endpoints.
- [ ] Define WebSocket access control.
- [ ] Implement MQTT.
- [ ] Add Home Assistant integration.
- [ ] Create OpenAPI documentation.

## Phase 9 — Additional hardware verification

- [ ] Verify GPIO input change notifications with physical external signals.
- [ ] Verify pull-up and pull-down electrical behavior.
- [ ] Verify GPIO output behavior under intended external loads.
- [ ] Verify ADC voltage accuracy.
- [ ] Verify PWM.
- [ ] Verify I2C.
- [ ] Verify SPI.

## Next development priorities

1. Complete electrical verification of GPIO inputs, pull-up/pull-down modes and external loads.
2. Complete ADC voltage accuracy verification and implement PWM.
3. Implement I2C and SPI.
4. Plan authentication and authorization before exposing the controller beyond a trusted local network.
