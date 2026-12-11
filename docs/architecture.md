# System Architecture

## 1. Overview

ESP32-C3 Super Mini Controller is a modular Wi-Fi controller. The firmware separates hardware operations, communication services and the web user interface.

The ESP32-C3 acts as the device backend:

- Manages Wi-Fi and the HTTP server.
- Stores web resource settings in NVS.
- Exposes system and GPIO functionality through a REST API.
- Serves a small embedded settings page and a dashboard HTML shell.

The dashboard frontend is loaded by the browser from externally hosted CSS and JavaScript URLs. The ESP32 does not fetch or store these frontend files.

## 2. Architecture Layers

### 2.1 Hardware Layer

Responsible for direct interaction with ESP32-C3 hardware.

Implemented:

- **GPIO Manager** — pin mode configuration and digital input/output operations.

Supported GPIO modes:

- `INPUT`
- `OUTPUT`
- `INPUT_PULLUP`
- `INPUT_PULLDOWN`

The manager tracks configured pin modes and states. GPIO10 has been tested in `OUTPUT` mode (`HIGH`/`LOW`) and `INPUT` mode. Pull-up and pull-down modes are implemented but still require electrical hardware testing.

Planned hardware modules:

- ADC Manager
- PWM Manager
- I2C Manager
- SPI Manager

### 2.2 Application and Settings Layer

Implemented:

- **Web Settings Manager** — loads, validates and saves external CSS/JavaScript URLs using ESP32 Preferences (NVS).

NVS configuration:

- Namespace: `web-ui`
- Key `css_url`: external stylesheet URL.
- Key `js_url`: external JavaScript URL.
- Maximum URL length: 255 characters.
- Accepted schemes: `http://` and `https://`.

Default resource URLs:

```text
https://my.dir.md/esp32-c3-super-mini-tmp/web.css
https://my.dir.md/esp32-c3-super-mini-tmp/web.js
```

The settings manager avoids NVS writes when the submitted values have not changed. It validates URL scheme, length, hostname presence and disallowed characters. This is basic input validation, not a complete URL or host security policy.

Planned application services:

- Configuration Manager
- System Manager
- Authentication Manager
- Event Manager

### 2.3 Communication Layer

The HTTP server uses the Arduino `WebServer` library and listens on the configured `WEB_SERVER_PORT` (currently `80`).

#### Web settings and dashboard routes

| Method | Endpoint | Behavior |
|---|---|---|
| `GET` | `/` | Returns the embedded settings page with the current CSS and JS URLs |
| `POST` | `/api/web-settings` | Accepts JSON, validates both URLs and stores changed values in NVS |
| `GET` | `/dashboard` | Returns an HTML document referencing the configured stylesheet and script |

The settings endpoint expects a JSON body:

```json
{
  "css_url": "https://example.com/controller.css",
  "js_url": "https://example.com/controller.js"
}
```

Successful save response:

```json
{
  "success": true,
  "message": "Settings saved"
}
```

Invalid JSON, missing fields or invalid URLs return HTTP `400`. An unavailable settings manager returns `503`; an NVS save failure returns `500`.

The settings page is embedded in firmware and remains available independently of the external dashboard host. The dashboard page is only a shell: if its external CSS or JavaScript host is unavailable, the interface may not render or initialize.

#### System routes

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/api/health` | Health status |
| `GET` | `/api/system` | Device and system information |

`GET /api/health` returns a small JSON status object.

`GET /api/system` reports:

- Device name.
- Firmware version.
- Uptime in seconds.
- Wi-Fi enabled and connected state.
- IP address and RSSI when connected.
- Number of exposed GPIO pins.

#### GPIO REST API

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/api/gpio` | List exposed GPIO pins and their states |
| `GET` | `/api/gpio/{pin}` | Read a configured GPIO |
| `PUT` | `/api/gpio/{pin}/mode` | Configure GPIO mode |
| `PUT` | `/api/gpio/{pin}/value` | Set GPIO output value |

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

The GPIO list response contains `success`, `count` and a `pins` array. Each pin entry includes its GPIO number, mode, configured state and current value (or `null` when unavailable).

The individual GPIO endpoint returns the configured pin's mode, configured state and digital value.

Typical GPIO API status codes:

- `200` — successful request.
- `400` — invalid GPIO number, JSON body, mode or value.
- `404` — endpoint or exposed GPIO not found.
- `405` — unsupported HTTP method for a recognized GPIO route.
- `409` — GPIO is not configured or its mode conflicts with the requested operation.
- `500` — GPIO manager or hardware operation error.

