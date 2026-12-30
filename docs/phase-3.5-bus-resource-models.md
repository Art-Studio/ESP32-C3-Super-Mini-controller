# Phase 3.5 — API-controlled SPI / UART / I²C interfaces 

**Status:** approved design direction; specification only. No firmware implementation is included in this phase.

**Target:** ESP32-C3 Super Mini, Arduino IDE 2.x, Arduino-ESP32 Core 4.0.0.

**Purpose:** expose the ESP32-C3 hardware interfaces as generic network-accessible resources. External applications implement the protocol of the attached device and use the controller API to transfer data. The firmware provides transport access, pin/controller ownership, buffering and lifecycle management; it does not provide display, sensor or other device-specific drivers.

## 1. Intended use

The ESP32-C3 acts as a network-to-hardware gateway:

- An SPI display is connected to the controller. An external application sends display commands and pixel/data buffers through the API; the ESP32 performs SPI transfers.
- A UART device sends a data stream. The ESP32 receives and buffers it; an external application reads the data through the API or subscribes to WebSocket notifications. The application can also send data to the UART device.
- An I²C device is connected to the controller. An external application chooses the address and sends write/read transactions; the ESP32 executes them.

The external application is responsible for the attached device's protocol, register map, display controller commands, framing and interpretation of returned bytes.

## 2. Architecture decisions

1. Keep the existing single-GPIO assignment contract unchanged for GPIO, ADC, OUTPUT_OPEN_DRAIN and PWM.
2. Model I²C, SPI and UART as independent **interface resources**, not as fake single-GPIO peripherals and not as a catalogue of device drivers.
3. Each interface resource owns one hardware controller instance and its complete configured GPIO set.
4. All GPIO ownership continues to be coordinated by `GpioManager`. Multi-pin acquisition must be atomic: acquire all required pins or none.
5. Interface controller ownership is tracked separately from GPIO ownership. Two resources cannot claim the same hardware controller.
6. Keep `PeripheralManager` as the central user-facing resource/lifecycle coordinator, or introduce a narrowly scoped `BusManager` beneath it if that avoids destabilizing existing GPIO peripheral code. The final implementation must preserve one authoritative resource arbitration path.
7. Dedicated executors (`I2cManager`, `SpiManager`, `SerialManager`) perform hardware operations. They do not implement device-specific drivers.
8. Persist interface configuration separately from existing `devices-cfg` data (proposed NVS namespace `bus-cfg`). Runtime buffers and received data are never persisted.
9. Reserve UART0 exclusively for firmware logging/CLI over USB Serial/JTAG. Expose UART1 as the external API resource `uart-1`, using `Serial1` and explicit user-configured RX/TX pins; never rely on the Core's default UART1 pins.
10. Preserve all existing GPIO, ADC, PWM, Reset and Deep Sleep behavior and API contracts.

## 3. Resource model

Each configured interface has a stable ID, type, controller, enabled state, GPIO mapping, transport settings and runtime state.

Example configuration (illustrative only; controller numbers and pins are not approved defaults except for the fixed UART0 mapping):

```json
{
  "version": 1,
  "interfaces": [
    {
      "id": "i2c-0",
      "type": "I2C",
      "enabled": true,
      "controller": 0,
      "pins": { "sda": 4, "scl": 5 },
      "settings": { "frequency_hz": 100000 }
    },
    {
      "id": "spi-0",
      "type": "SPI",
      "enabled": true,
      "controller": 2,
      "pins": {
        "sclk": 6,
        "mosi": 7,
        "miso": 5,
        "cs": 10,
        "dc": 4,
        "reset": 3
      },
      "settings": {
        "frequency_hz": 10000000,
        "mode": 0,
        "bit_order": "MSB_FIRST"
      }
    },
    {
      "id": "uart-1",
      "type": "UART",
      "enabled": true,
      "controller": 0,
      "pins": { "tx": 2, "rx": 3 }, // illustrative only; UART1 pins must be explicitly configured
      "settings": {
        "baud_rate": 115200,
        "data_bits": 8,
        "parity": "none",
        "stop_bits": 1
      }
    }
  ]
}
```

All GPIOs in the example are illustrative only, not board defaults. UART1 TX/RX must be explicitly configured from valid, exposed GPIOs; do not rely on Core defaults GPIO19/GPIO18 because they are not exposed on this board header. Actual valid mappings and API capabilities must be checked against `Pins.h`, ESP32-C3 capabilities and Arduino-ESP32 Core 4.0.0.

Interface IDs should be stable: `i2c-0`, `spi-0` and `uart-1`. UART1 uses explicit TX/RX GPIO assignments that are configurable; UART0 is reserved for firmware debug over USB Serial/JTAG and is not exposed through the interface API. I²C/SPI/UART1 GPIO mappings remain configurable. Reassigning pins must not change interface identity.

## 4. I²C — generic transaction API

I²C is exposed as a raw transaction transport. No device discovery, scanner, sensor registry or device-specific driver is required for this phase.

Configuration:

