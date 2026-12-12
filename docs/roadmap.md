# Development Roadmap

This roadmap distinguishes implemented functionality from features that still require hardware verification and work that has not yet been implemented.

## Phase 1 — Project Foundation and Connectivity

- [x] Initialize Arduino project.
- [x] Configure ESP32-C3 Arduino Core.
- [x] Configure Wi-Fi connection and reconnection.
- [ ] Initialize LittleFS.
- [x] Start HTTP web server.
- [x] Implement system information endpoint (`GET /api/system`).
- [x] Implement health endpoint (`GET /api/health`).

## Phase 2 — GPIO Control

- [x] Implement GPIO Manager.
- [x] Support `INPUT` and `OUTPUT` modes.
- [x] Implement `INPUT_PULLUP` and `INPUT_PULLDOWN` modes (hardware verification pending).
- [x] Implement digital GPIO read/write methods.
- [x] Verify GPIO10 output switching (`HIGH`/`LOW`).
- [x] Verify GPIO10 input reading.
- [ ] Verify pull-up and pull-down behavior on hardware.
- [x] Implement GPIO REST API.
- [x] Implement GPIO list and individual pin state endpoints.
- [x] Implement GPIO mode configuration endpoint.
- [x] Implement GPIO output value endpoint.
- [x] Validate API requests and error responses.
- [x] Test GPIO REST API endpoints and HTTP routing.

## Phase 3 — Web Settings and Dashboard Shell

- [x] Implement Web Settings Manager.
- [x] Store external CSS and JavaScript URLs in Preferences (NVS).
- [x] Provide default CSS and JavaScript URLs.
- [x] Validate configured resource URLs.
- [x] Implement embedded settings page at `GET /`.
- [x] Implement settings save endpoint (`POST /api/web-settings`).
- [x] Implement dashboard HTML shell at `GET /dashboard`.
- [x] Load configured external CSS and JavaScript resources in the browser.
- [ ] Add external dashboard frontend assets to the repository.
- [ ] Implement dashboard navigation and page layout.
- [ ] Implement GPIO control interface.
- [ ] Implement system information view.
- [ ] Add frontend loading and API error states.

## Phase 4 — Real-time Communication

- [x] Implement WebSocket server on port `81`.
- [x] Send `initial_state` to newly connected clients.
- [x] Implement GPIO change callback in GPIO Manager.
- [x] Broadcast `gpio_changed` events to connected clients.
- [x] Verify GPIO10 LOW/HIGH events through REST API commands.
- [ ] Call GPIO input polling from the main loop and verify physical input events.
- [ ] Integrate WebSocket client into the external dashboard frontend.
- [ ] Synchronize dashboard GPIO state without periodic REST polling.
- [ ] Add real-time Wi-Fi/system status events.

## Phase 5 — ADC and PWM

- [ ] Validate ESP32-C3 ADC channel mapping against the selected Arduino Core.
- [ ] Implement ADC monitoring.
- [ ] Implement PWM configuration.
- [ ] Support frequency and duty cycle control.

## Phase 6 — Hardware Peripherals

- [ ] Implement I2C scanner.
- [ ] Implement SPI configuration.
- [ ] Add peripheral conflict management.

## Phase 7 — Integrations and Security

- [ ] Implement API token authentication.
- [ ] Define authorization rules for state-changing endpoints.
- [ ] Define WebSocket access control.
- [ ] Implement MQTT.
- [ ] Add Home Assistant integration.
- [ ] Create OpenAPI documentation.

## Phase 8 — Testing and Documentation

- [ ] Verify pull-up and pull-down electrical behavior.
- [x] Test WebSocket connection and initial state.
- [x] Test WebSocket GPIO change events.
- [ ] Test physical GPIO input event delivery.
- [ ] Test remaining hardware functions.
- [ ] Complete API and WebSocket protocol documentation.
- [ ] Prepare installation instructions.
- [ ] Document external dashboard deployment and update procedure.

## Next Development Step

Integrate the WebSocket client into the external dashboard frontend. Use REST for initial/requested data and GPIO commands, then process WebSocket events to keep the interface synchronized without unnecessary polling.

Before relying on physical input notifications, add `gpioManager.pollChanges()` to the main application loop and verify it with an actual input signal.
