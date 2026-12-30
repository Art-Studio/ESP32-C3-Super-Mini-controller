# Phase 3.5 — Step 2: interface resource arbitration foundation

**Scope:** introduce the controller/GPIO resource arbitration layer only. This is not an I²C, SPI or UART hardware implementation.

## Repository baseline

Inspected `main` before preparing this step. Relevant baseline:
- `GpioManager.h` contains `GpioOwner::INTERFACE`, `acquirePins()` and `releasePins()`.
- `PeripheralManager` remains the owner of existing single-GPIO peripheral assignments.
- The sketch initializes the existing managers from `setup()` and runs them from the main loop.
- No interface REST routes, WebSocket events or NVS interface configuration are added in this step.

## New resource manager

`ControllerInterfaceResourceManager` is a separate layer for bus/interface resources. It does not extend `PeripheralManager` and does not represent an interface as a single-GPIO peripheral.

Responsibilities:
- reserve a hardware controller independently from GPIO ownership;
- reserve the interface's complete GPIO set through `GpioManager`;
- use stable resource IDs: `i2c-0`, `spi-0`, `uart-1`;
- reject a duplicate resource ID or an already-reserved controller;
- commit the controller reservation only after atomic GPIO acquisition succeeds;
- release the GPIO set before clearing the controller reservation;
- retain the controller reservation if exact-owner GPIO release fails.

Controller identity is fixed by the approved ESP32-C3 model:
- `i2c-0` → I²C controller 0;
- `spi-0` → general-purpose SPI controller 2;
- `uart-1` → UART controller 1.

UART0 is not a valid resource definition. It remains reserved for firmware debug/CLI on USB Serial/JTAG. UART1 must later be initialized with explicit RX/TX GPIO arguments; Core defaults GPIO18/GPIO19 must not be used.

## Sketch integration

The archive includes the complete updated `ESP32-C3-Controller.ino`:
1. it includes `modules/InterfaceResourceManager.h`;
2. declares one global `ControllerInterfaceResourceManager`;
3. calls `interfaceResourceManager.begin(gpioManager)` immediately after `gpioManager.begin()`.

This only initializes the arbiter. It does not reserve any pins or start a bus at boot, so existing GPIO/ADC/PWM behavior remains unchanged.

## Deliberate non-goals

- No I²C `Wire`, SPI `SPI`, or UART `Serial1` initialization.
- No interface config persistence or NVS namespace yet.
- No REST/WebSocket exposure.
- No transaction serialization/execution layer yet.
- No guessed default pin mappings.
- No changes to `PeripheralManager` or its existing assignment schema.

## Documentation corrections / authoritative decisions

The following older statements are superseded by the approved architecture:
- Any instruction to acquire GPIO20/GPIO21 for an external `uart-0` is obsolete. External API access is UART1 (`uart-1`) only.
- `Serial` remains the firmware debug/CLI stream; the required build settings are USB CDC On Boot = Enabled and USB Mode = Hardware CDC and JTAG.
- The old roadmap's unchecked “owner-aware GPIO acquisition and release” item is stale: the current `GpioManager` implements owner-aware single-pin operations and atomic multi-pin acquire/release.
- The old roadmap's Phase 9 wording about integrating bus devices with `PeripheralRegistry` is not the approved design. I²C/SPI/UART are independent interface resources, not device-specific peripheral assignments.

The original verification document's GPIO ownership section must be read with the corrections above. The source-level Core 4.0.0 API findings and agreed transfer/body limits remain unchanged.

## Verification status

This step has not been compiled in the user's Arduino IDE and has not been flashed to hardware. The existing REST regression checks should remain unchanged. Successful compilation will validate header integration; no new interface endpoint is expected in this step.
