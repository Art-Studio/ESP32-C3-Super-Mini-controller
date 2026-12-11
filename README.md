# ESP32-C3 Super Mini Controller

A modular Wi-Fi controller based on the ESP32-C3 Super Mini. The firmware provides Wi-Fi connectivity, an HTTP server, a GPIO management layer, a REST API, and a configurable external dashboard.

## Implemented

### Connectivity and system

- Wi-Fi station connection and automatic reconnection.
- Manual Wi-Fi enable/disable through Serial Monitor commands.
- HTTP server on port `80`.
- `GET /api/health` — health status.
- `GET /api/system` — device, firmware, uptime, Wi-Fi and GPIO availability information.

### GPIO

- GPIO Manager with `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN` modes.
- Digital GPIO read/write operations.
- GPIO REST API for listing pins, reading configured pins, changing modes and setting output values.
- GPIO10 tested in `OUTPUT` mode (`HIGH`/`LOW`) and `INPUT` mode.

`INPUT_PULLUP` and `INPUT_PULLDOWN` are implemented, but their electrical behavior still requires hardware verification.

### Web settings and dashboard shell

- `GET /` — standalone settings page served directly by the ESP32.
- `POST /api/web-settings` — validates and saves external CSS and JavaScript URLs.
- CSS and JavaScript URLs are stored in ESP32 Preferences (NVS).
- `GET /dashboard` — HTML shell that loads the configured external CSS and JavaScript resources.

The dashboard shell is implemented. The external frontend assets are hosted separately; the ESP32 does not download or store those assets.

## HTTP Endpoints

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/` | Embedded web settings page |
| `POST` | `/api/web-settings` | Save external CSS/JS URLs |
| `GET` | `/dashboard` | Load the external dashboard shell |
| `GET` | `/api/health` | Health status |
| `GET` | `/api/system` | System information |
| `GET` | `/api/gpio` | List exposed GPIO pins |
| `GET` | `/api/gpio/{pin}` | Read a configured GPIO |
| `PUT` | `/api/gpio/{pin}/mode` | Configure GPIO mode |
| `PUT` | `/api/gpio/{pin}/value` | Set GPIO output to `HIGH` or `LOW` |

See [`docs/architecture.md`](docs/architecture.md) for request formats, response behavior and implementation details.

## External Dashboard Configuration

Open the controller's root URL (`http://<device-ip>/`) and configure:

- **External CSS URL** — stylesheet URL.
- **External JS URL** — JavaScript application URL.

Default URLs:

```text
https://my.dir.md/esp32-c3-super-mini-tmp/web.css
https://my.dir.md/esp32-c3-super-mini-tmp/web.js
```

Press **SAVE SETTINGS**. The values are stored in NVS and survive a restart. Open `http://<device-ip>/dashboard` to load the dashboard.

The browser requests the CSS and JavaScript directly from the configured host. The external JavaScript should communicate with the controller through its REST API.

## Hardware

- **Board:** ESP32-C3 Super Mini
- **Framework:** Arduino Core for ESP32
- **Development environment:** Arduino IDE 2.x
- **Editor:** Visual Studio Code

GPIO capabilities and restrictions are documented in `firmware/arduino/ESP32-C3-Controller/config/Pins.h` and [`docs/hardware.md`](docs/hardware.md). ESP32-C3 GPIO uses 3.3 V logic; never apply 5 V directly to GPIO inputs.

## Project Structure

```text
docs/       Project documentation
firmware/   ESP32-C3 firmware
web/        Intended location for external web assets (not part of the current firmware tree)
```

## Development Status

The firmware foundation, Wi-Fi connectivity, HTTP server, system endpoints, GPIO REST API, persistent web settings and dashboard HTML shell are implemented.

Planned work includes the external dashboard frontend, WebSocket updates, ADC, PWM, I2C, SPI, authentication, MQTT and Home Assistant integration. See [`docs/roadmap.md`](docs/roadmap.md).

## Security Notes

- The current REST API does not implement authentication. Use it only on a trusted network.
- A person able to reach the controller can currently call its GPIO endpoints.
- The configured external JavaScript is trusted code and can issue requests to the controller API. Only configure a source you control or trust.
- Do not commit Wi-Fi credentials, API tokens, passwords or other private configuration data.
