# Phase 3.5 — ESP32-C3 / Arduino-ESP32 Core 4.0.0 verification

**Status:** source-level verification completed; no firmware changes in this step.

**Repository baseline:** `Art-Studio/ESP32-C3-Super-Mini-controller`, branch `main`.

**Target:** ESP32-C3 Super Mini, Arduino IDE 2.x, Arduino-ESP32 Core `4.0.0`.

This document records findings from the exact Arduino-ESP32 `4.0.0` source tag, Espressif documentation, and the current project source. It does not claim a local firmware build or hardware test.

## 1. UART allocation and USB debug

### Verified in Core 4.0.0

- `HardwareSerial.h` declares the global `HardwareSerial Serial0(0)` for UART0 and `Serial1` for UART1.
- For ESP32-C3, the Core's UART0 default pins are RX=GPIO20 and TX=GPIO21; UART1 defaults are RX=GPIO18 and TX=GPIO19.
- `HardwareSerial::begin()` accepts explicit RX and TX pins. The implementation must still pass GPIO20 and GPIO21 explicitly rather than rely on implicit defaults.
- `Serial` is a compile-time alias:
  - with `ARDUINO_USB_CDC_ON_BOOT=1` and `ARDUINO_USB_MODE=1`, `Serial` maps to `HWCDCSerial` (USB Serial/JTAG);
  - otherwise `Serial` maps to `Serial0` (UART0).
- `Serial0` remains explicitly available even when `Serial` is mapped to USB. `Serial1` is the hardware UART1 object and supports explicit pin assignment through `begin()`.
- Core 4.0.0 exposes `setRxBufferSize()` and requires it to be called before `begin()`. Its default RX ring buffer is 256 bytes.

### Required build configuration

For the ESP32-C3 Arduino IDE board profile:

- **USB CDC On Boot:** Enabled
- **USB Mode:** Hardware CDC and JTAG

Keep firmware diagnostics and the interactive CLI on `Serial` (USB Serial/JTAG). The external API UART must use `Serial1`, initialized with explicitly selected exposed GPIOs, e.g. `Serial1.begin(baud, SERIAL_8N1, rxPin, txPin)`. Do not use `Serial0` or UART0 for external interface operations.

### Important startup caveat

The ESP32-C3 ROM bootloader may emit startup output on UART0 TX (GPIO21) before the sketch initializes. An external UART client must tolerate startup bytes. `Serial` being mapped to USB does not erase ROM boot output. Any future ESP-IDF log output routing must also be checked separately; this verification only establishes the Arduino `Serial` macro mapping.

UART1 exists in the ESP32-C3 silicon, but its Core 4.0.0 convenience defaults are RX=GPIO18/TX=GPIO19, which are not exposed in this project's board pin map. Therefore `Serial1.begin()` must always receive explicit RX/TX GPIO arguments selected from the board's exposed, valid pins. GPIO20/21 are not allocated to the external UART and remain under the existing GPIO ownership policy.

## 2. I²C

### Verified

- ESP32-C3 has one I²C controller.
- The master SCL clock must not exceed 400 kHz.
- Core 4.0.0 `TwoWire` supports `begin(sda, scl, frequency)`, `end()`, `setTimeOut()`, `setBufferSize()`, `beginTransmission()`, `endTransmission(stopBit)`, and `requestFrom(address, length, stopBit)`.
- The Core supports the normal combined write/read pattern using `endTransmission(false)` followed by `requestFrom(...)` with the appropriate stop behavior.
- Default Wire buffer size is 128 bytes; `setBufferSize()` is available.

### Implementation constraints

- Use the single `Wire` controller and expose one logical resource ID: `i2c-0`.
- Set explicit SDA/SCL pins at initialization; do not assume board variant defaults.
- Keep the API's initial master frequency ceiling at 400 kHz.
- Keep application transaction sizes bounded independently of the Wire internal buffer size. A 256-byte operation limit requires deliberate buffer sizing and a build/runtime check; it is not the Core default.

## 3. SPI

### Verified

- ESP32-C3 has SPI0/SPI1 for flash access and SPI2 as the general-purpose SPI controller.
- Core 4.0.0's SPI HAL defines one general-purpose SPI bus for ESP32-C3. Its global `SPI` instance is constructed using `FSPI`, which maps to the general-purpose controller.
- `SPIClass::begin(sck, miso, mosi, ss)` supports explicit pin assignment.
- `SPIClass::end()` detaches the configured bus pins and stops the bus.
- Core 4.0.0 exposes `beginTransaction(SPISettings)`, `endTransaction()`, `transferBytes()` and `writeBytes()`.

### Implementation constraints

- Expose one logical resource ID: `spi-0`; internally use the Core's `SPI`/`FSPI` general-purpose bus. Do not expose SPI0 or SPI1 as application buses.
- Pass explicit SCLK/MISO/MOSI pins. MISO may be omitted only for deliberate write-only use.
- Manage CS as an owned GPIO and assert/deassert it around a complete transaction. Do not assume the Arduino SPI transfer calls automatically manage the project's CS lifecycle.
- Serialize all transfers through the one controller.
- A 2048-byte transfer limit is an application/API safety limit, not a hardware maximum established by this verification.

