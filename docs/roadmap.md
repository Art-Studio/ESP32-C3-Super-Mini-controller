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
- [x] Support `INPUT` mode.
- [x] Support `OUTPUT` mode.
- [x] Implement `INPUT_PULLUP` mode (hardware verification pending).
- [x] Implement `INPUT_PULLDOWN` mode (hardware verification pending).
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

- [ ] Implement WebSocket server.
- [ ] Send GPIO state updates.
- [ ] Update web interface without page reload.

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
- [ ] Implement MQTT.
- [ ] Add Home Assistant integration.
- [ ] Create OpenAPI documentation.

## Phase 8 — Testing and Documentation

- [ ] Verify pull-up and pull-down electrical behavior.
- [ ] Test WebSocket communication.
- [ ] Test remaining hardware functions.
- [ ] Complete API documentation.
- [ ] Prepare installation instructions.
- [ ] Document external dashboard deployment and update procedure.

## Next Development Step

Implement the external dashboard frontend (`web.css` and `web.js`) using the existing REST API. Keep GPIO hardware operations inside the GPIO Manager; the frontend must communicate with the controller through HTTP endpoints rather than attempting to access hardware directly.
