# Phase 3.5 — Step 1: atomic multi-pin GPIO ownership

**Scope:** introduce the ownership primitive required by interface resources. This step does not initialize I²C, SPI or UART hardware and does not add REST/WebSocket endpoints.

## Changes

- Added `GpioOwner::INTERFACE` as a distinct owner category.
- Added `gpioOwnerToString(GpioOwner::INTERFACE)`.
- Added `acquirePins(gpios, count, owner, ownerId)`.
  - Rejects null/empty/oversized lists and `GpioOwner::NONE`.
  - Validates every GPIO is exposed, not permanently reserved, unique, currently unowned and not configured.
  - Changes ownership only after the complete list passes validation.
  - Failure leaves every pin unchanged.
- Added `releasePins(gpios, count, owner, ownerId)`.
  - Validates the complete unique list against the exact owner category and owner ID.
  - Failure releases no pins.
  - Success resets every pin to `INPUT`, clears ownership and emits ownership-change notifications.

The existing single-pin methods and owner-aware GPIO operations remain unchanged. Interface ownership is not yet connected to `PeripheralManager` or hardware drivers.

## Important board note

`Pins.h` exposes GPIO0–10, GPIO20 and GPIO21. GPIO9 is permanently reserved. GPIO20/21 have UART0 warnings but are not permanently reserved. UART1 defaults GPIO18/19 are not exposed. This step does not choose UART1 pins; that must be done explicitly in the UART resource implementation.

## Windows CMD acceptance checks

After flashing the updated firmware, first verify the existing REST baseline:

```bat
curl.exe -i http://192.168.100.129/api/health
curl.exe -i http://192.168.100.129/api/gpio
curl.exe -i http://192.168.100.129/api/adc
curl.exe -i http://192.168.100.129/api/peripherals
curl.exe -i http://192.168.100.129/api/system
```

Then verify the existing runtime controls still work using the same GPIO/ADC/Reset/PWM tests already accepted in earlier phases. No new HTTP endpoint is introduced in this step.

## Internal acceptance criteria for the next implementation step

- [x] Full-set validation occurs before ownership mutation.
- [x] Duplicate GPIOs are rejected.
- [x] Permanently reserved and unexposed GPIOs are rejected.
- [x] Partial acquisition cannot occur.
- [x] Partial release cannot occur.
- [x] Release requires exact owner category and owner ID.
- [ ] Compile with Arduino-ESP32 Core 4.0.0.
- [ ] Hardware regression tests passed.

**Status:** source change prepared; compilation and hardware acceptance remain pending.
