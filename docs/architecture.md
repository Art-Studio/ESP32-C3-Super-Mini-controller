# System Architecture

## 1. Overview

ESP32-C3 Super Mini Controller is a modular Wi-Fi controller with a web interface, REST API and hardware management layer.

The architecture separates hardware operations from communication interfaces. Hardware modules should not contain HTTP- or UI-specific logic.

## 2. Architecture Layers

### Hardware Abstraction Layer

Responsible for direct interaction with ESP32-C3 hardware.

Modules:

- **GPIO Manager** — pin mode configuration and digital input/output operations.
- ADC Manager — planned.
- PWM Manager — planned.
- I2C Manager — planned.
- SPI Manager — planned.

The GPIO Manager currently supports:

- `INPUT`
- `OUTPUT`
- `INPUT_PULLUP`
- `INPUT_PULLDOWN`
- Digital pin reading and writing.
- Tracking configured pin modes and states.

GPIO10 has been tested in `OUTPUT` mode (`HIGH`/`LOW`) and `INPUT` mode. Pull-up and pull-down modes are implemented but still require electrical hardware testing.

### Application Layer

Contains shared application logic and system services.

Planned components:

- Configuration Manager
- System Manager
- Authentication Manager
- Event Manager

### Communication Layer

Implemented:

- HTTP Web Server.
- `GET /` — basic server response.
- `GET /api/health` — health status.
- `GET /api/system` — device and system information.
- GPIO REST API.

GPIO REST API endpoints:

- `GET /api/gpio` — list all exposed GPIO pins and their states.
- `GET /api/gpio/{pin}` — get the state of a configured GPIO.
- `PUT /api/gpio/{pin}/mode` — configure GPIO mode.
- `PUT /api/gpio/{pin}/value` — set GPIO output to `HIGH` or `LOW`.

GPIO mode request:

```json
{
  "mode": "OUTPUT"
}
```

Supported modes: `INPUT`, `OUTPUT`, `INPUT_PULLUP`, `INPUT_PULLDOWN`.

GPIO value request:

```json
{
  "value": "HIGH"
}
```

Supported values: `HIGH` and `LOW`.

The API uses HTTP status codes to distinguish successful operations and errors:

- `200` — successful request.
- `400` — invalid request or JSON data.
- `404` — endpoint or GPIO not found.
- `405` — HTTP method not allowed.
- `409` — GPIO is not configured or its mode conflicts with the requested operation.
- `500` — internal GPIO operation error.

API errors use a consistent JSON structure:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_NOT_CONFIGURED",
    "message": "GPIO is not configured"
  }
}
```

Planned:

- WebSocket.
- MQTT.

### User Interface

Web-based control panel served by the ESP32-C3.

Planned sections:

- GPIO Control
- PWM
- ADC Monitor
- I2C Scanner
- SPI
- System Info
- API Documentation

## 3. Communication Flow

All external interfaces must use shared application and hardware services.

```text
Web UI ───────┐
REST API ─────┤
WebSocket ────┼── Application Layer ── Hardware Layer
MQTT ─────────┘
```

The GPIO Manager owns GPIO configuration and operations. REST handlers validate requests and call the manager rather than implementing pin control independently.

The web server receives a reference to the GPIO Manager through dependency injection.

## 4. Current Verified Functionality

- Wi-Fi station connection and automatic reconnection.
- Manual Wi-Fi enable/disable through Serial Monitor commands.
- HTTP server startup.
- Health endpoint: `GET /api/health`.
- System information endpoint: `GET /api/system`.
- GPIO Manager initialization.
- GPIO REST API:
  - List of all 13 exposed GPIO pins.
  - Reading configured GPIO state.
  - Configuring GPIO modes.
  - Setting output values to `HIGH` and `LOW`.
  - Validation of GPIO numbers, request bodies and supported values.
  - Handling of unsupported HTTP methods and invalid endpoint paths.
  - Consistent JSON error responses.
- GPIO10 output switching and input reading.

The GPIO REST API has passed functional endpoint tests, including error handling and HTTP routing tests.

Electrical hardware verification of `INPUT_PULLUP` and `INPUT_PULLDOWN` remains pending.

## 5. Hardware Safety

- Validate GPIO numbers against the board pin map before configuring pins.
- Prevent conflicting peripheral assignments.
- Use safe initial output states.
- Respect ESP32-C3 pin restrictions.
- Do not assume every GPIO supports every peripheral function.
- ESP32-C3 GPIO uses 3.3 V logic. Never apply 5 V to a GPIO.
- Treat strapping pins, UART pins, JTAG-capable pins and board-specific onboard functions with care.

## 6. Development Principles

- Modular architecture.
- Non-blocking operations where practical.
- JSON-based REST API.
- Real-time updates through WebSocket.
- Separation of hardware and communication logic.
- Validate hardware behavior before exposing new features through APIs.
- No credentials or API secrets in source control.
