# Development Roadmap

This roadmap distinguishes implemented functionality from features that still require hardware verification and work that has not yet been implemented.

## Phase 1 — Project Foundation

- [x] Initialize Arduino project.
- [x] Configure ESP32-C3 Arduino Core.
- [x] Configure Wi-Fi connection.
- [ ] Initialize LittleFS.
- [x] Start HTTP web server.
- [ ] Create basic web interface.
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
- [x] Test all GPIO REST API endpoints and HTTP routing.

## Phase 3 — Real-time Communication

- [ ] Implement WebSocket server.
- [ ] Send GPIO state updates.
- [ ] Update web interface without page reload.

## Phase 4 — ADC and PWM

- [ ] Validate ESP32-C3 ADC channel mapping against the selected Arduino Core.
- [ ] Implement ADC monitoring.
- [ ] Implement PWM configuration.
- [ ] Support frequency and duty cycle control.

## Phase 5 — Hardware Peripherals

- [ ] Implement I2C scanner.
- [ ] Implement SPI configuration.
- [ ] Add peripheral conflict management.

## Phase 6 — Integrations and Security

- [ ] Implement API token authentication.
- [ ] Implement MQTT.
- [ ] Add Home Assistant integration.
- [ ] Create OpenAPI documentation.

## Phase 7 — Testing and Documentation

- [ ] Verify pull-up and pull-down electrical behavior.
- [ ] Test WebSocket communication.
- [ ] Test remaining hardware functions.
- [ ] Complete API documentation.
- [ ] Prepare installation instructions.

## Next Development Step

Implement WebSocket communication for real-time GPIO state updates.

Keep GPIO hardware operations inside the GPIO Manager. Communication interfaces should use the shared manager rather than accessing hardware directly.
