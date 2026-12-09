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

The GPIO Manager currently supports `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN`, digital pin reading/writing, and tracking configured pin modes.

GPIO10 has been tested in `OUTPUT` mode (`HIGH`/`LOW`) and `INPUT` mode. Pull-up and pull-down modes are implemented but still require hardware testing.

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

Planned:

- GPIO REST API.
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

The GPIO Manager owns GPIO configuration and operations. REST handlers should validate requests and call the manager rather than implementing pin control independently.

## 4. Current Verified Functionality

- Wi-Fi station connection and automatic reconnection.
- Manual Wi-Fi enable/disable through Serial Monitor commands.
- HTTP server startup.
- Health endpoint: `GET /api/health`.
- System information endpoint: `GET /api/system`.
- GPIO Manager initialization.
- GPIO10 output switching and input reading through temporary Serial commands.

The temporary Serial GPIO commands are development/test utilities. They are not the final external control interface and should be removed or replaced when the GPIO REST API is implemented.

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