- Hardware controller instance.
- SDA and SCL GPIOs (distinct and exposed).
- Bus frequency, validated against the controller/Core capabilities.
- Optional timeout and transaction limits, with safe bounded defaults.

Operations:

- Write a byte buffer to a 7-bit device address.
- Read a specified number of bytes from an address.
- Combined write-then-read transaction with repeated-start semantics where supported by the Arduino Core API.
- Return status, bytes transferred and received data.

The API must validate address range, payload length, read length and timeout. It must distinguish NACK, timeout, invalid request, bus unavailable and hardware error. A future 10-bit address mode must be explicit; do not silently accept 10-bit addresses in a 7-bit endpoint.

Multiple external clients may access the interface, but transactions must be serialized per I²C controller to prevent interleaving. A transaction is atomic from the API client's perspective.

## 5. SPI — generic transfer API

SPI is exposed as a raw transfer transport. The external application implements the connected display/device protocol and chooses command/data sequences.

Configuration:

- Hardware controller instance.
- SCLK, MOSI and MISO mapping. MISO may be disabled only if the implementation explicitly supports write-only operation.
- Default frequency, SPI mode (0–3) and bit order.
- A CS GPIO owned by the interface for a single attached target in the initial model.
- Optional auxiliary GPIOs such as display DC and RESET. These are generic named output signals owned by the SPI interface, not display-specific driver features.

Operations:

- Transfer a TX buffer and optionally receive the same number of bytes.
- Write-only transfer for display command/data payloads.
- Select transaction frequency/mode/bit order within validated limits, or use configured defaults.
- Assert/deassert CS around a complete transaction. CS must return to inactive state on every success/error path.
- Set configured auxiliary output signals (for example DC or RESET) through a validated API operation.

The API must enforce maximum transfer sizes, serialize access to the SPI controller and prevent concurrent clients from interleaving transactions. Chunking large display frame buffers is the responsibility of the external application; the firmware may expose bounded chunked transfers but must document ordering and transaction boundaries.

The initial implementation does not need a multi-device SPI registry. If multiple CS targets are later required, add explicitly owned CS resources under the same SPI controller without changing the raw transfer model.

## 6. UART — bidirectional byte stream

UART is exposed as a generic bidirectional byte stream, not a protocol-specific peripheral.

Configuration:

- Hardware UART controller 1. The only user-accessible UART in this phase is UART1 (`uart-1`).
- Explicitly configured TX and RX GPIOs; do not rely on Core defaults (TX=GPIO19, RX=GPIO18), because those pins are not exposed on this board header.
- Baud rate, data bits, parity and stop bits.
- RX buffer size, bounded by available RAM and configured limits.

Operations:

- Write a byte buffer to TX.
- Read available buffered RX bytes, with optional maximum byte count and wait timeout.
- Query RX buffer status / available byte count and overflow counters.
- Clear the RX buffer through an explicit operation.
- Publish RX availability/data notifications over WebSocket. WebSocket messages should not be the only delivery path; REST read must remain available so clients can recover after disconnect.

The RX buffer must be bounded. Define and expose overflow behavior (recommended: drop oldest or newest consistently, increment a counter, and notify clients). Do not allow a slow or disconnected network client to block UART reception or the main firmware loop.

**UART allocation and debug separation:**

- UART0 is reserved exclusively for firmware debug output and the interactive serial CLI over USB Serial/JTAG. Keep `Serial.begin(115200)` and existing debug/CLI behavior unchanged.
- The project build must have **USB CDC On Boot enabled** and **USB Mode: Hardware CDC and JTAG** so `Serial` maps to USB Serial/JTAG rather than UART0.
- The external API resource is UART1 (`uart-1`) and must use `Serial1` with explicit RX/TX GPIO arguments. Never expose, configure or access UART0 through the interface API.
- UART1's Core defaults (RX=GPIO18, TX=GPIO19) are not exposed on this board header. Both UART1 pins must therefore be explicitly selected from valid exposed GPIOs and acquired atomically by `uart-1`.
- The ESP32-C3 ROM bootloader may emit startup diagnostics on UART0 TX (GPIO21) before the application initializes; these remain on the UART0/debug path and do not change the UART1 allocation.

## 7. REST API direction

Keep all existing routes unchanged. Add interface-specific routes. The following is a proposed contract; exact payload field names and limits are to be finalized during implementation.

| Method | Endpoint | Purpose |
|---|---|---|
| `GET` | `/api/interfaces` | List interface configuration and runtime status |
| `POST` | `/api/interfaces` | Create and initialize an interface |
| `GET` | `/api/interfaces/{id}` | Read one interface configuration and status |
| `PUT` | `/api/interfaces/{id}` | Update settings or pin mapping transactionally |
| `DELETE` | `/api/interfaces/{id}` | Stop and remove an interface |
| `PUT` | `/api/interfaces/{id}/enabled` | Enable or disable an interface |
| `POST` | `/api/interfaces/{id}/i2c/write` | Write bytes to an I²C address |
| `POST` | `/api/interfaces/{id}/i2c/read` | Read bytes from an I²C address |
| `POST` | `/api/interfaces/{id}/i2c/transfer` | Combined write/read transaction |
| `POST` | `/api/interfaces/{id}/spi/transfer` | SPI TX/RX transaction |
| `PUT` | `/api/interfaces/{id}/spi/signals/{name}` | Set an owned auxiliary output signal such as DC or RESET |
| `POST` | `/api/interfaces/{id}/uart/write` | Write bytes to UART TX |
| `GET` | `/api/interfaces/{id}/uart/read` | Read buffered UART RX bytes |
| `GET` | `/api/interfaces/{id}/uart/status` | RX available count and overflow status |
| `DELETE` | `/api/interfaces/{id}/uart/buffer` | Clear the RX buffer |

