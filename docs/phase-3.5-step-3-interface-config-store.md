# Phase 3.5 — Step 3: interface configuration model and NVS store

**Scope:** introduce a separate persistent schema for the three generic interface resources. This step does not initialize bus hardware and does not expose REST routes.

## Architecture

- New NVS namespace: `bus-cfg`.
- Existing `devices-cfg` namespace and peripheral assignment schema remain untouched.
- Stable interface IDs are derived from type: `i2c-0`, `spi-0`, `uart-1`.
- At most one record of each interface type is stored.
- Fixed-size C++ records are used; no runtime buffers or received bytes are persisted.
- Optional SPI MISO/DC/RESET pins are omitted from JSON when not configured.
- UART0 is not representable. Only UART1 can be stored.

## Validation

- Every required GPIO must be exposed by the current `Pins.h`, not permanently reserved, and unique within its interface.
- Optional SPI GPIOs are validated when present.
- I²C frequency is constrained to 400 kHz maximum.
- SPI mode must be 0–3; frequency must be nonzero.
- UART baud must be nonzero, data bits 5–8, and stop bits 1 or 2.
- Enabled interfaces cannot share GPIOs. Disabled records may retain a future mapping that currently overlaps another active interface; enabling still requires resource arbitration in a later runtime step.
- Controller ownership is not restored here. `InterfaceResourceManager` will reserve GPIO/controller resources only when runtime initialization is implemented.

## Boot integration

The sketch opens `bus-cfg` and loads/validates the configuration after GPIO manager initialization. It logs the result but does not start any configured interface yet. Invalid stored configuration is ignored in RAM and does not prevent existing GPIO/ADC/PWM services from starting.

## Persistence format

Schema version 1 stores an `interfaces` array with type-specific `pins` and `settings` objects. `INTERFACE_CONFIG_JSON_MAX_LENGTH` is 2048 bytes. Runtime UART RX data and other transient buffers are never written to NVS.

## Verification status

This step has not yet been compiled or flashed. After updating the repository, compile and flash, then run the existing REST regression commands. No new API route is expected.
