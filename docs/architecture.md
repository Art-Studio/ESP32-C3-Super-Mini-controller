# System Architecture

## 1. Overview

ESP32-C3 Super Mini Controller is a modular Wi-Fi controller with a web interface, REST API and hardware management layer.

The architecture separates hardware operations from communication interfaces.

## 2. Architecture Layers

### Hardware Abstraction Layer

Responsible for direct interaction with ESP32-C3 hardware.

Planned components:

- GPIO Manager
- ADC Manager
- PWM Manager
- I2C Manager
- SPI Manager

### Application Layer

Contains shared application logic and system services.

Planned components:

- Configuration Manager
- System Manager
- Authentication Manager
- Event Manager

### Communication Layer

Provides external access to the controller.

Planned interfaces:

- HTTP Web Server
- REST API
- WebSocket
- MQTT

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

No communication interface should implement independent GPIO or peripheral control logic.

## 4. Hardware Safety

- Validate GPIO numbers before configuring pins.
- Prevent conflicting peripheral assignments.
- Use safe initial output states.
- Respect ESP32-C3 pin restrictions.
- Do not assume every GPIO supports every peripheral function.

## 5. Development Principles

- Modular architecture.
- Non-blocking operations where practical.
- JSON-based REST API.
- Real-time updates through WebSocket.
- Separation of hardware and communication logic.
- No credentials or API secrets in source control.