GPIO error responses use a JSON structure similar to:

```json
{
  "success": false,
  "error": {
    "code": "GPIO_NOT_CONFIGURED",
    "message": "GPIO is not configured"
  }
}
```

### 2.4 User Interface Layer

The user interface has two parts.

**Embedded settings page**

- Served by `GET /`.
- Contains CSS and JavaScript URL fields.
- Sends settings to `POST /api/web-settings`.
- Includes a link to `/dashboard`.
- Does not depend on the external frontend host.

**External dashboard**

- Served as an HTML shell by `GET /dashboard`.
- Loads the configured CSS and JavaScript in the user's browser.
- Uses the controller REST API for device information and GPIO operations.
- Frontend assets are hosted separately from the firmware.

The external frontend is not yet included in the repository's current firmware tree.

## 3. Communication Flow

```text
                         ┌──────────────────────────┐
                         │ Browser                  │
                         │                          │
                         │ Embedded Settings Page   │
                         │ External Dashboard UI   │
                         └────────────┬─────────────┘
                                      │
                    ┌─────────────────┴──────────────────┐
                    │                                    │
             GET /dashboard                     REST API requests
                    │                                    │
           CSS / JS loaded by browser                    │
           from configured host                          │
                                                         ▼
                                              ┌────────────────────┐
                                              │ ESP32 HTTP Server  │
                                              └─────────┬──────────┘
                                                        │
                                           ┌────────────┴──────────┐
                                           │                       │
                                    Web Settings Manager     GPIO Manager
                                           │                       │
                                          NVS                  ESP32-C3 GPIO
```

The GPIO Manager owns GPIO configuration and operations. HTTP handlers validate requests and call the manager; they do not implement GPIO hardware control independently.

The web server receives references to the Wi-Fi Manager, GPIO Manager and Web Settings Manager through dependency injection.

## 4. Current Implementation and Verification

Implemented:

- Wi-Fi station connection and automatic reconnection.
- Manual Wi-Fi enable/disable through Serial Monitor commands.
- HTTP server startup.
- Embedded web settings page.
- Saving external CSS and JavaScript URLs to NVS.
- Dashboard HTML shell with external resource references.
- Health endpoint: `GET /api/health`.
- System information endpoint: `GET /api/system`.
- GPIO Manager initialization.
- GPIO REST API:
  - Listing exposed GPIO pins.
  - Reading configured GPIO state.
  - Configuring GPIO modes.
  - Setting output values to `HIGH` and `LOW`.
  - Validation of GPIO numbers, request bodies and supported values.
  - Handling unsupported methods and invalid endpoint paths.
  - JSON error responses.
- GPIO10 output switching and input reading.

The user has confirmed that the web settings and dashboard shell work on the device. GPIO REST API functional endpoint tests have also passed.

Still requiring hardware verification:

- Electrical behavior of `INPUT_PULLUP`.
- Electrical behavior of `INPUT_PULLDOWN`.

## 5. Security Considerations

- The current REST API has no authentication or authorization. Any client able to reach the HTTP server may be able to operate exposed GPIO endpoints.
- Keep the controller on a trusted network until authentication is implemented.
- The external JavaScript URL is a trust boundary. Loaded JavaScript runs in the browser and can call the controller API. Configure only trusted resources.
- URL validation and HTML escaping protect basic input/rendering paths, but do not make an untrusted JavaScript source safe.
- Do not place credentials or API secrets in source control.

Planned security work:

- API token authentication.
- More explicit access control for state-changing API operations.

## 6. Hardware Safety

- Validate GPIO numbers against the board pin map before configuring pins.
- Prevent conflicting peripheral assignments.
- Use safe initial output states.
- Respect ESP32-C3 pin restrictions.
- Do not assume every GPIO supports every peripheral function.
- ESP32-C3 GPIO uses 3.3 V logic. Never apply 5 V directly to a GPIO.
- Treat strapping pins, UART pins, JTAG-capable pins and board-specific onboard functions with care.

## 7. Development Principles

- Modular architecture.
- Separation of hardware and communication logic.
- JSON-based REST API.
- External frontend communicates with the controller through documented endpoints.
- Non-blocking operations where practical.
- Validate hardware behavior before exposing new features through APIs.
- No credentials or API secrets in source control.