## 4. GPIO ownership gap in the current project

The current `GpioManager` provides `acquirePin()` and `releasePin()` for one GPIO at a time. It has no atomic multi-pin acquire/release operation. `GpioOwner` also has no dedicated interface/bus owner category.

The interface implementation must add an atomic multi-pin operation:

1. Validate the complete pin list (unique, exposed, not permanently reserved, and currently free).
2. Acquire every pin as one operation.
3. If any acquisition cannot complete, roll back every pin acquired by that attempt.
4. Release only pins held by the exact interface owner ID.

For UART0, GPIO20 and GPIO21 must be acquired together before `Serial0.begin()`. Both must become unavailable to ordinary GPIO and all other interfaces while `uart-0` exists. The current `Pins.h` marks these pins with a UART warning but does not permanently reserve them, so runtime ownership must enforce the new rule.

## 5. HTTP request-body limit

The current `WebServerManager` uses the synchronous Arduino `WebServer` and reads JSON with `server.arg("plain")`.

In Core 4.0.0 `WebServer` parsing, the ordinary non-form request path reads the body using its declared Content-Length into a dynamically allocated buffer before the route callback is invoked. The standard route callback therefore cannot enforce a strict pre-allocation body-size limit merely by checking `server.arg("plain").length()`.

**Implementation requirement:** do not describe a post-parse length check as a hard memory-protection limit. To enforce a real request cap, use a bounded raw-body handler that consumes the body in fixed-size chunks and rejects excess data, or make a narrowly scoped parser-level change. The chosen approach must preserve existing REST routes and be verified against Core 4.0.0.

## 6. Agreed initial API limits (application limits)

Use Base64 consistently for all binary request and response fields. Do not accept both Base64 and integer arrays in the first implementation; one representation keeps validation and memory use predictable. These limits and the Base64 encoding were approved for implementation.

| Operation | Proposed limit |
|---|---:|
| SPI TX (and RX result) | 2048 bytes per transaction |
| I²C write | 256 bytes |
| I²C read | 256 bytes |
| I²C combined write/read | 256 bytes each direction |
| UART write | 1024 bytes per request |
| UART REST read | 1024 bytes per response |
| UART application RX ring | 2048 bytes |
| JSON body | 3072 bytes maximum |

A 2048-byte binary SPI payload expands to 2732 Base64 characters, leaving a small amount of room for JSON field names and metadata within a 3072-byte request. The body cap must be implemented using the bounded parsing approach in section 5; it is not safe to rely on a post-parse String length check.

For UART, use the Core RX buffer as an ingress buffer and a separate bounded application ring only if the implementation needs explicit drop-oldest behavior and an independent overflow counter. Account for both allocations in the RAM budget. Configure `Serial0.setRxBufferSize()` before `Serial0.begin()` and verify its returned size.

WebSocket should initially publish RX-available notifications and counts, not an unbounded byte stream. REST remains the recoverable byte-delivery path.

## 7. What remains unverified

- No local compile with the user's Arduino IDE installation was performed.
- No hardware-level UART loopback or USB CDC test was performed.
- No I²C/SPI electrical test was performed.
- No runtime measurement of heap headroom with Wi-Fi, WebSocket and maximum-size requests was performed.
- NVS configuration size and recovery behavior will be verified during implementation.

## 8. Primary references

- Arduino-ESP32 Core 4.0.0 `HardwareSerial.h`: https://github.com/espressif/arduino-esp32/blob/4.0.0/cores/esp32/HardwareSerial.h
- Arduino-ESP32 Core 4.0.0 `HardwareSerial.cpp`: https://github.com/espressif/arduino-esp32/blob/4.0.0/cores/esp32/HardwareSerial.cpp
- Arduino-ESP32 Core 4.0.0 `Wire.h`: https://github.com/espressif/arduino-esp32/blob/4.0.0/libraries/Wire/src/Wire.h
- Arduino-ESP32 Core 4.0.0 `SPI.h`: https://github.com/espressif/arduino-esp32/blob/4.0.0/libraries/SPI/src/SPI.h
- Arduino-ESP32 Core 4.0.0 `SPI.cpp`: https://github.com/espressif/arduino-esp32/blob/4.0.0/libraries/SPI/src/SPI.cpp
- Arduino-ESP32 Core 4.0.0 `WebServer` parser: https://github.com/espressif/arduino-esp32/blob/4.0.0/libraries/WebServer/src/Parsing.cpp
- Espressif Arduino IDE Tools menu: https://docs.espressif.com/projects/arduino-esp32/en/latest/guides/tools_menu.html
- Espressif ESP32-C3 I²C documentation: https://docs.espressif.com/projects/esp-idf/en/latest/esp32c3/api-reference/peripherals/i2c.html
- Espressif ESP32-C3 datasheet: https://documentation.espressif.com/ESP32-C3_Datasheet_en.pdf
