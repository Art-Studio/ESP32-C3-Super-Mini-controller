# ESP32-C3 Super Mini Controller

A universal Wi-Fi controller based on the ESP32-C3 Super Mini.

## Implemented and verified

- Wi-Fi station connection and automatic reconnection.
- Manual Wi-Fi enable/disable through Serial Monitor commands.
- HTTP web server.
- `GET /` basic server response.
- `GET /api/health` health status JSON.
- `GET /api/system` device, firmware, uptime, Wi-Fi and GPIO availability information.
- GPIO Manager with `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN` modes.
- GPIO digital read/write operations.
- GPIO10 tested successfully in `OUTPUT` mode (`HIGH`/`LOW`) and `INPUT` mode using temporary Serial commands.

## Implemented but not yet hardware-verified

- GPIO `INPUT_PULLUP` mode.
- GPIO `INPUT_PULLDOWN` mode.

## Planned

- GPIO REST API and GPIO state monitoring.
- WebSocket real-time updates.
- ADC monitoring.
- PWM control.
- I2C scanner and management.
- SPI support.
- Web-based control panel.
- API token authentication.
- MQTT and Home Assistant integration.
- OpenAPI documentation.

## Hardware

- **Board:** ESP32-C3 Super Mini
- **Framework:** Arduino Core for ESP32
- **Development environment:** Arduino IDE 2.x
- **Editor:** Visual Studio Code

GPIO capabilities and restrictions are documented in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`. ESP32-C3 GPIO pins use 3.3 V logic; do not apply 5 V to GPIO inputs.

## Project Structure

```text
docs/       Project documentation
firmware/   ESP32-C3 firmware
web/        Web interface
```

## Development Status

The project foundation, Wi-Fi connectivity, HTTP status endpoints and the first GPIO Manager implementation are in place. Development proceeds incrementally, with hardware verification before each feature is exposed through the REST API.

## Security

Do not commit Wi-Fi credentials, API tokens, passwords, or other private configuration data.
