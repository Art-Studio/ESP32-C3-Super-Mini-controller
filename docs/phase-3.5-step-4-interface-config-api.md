# Phase 3.5 — Step 4: interface configuration REST API

**Scope:** REST configuration CRUD and resource reservation. This step does not initialize I²C, SPI or UART hardware and does not implement binary transfer endpoints.

## Implemented endpoints

- `GET /api/interfaces` — list configured interfaces.
- `POST /api/interfaces` — create an interface configuration.
- `GET /api/interfaces/{id}` — read one configuration.
- `PUT /api/interfaces/{id}` — replace a configuration.
- `DELETE /api/interfaces/{id}` — remove a configuration.
- `PUT /api/interfaces/{id}/enabled` — enable or disable resource reservation.

Stable IDs are `i2c-0`, `spi-0`, and `uart-1`. UART0 is not exposed.

## Request format

All create/update requests use the same shape as the NVS schema, without requiring `id` (if supplied, it must match `type`).

I²C:
```json
{
  "type": "I2C",
  "enabled": true,
  "pins": { "sda": 2, "scl": 4 },
  "settings": { "frequency_hz": 100000 }
}
```

SPI:
```json
{
  "type": "SPI",
  "enabled": false,
  "pins": { "sclk": 4, "mosi": 5, "cs": 6 },
  "settings": { "frequency_hz": 1000000, "mode": 0, "msb_first": true }
}
```

UART1:
```json
{
  "type": "UART",
  "enabled": false,
  "pins": { "tx": 2, "rx": 3 },
  "settings": { "baud_rate": 115200, "data_bits": 8, "parity": "none", "stop_bits": 1 }
}
```

Enable/disable:
```json
{ "enabled": true }
```

The pin values above are examples only. The device validates the board's exposed pins and current ownership. Do not copy an example mapping without checking GPIO availability.

## Runtime behavior

- Enabled configurations reserve their complete GPIO set atomically and reserve the corresponding controller through `InterfaceResourceManager`.
- Disabled configurations remain in NVS but do not hold GPIO/controller resources.
- Existing GPIO, ADC, PWM and system owners are not preempted.
- On boot, enabled configurations are restored after GPIO/peripheral initialization. A resource conflict is logged and the interface remains configured but unavailable.
- Create/update/enable/disable/delete are transactional at the configuration/resource level: existing interface reservations are released, the candidate set is reserved, and NVS is saved. If reservation or persistence fails, the previous reservations/configuration are restored.
- `runtime.hardware_started` is always `false` in this step. No bus peripheral is physically initialized.
- Response `runtime.status` is `reserved`, `resource_unavailable`, or `disabled`.

## Validation

- IDs are type-derived and stable.
- I²C frequency: 1–400000 Hz.
- SPI mode: 0–3; frequency must be nonzero.
- UART1 baud rate must be nonzero, data bits 5–8, stop bits 1 or 2, parity `none|even|odd`.
- Required pins must be exposed, distinct and not permanently reserved.
- Optional SPI MISO/DC/RESET may be omitted.
- Enabled interfaces may not share GPIOs.
- Existing GPIO/ADC/PWM/Reset ownership conflicts return HTTP 409.
- Configuration JSON is rejected when empty or 2048 bytes or larger.

## Request-body note

The current synchronous Arduino `WebServer` parses and allocates request bodies before route callbacks. The length check in this configuration API is an application validation check, not a hard pre-allocation memory limit. A bounded parser/body-reader is still required before implementing larger binary transaction endpoints.

## Verification

This archive has not been compiled or tested on the physical board. After applying the patch, compile and flash, then verify the existing endpoints and the new CRUD behavior. No I²C/SPI/UART hardware should start in this step.
