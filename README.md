# ESP32-C3 Super Mini Controller

A universal Wi-Fi controller based on the ESP32-C3 Super Mini.

The project aims to provide a web interface and REST API for controlling GPIO pins and hardware peripherals, with integration support for Home Assistant and external applications.

## Planned Features

- Wi-Fi connectivity
- Web-based control panel
- REST API with JSON responses
- WebSocket for real-time updates
- GPIO input and output control
- ADC monitoring
- PWM control
- I2C scanner and management
- SPI support
- MQTT integration
- Home Assistant integration
- API token authentication
- API documentation

## Hardware

- **Board:** ESP32-C3 Super Mini
- **Framework:** Arduino Core for ESP32
- **Development environment:** Arduino IDE 2.x
- **Editor:** Visual Studio Code

GPIO capabilities and restrictions will be documented according to the actual board configuration.

## Project Structure

```text
docs/       Documentation
firmware/   ESP32-C3 firmware
web/        Web interface
```

## Development Status

<escape>🚧</escape> Initial project setup.

Features will be implemented and documented incrementally.

## Security

Do not commit Wi-Fi credentials, API tokens, passwords, or other private configuration data.
