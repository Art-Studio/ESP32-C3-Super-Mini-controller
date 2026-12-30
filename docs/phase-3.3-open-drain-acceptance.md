# Phase 3.3 — OUTPUT_OPEN_DRAIN Hardware Acceptance

**Platform:** ESP32-C3 Super Mini  
**Status:** PASSED — hardware tests reported by the user  
**Test GPIO:** GPIO10

## Verified results

| Test | Observed result | Status |
|---|---|---|
| Open-drain assignment | HTTP 200; runtime running | PASS |
| Open-drain LOW | Runtime value 0; measured 0 V | PASS |
| Open-drain RELEASE | Runtime value 1; measured 3.3 V | PASS |
| Reboot persistence | Assignment restored; runtime running; value 1 | PASS |
| Disable | Assignment retained; runtime stopped; owner NONE | PASS |
| Detach | Assignment null; owner NONE; available true | PASS |
| Removed peripheral lookup | HTTP 404 `PERIPHERAL_NOT_FOUND` | PASS |
| Regular OUTPUT LOW/HIGH | Runtime 0/1; measured 0 V/3.3 V | PASS |
| ADC regression | GPIO1 and GPIO3 remained running with valid readings | PASS |

## REST endpoints exercised

- `PUT /api/gpio/10/assignment`
- `GET /api/gpio/10`
- `GET /api/peripherals/gpio-10`
- `PUT /api/peripherals/gpio-10/value`
- `POST /api/system/restart`
- `PUT /api/peripherals/gpio-10/enabled`
- `DELETE /api/gpio/10/assignment`
- `GET /api/peripherals`

Restart returned HTTP 202 with `Device restart scheduled`.

## ADC regression snapshot

| GPIO | Type | Status | ADC raw | Voltage |
|---|---|---|---:|---:|
| GPIO3 | ADC | running | 2126 | 1591 mV |
| GPIO1 | ADC | running | 2024 | 1517 mV |

These are test snapshot values, not a full-range calibration certification.

## Electrical safety

Open-drain HIGH was verified with an external pull-up to 3.3 V. HIGH means high-impedance/released, not actively driven HIGH. Never connect an ESP32-C3 GPIO directly to 5 V. Use a suitable driver for loads beyond GPIO electrical limits.

## Acceptance conclusion

Phase 3.3 is accepted on the tested ESP32-C3 Super Mini. Open-drain control and electrical levels, reboot persistence, disable/detach, ownership release, regular OUTPUT regression, and GPIO1/GPIO3 ADC regression passed.

Dashboard/WebSocket event behavior and full-range ADC voltage accuracy remain separate test items.
