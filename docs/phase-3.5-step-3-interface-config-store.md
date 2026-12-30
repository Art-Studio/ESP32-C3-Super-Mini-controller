# Phase 3.5 — Step 3: interface configuration model and NVS store

**Status:** compiled, flashed and smoke-tested on ESP32-C3 Super Mini by the user.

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
- Enabled interfaces cannot share GPIOs. Disabled records may retain a future mapping that currently overlaps another active interface; enabling still requires resource arbitration.
- Controller ownership is not restored by this step. `InterfaceResourceManager` reserves GPIO/controller resources when the configuration API is introduced.

## Boot integration

The sketch opens `bus-cfg` and loads/validates the configuration after GPIO manager initialization. It logs the result but does not start any configured interface. Invalid stored configuration is ignored in RAM and does not prevent existing GPIO/ADC/PWM services from starting.

## Persistence format

Schema version 1 stores an `interfaces` array with type-specific `pins` and `settings` objects. `INTERFACE_CONFIG_JSON_MAX_LENGTH` is 2048 bytes. Runtime UART RX data and other transient buffers are never written to NVS.

## Hardware verification reported by the user

- Firmware compiled and flashed successfully.
- Existing regression endpoints returned HTTP 200: `/api/health`, `/api/system`, `/api/gpio`, `/api/adc`, `/api/peripherals`.
- Serial Monitor confirmed:
  - `[InterfaceResources] Resource arbiter initialized.`
  - `[InterfaceConfig] Store initialized.`
  - `[InterfaceConfig] Loaded 0 interface configuration(s).`
- Existing Reset, ADC and PWM assignments restored normally.
- No I²C/SPI/UART hardware is started in this step.

The NVS store was initialized successfully and the empty configuration state was loaded as expected. CRUD persistence will be exercised in Step 4.
