# Phase 3.5 — ESP32-C3 hardware and Arduino Core capability verification

**Status:** hardware capability review completed; no firmware implementation included.

**Target:** ESP32-C3 Super Mini, Arduino IDE 2.x, Arduino-ESP32 Core 4.0.0 (based on ESP-IDF 6.1.1).

## 1. Verified controller resources

| Interface | ESP32-C3 hardware | Application availability | Phase 3.5 consequence |
|---|---|---|---|
| I²C | One I²C controller/interface | One `TwoWire` bus (`Wire`) for this target | One configurable I²C interface resource; do not design multiple independent I²C controllers. |
| SPI | SPI0 and SPI1 are used for flash/cache; SPI2 is the general-purpose controller | One general-purpose SPI controller | One configurable SPI bus resource. SPI0/SPI1 must not be exposed as user buses. |
| UART | UART0 and UART1 | UART0 is currently used by the firmware console when Arduino `Serial` maps to UART0; UART1 is the initial user-facing UART | Reserve UART0 for diagnostics and expose UART1 first. Revisit UART0 only if the firmware console is deliberately moved to USB CDC and verified on the selected board profile. |

The ESP32-C3 datasheet specifies two UART interfaces, SPI0/SPI1 for flash access, SPI2 as the general-purpose SPI controller, and one I²C bus interface. The selected target's `HardwareSerial` API exposes `Serial1` when `SOC_UART_NUM > 1`.

## 2. GPIO routing and board constraints

The ESP32-C3 GPIO matrix allows peripheral input signals to be routed from GPIO pins and peripheral output signals to be routed to GPIO pins. Arduino-ESP32 exposes pin remapping for `Wire`, `SPIClass` and `HardwareSerial`.

The repository's `config/Pins.h` exposes GPIO0–GPIO10 and GPIO20–GPIO21. The following remain unavailable or constrained according to the current project policy:

- GPIO9 is permanently reserved for BOOT.
- GPIO12–GPIO17 are used by SPI flash and are not exposed.
- GPIO18–GPIO19 are used by USB Serial/JTAG and are not exposed.
- GPIO0 may be occupied by the default External Reset assignment.
- GPIO1 and GPIO3 may be occupied by the default ADC assignments.
- GPIO2 and GPIO8 are strapping pins; GPIO4–GPIO7 have JTAG-related warnings.
- GPIO20/GPIO21 are the default UART0 RX/TX pins in the board metadata. UART1 can be routed through the GPIO matrix to other suitable exposed pins, subject to exclusive GPIO ownership.

All signal pins, including SPI CS/DC/RESET and optional UART flow-control signals, must be acquired through the project's central GPIO ownership path. Pin validity must be evaluated against the live resource map, not merely against the chip's GPIO matrix capability.

## 3. Arduino-ESP32 Core 4.0.0 API surface

The Core 4.0.0 API surface supports the intended transport model:

### I²C (`Wire` / `TwoWire`)

- `TwoWire::begin(sda, scl, frequency)` initializes the bus with explicit pins and clock.
- `beginTransmission(address)`, `write(...)`, `endTransmission(stopBit)` support write transactions and stop control.
- `requestFrom(address, length, stopBit)` supports reads and repeated-start style combined operations where the controller/API sequence permits it.
- `setTimeOut(...)` and `setBufferSize(...)` provide timeout and buffer controls.
- The initial implementation must use the single available controller and must not assume `Wire1` exists on ESP32-C3.

### SPI (`SPIClass`)

- `SPIClass::begin(sck, miso, mosi, ss)` supports explicit signal pin mapping; a write-only bus can omit MISO when the implementation deliberately supports it.
- `SPISettings(frequency, bitOrder, mode)` plus `beginTransaction()` / `endTransaction()` provides per-transaction settings.
- `transferBytes()` supports full-duplex transfers; `writeBytes()` supports write-only payloads.
- The general-purpose hardware controller is SPI2 only. CS should be managed explicitly by the interface manager unless hardware CS is deliberately selected and validated.

### UART (`HardwareSerial`)

- `Serial1` is available on the ESP32-C3 target when the SoC UART count is greater than one.
- `HardwareSerial::begin(baud, config, rxPin, txPin)` configures UART1 with explicit GPIO routing.
- `setPins(rx, tx, cts, rts)`, `setRxBufferSize(...)`, `setTxBufferSize(...)`, `available()`, `read()` and `write(...)` support the required bidirectional stream.
- UART reception must be drained by firmware independently of HTTP/WebSocket clients; REST reads a bounded software RX buffer.

## 4. Initial resource policy

1. Expose exactly one I²C resource (`i2c-0`) backed by `Wire`.
2. Expose exactly one SPI resource (`spi-0`) backed by SPI2.
3. Expose UART1 initially (`uart-1`). Keep UART0 reserved for the existing `Serial` console/diagnostics path until a separate USB CDC migration is designed and verified.
4. Keep controller IDs stable; do not encode GPIO numbers in interface IDs.
5. Reserve each interface's complete GPIO set atomically. SPI auxiliary signals such as CS/DC/RESET are part of the SPI resource's GPIO set.
6. Serialize I²C and SPI transactions per controller. UART RX buffering must be bounded and non-blocking with respect to network clients.
7. A controller being physically present does not mean all pins are available: current GPIO, ADC, Reset, BOOT and system ownership rules remain authoritative.

## 5. Still to decide before implementation

The following are API-contract decisions, not hardware uncertainties:

- Binary JSON payload encoding: Base64 is recommended for SPI/UART payloads; byte arrays remain easier to inspect but produce larger JSON bodies.
- Exact request/body and transfer limits for SPI, I²C and UART.
- UART RX overflow policy (drop-oldest or drop-newest) and notification cadence.
- Whether the first SPI API exposes one CS target per SPI resource (recommended for the initial version).
- Whether I²C supports only 7-bit addresses initially (recommended; 10-bit addressing can be added explicitly later).

No pin defaults or transfer-size limits are approved by this document. They must be set in the implementation contract after considering the HTTP server body handling, RAM use and expected display update workload.

## 6. Sources

- Espressif, *ESP32-C3 Series Datasheet*, Connectivity Interface sections: https://documentation.espressif.com/ESP32-C3_Datasheet_en.pdf
- Espressif, *ESP32-C3 Technical Reference Manual*, GPIO Matrix: https://espressif.com/sites/default/files/documentation/esp32-c3_technical_reference_manual_en.pdf
- ESP-IDF, ESP32-C3 GPIO and GPIO Matrix documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html
- Arduino-ESP32 Core, `Wire.h`: https://github.com/espressif/arduino-esp32/blob/master/libraries/Wire/src/Wire.h
- Arduino-ESP32 Core, `SPI.h`: https://github.com/espressif/arduino-esp32/blob/master/libraries/SPI/src/SPI.h
- Arduino-ESP32 Core, `HardwareSerial.h`: https://github.com/espressif/arduino-esp32/blob/master/cores/esp32/HardwareSerial.h
- Arduino-ESP32 4.0.0 release (based on ESP-IDF 6.1.1): https://github.com/espressif/arduino-esp32/releases/tag/4.0.0
