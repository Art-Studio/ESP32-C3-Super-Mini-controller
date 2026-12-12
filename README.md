# ESP32-C3 Super Mini Controller

A modular Wi-Fi controller based on the ESP32-C3 Super Mini. The firmware provides Wi-Fi, HTTP and WebSocket services, GPIO management, a REST API, and a configurable external dashboard.

## Implemented

### Connectivity
- Wi-Fi station connection and automatic reconnection.
- HTTP server on port `80`.
- WebSocket server on port `81`.
- `GET /api/health` and `GET /api/system`.

### GPIO
- `INPUT`, `OUTPUT`, `INPUT_PULLUP` and `INPUT_PULLDOWN` modes.
- Digital GPIO read/write and GPIO REST API.
- GPIO Manager change callback connected to WebSocket notifications.
- GPIO10 output switching (`HIGH`/`LOW`) verified.

Pull-up/pull-down electrical behavior still needs hardware verification. Physical input-change notifications are not yet verified; the polling routine is implemented but is not currently called from the main loop.

### WebSocket
- Connect to `ws://<device-ip>:81`.
- `initial_state` sends current system, Wi-Fi and GPIO state to a newly connected client.
- `gpio_changed` broadcasts GPIO mode/value changes.
- Heartbeat: 15-second ping interval, 3-second pong timeout, disconnect after 2 failures.

REST remains responsible for reads and commands; WebSocket is used for real-time notifications.

### Web settings and dashboard
- `GET /` — embedded settings page.
- `POST /api/web-settings` — validates and saves external CSS/JS URLs to Preferences (NVS).
- `GET /dashboard` — HTML shell loading the configured external assets.

The ESP32 does not download or store external frontend files.

## HTTP Endpoints

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/` | Embedded settings page |
| `POST` | `/api/web-settings` | Save external CSS/JS URLs |
| `GET` | `/dashboard` | Dashboard HTML shell |
| `GET` | `/api/health` | Health status |
| `GET` | `/api/system` | System information |
| `GET` | `/api/gpio` | List exposed GPIO pins |
| `GET` | `/api/gpio/{pin}` | Read configured GPIO |
| `PUT` | `/api/gpio/{pin}/mode` | Configure GPIO mode |
| `PUT` | `/api/gpio/{pin}/value` | Set output to `HIGH` or `LOW` |

## WebSocket example

```javascript
const ws = new WebSocket('ws://<device-ip>:81');
ws.onmessage = event => console.log(JSON.parse(event.data));
```

Example `gpio_changed` event:

```json
{
  "event": "gpio_changed",
  "data": {
    "gpio": 10,
    "mode": "OUTPUT",
    "configured": true,
    "value": 0,
    "mode_changed": false,
    "value_changed": true
  }
}
```

`value` is `0` (`LOW`), `1` (`HIGH`) or `null` when unavailable.

## Default external assets

```text
https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.css
https://cdn.jsdelivr.net/gh/Art-Studio/ESP32-C3-Super-Mini-controller@latest/web/web.js
```

Open `http://<device-ip>/`, save the URLs, then open `http://<device-ip>/dashboard`.

## Hardware

- Board: ESP32-C3 Super Mini
- Framework: Arduino Core for ESP32
- Development: Arduino IDE 2.x / Visual Studio Code

ESP32-C3 GPIO uses 3.3 V logic. Never apply 5 V directly to GPIO inputs. See [`docs/hardware.md`](docs/hardware.md) and `firmware/arduino/ESP32-C3-Controller/config/Pins.h`.

## Development status

HTTP, WebSocket server, GPIO REST API, GPIO change notifications, persistent web settings and dashboard shell are implemented. Frontend WebSocket integration, physical input event verification, ADC, PWM, I2C, SPI, authentication, MQTT and Home Assistant remain planned. See [`docs/roadmap.md`](docs/roadmap.md).

## Security

The REST API and WebSocket server currently have no authentication. Use them only on a trusted network. The configured external JavaScript is trusted code and can issue requests to the controller. Do not commit credentials or API secrets.