Binary payload encoding over JSON must be explicit and consistent (initial proposal: arrays of byte integers or Base64; Base64 is more compact for display frames). The choice must be made before implementing clients. Every request must have strict body and transfer-size limits.

The API should return structured errors with stable codes, including invalid interface type, invalid pin mapping, GPIO conflict, controller conflict, interface disabled, timeout, I²C NACK, transfer too large, UART buffer overflow and hardware initialization failure.

## 8. WebSocket direction

Preserve the existing `{ "event": "...", "data": {} }` envelope and existing event names.

Add interface lifecycle events:

- `interface_added`
- `interface_removed`
- `interface_changed`
- `interface_rx_available` or a bounded `uart_data` event for UART receive notifications.

A new connection's `initial_state` should include an `interfaces` collection with configuration summary, runtime status, controller and owned GPIOs. Do not put unbounded binary streams into the global `initial_state`. UART data delivery must be bounded and recoverable through the REST read buffer.

REST is used for configuration and deterministic transactions. WebSocket is used for lifecycle/state notifications and UART receive availability/data notifications.

## 9. Ownership, concurrency and lifecycle

- Validate the complete GPIO set and controller before touching hardware.
- Acquire all required GPIOs atomically using one stable interface owner identity.
- Reserve the hardware controller separately.
- Initialize the hardware object only after all resources are acquired.
- Serialize operations per controller. Do not allow concurrent I²C/SPI transactions to interleave.
- UART RX collection must continue independently of HTTP/WebSocket client speed.
- On stop/disable, stop new operations, finish or cancel in-flight work safely, deinitialize hardware and release only resources owned by that interface.
- On update, apply pin/controller changes transactionally; on failure restore the previous running configuration where possible.
- On boot, reserve system console/debug resources first, then restore enabled interfaces, then start network services or expose a clear interface error state. USB Serial/JTAG debug must remain independent from UART0.
- A failed interface must not prevent unrelated GPIO, ADC, PWM or other interfaces from starting.

## 10. Board/Core verification prerequisites

Before firmware implementation, verify against the exact ESP32-C3 Super Mini board profile and Arduino-ESP32 Core 4.0.0:

- Available I²C, SPI and UART controller instances and which are available to application code.
- Arduino `Wire`, `SPI` and `HardwareSerial` initialization, pin-remapping and deinitialization APIs.
- GPIO matrix routing constraints and valid signal combinations.
- USB CDC On Boot configuration keeps `Serial` on USB Serial/JTAG and UART0 is not exposed through the interface API.
- UART1 is exposed as `uart-1` through `Serial1`; RX/TX must be explicitly assigned because Core defaults GPIO18/GPIO19 are not exposed on this board.
- SPI transaction API support for CS handling, transfer sizes and optional MISO.
- I²C repeated-start and timeout support.
- UART RX buffer behavior and non-blocking read support.
- NVS/Preferences maximum practical configuration size.

Do not infer controller counts, default pin mappings or supported frequencies from generic ESP32 examples. Record verified capabilities in project documentation before selecting defaults.

## 11. Explicitly out of scope

- Device-specific display, sensor, storage or other peripheral drivers.
- OLED/SSD1306, TFT, BME280, SD card or other device profiles.
- I²C scanner and automatic device discovery.
- Display framebuffer, drawing primitives or image rendering on the ESP32.
- UART protocol parsing, framing or application-specific command sets.
- Dashboard interface editor and visual serial terminal (can be a later phase).
- Authentication and authorization (must be addressed before exposing the API to untrusted networks).

## 12. Acceptance criteria for the design

- [x] SPI, UART and I²C are generic API-controlled transports, not device-driver abstractions.
- [x] External applications own device protocols and data interpretation.
- [x] REST operations and WebSocket notification responsibilities are defined.
- [x] Interface controller and GPIO ownership are separated and conflict-checked.
- [x] SPI auxiliary signals such as DC/RESET are accounted for as owned GPIO resources.
- [x] UART buffering is bounded and independent of network client speed.
- [x] UART allocation agreed: UART0 exclusively for firmware debug over USB Serial/JTAG; UART1 (`uart-1`) for external API clients using explicit RX/TX pin mapping.
- [x] ESP32-C3 / Arduino-ESP32 Core 4.0.0 hardware and Arduino API capabilities verified; see `phase-3.5-core-4.0.0-verification.md`.
- [x] REST binary encoding and initial transfer/body limits agreed; Base64 is used for binary fields.
