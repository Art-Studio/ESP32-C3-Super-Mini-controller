# Phase 3.5 — Step 2: interface resource arbitration foundation

**Status:** compiled, flashed and regression-checked by the project owner.

## Repository baseline

- `GpioManager.h` contains `GpioOwner::INTERFACE`, `acquirePins()` and `releasePins()`.
- `PeripheralManager` remains responsible for existing single-GPIO peripheral assignments.
- The sketch initializes the independent interface resource arbiter after `gpioManager.begin()`.

## Implemented

`ControllerInterfaceResourceManager` is a separate layer for bus/interface resources. It does not extend `PeripheralManager` and does not represent an interface as a single-GPIO peripheral.

- Reserves a hardware controller independently from GPIO ownership.
- Reserves the complete interface GPIO set through `GpioManager`.
- Uses stable resource IDs: `i2c-0`, `spi-0`, `uart-1`.
- Rejects duplicate IDs and already-reserved controllers.
- Commits controller reservation only after atomic GPIO acquisition succeeds.
- Releases GPIOs before clearing the controller reservation.
- Retains controller reservation if exact-owner GPIO release fails.

Controller mapping:
- `i2c-0` → I²C controller 0.
- `spi-0` → general-purpose SPI controller 2.
- `uart-1` → UART controller 1.

UART0 remains reserved for firmware debug/CLI over USB Serial/JTAG. UART1 must later use explicit RX/TX GPIO arguments; Core defaults GPIO18/GPIO19 must not be used.

## Owner-reported regression results

The owner compiled/flashed the firmware and reported HTTP 200 for:
- `GET /api/health`
- `GET /api/system`
- `GET /api/gpio`
- `GET /api/adc`
- `GET /api/peripherals`

The responses preserved the existing health, system, GPIO ownership, ADC and peripheral state. No new interface endpoints were expected in Step 2.

## Deliberate non-goals

- No I²C `Wire`, SPI `SPI`, or UART `Serial1` initialization.
- No interface config persistence in Step 2.
- No REST/WebSocket exposure.
- No transaction execution layer.
- No guessed default pin mappings.
- No changes to `PeripheralManager` or its existing assignment schema.
