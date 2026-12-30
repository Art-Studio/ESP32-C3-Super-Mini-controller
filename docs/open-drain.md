# OUTPUT_OPEN_DRAIN

## Electrical behavior

`OUTPUT_OPEN_DRAIN` configures an ESP32-C3 GPIO as an open-drain output.

- `LOW` actively sinks current and pulls the line toward GND.
- `HIGH` releases the output transistor. The GPIO becomes high-impedance; it
  does **not** actively source 3.3 V.
- A suitable external pull-up to **3.3 V** is required for a stable HIGH level.
- Never connect an ESP32-C3 GPIO directly to 5 V.

Use a transistor or driver stage for loads beyond the GPIO's electrical limits.

## Runtime and ownership

Open-drain assignments use the existing `PERIPHERAL` owner and per-GPIO owner
ID. The mode is stored as the assignment type `OUTPUT_OPEN_DRAIN` in the
existing `devices-cfg` NVS configuration. No schema migration or new NVS
namespace is introduced.

The GPIO output latch is initialized to HIGH before/while enabling
`OUTPUT_OPEN_DRAIN`, so the initial state is released. Runtime state records
the commanded output level rather than sampling the physical pin, which may
float when no pull-up is connected.

The existing owner-aware output operation is reused:

```http
PUT /api/peripherals/gpio-{gpio}/value
Content-Type: application/json

{"value": false}
```

- `false`: pull LOW (sink).
- `true`: release (HIGH / high-impedance).

The Dashboard provides **PULL LOW** and **RELEASE (HIGH)** controls. Controls
are available only when the assignment is enabled and its runtime state is
`running`.

## Hardware acceptance checklist

1. Attach `OUTPUT_OPEN_DRAIN` to an available GPIO.
2. Connect an external pull-up resistor from that GPIO to 3.3 V.
3. Confirm the initial runtime command state is HIGH / RELEASED.
4. Send `{"value":false}` and measure a LOW level near GND.
5. Send `{"value":true}` and measure a HIGH level near 3.3 V through the
   external pull-up.
6. Confirm runtime `value` is `0` while sinking and `1` while released.
7. Reboot and confirm the assignment persists and starts released.
8. Disable and detach; confirm the GPIO owner is released.
9. Reassign the GPIO as regular `OUTPUT` and verify normal LOW/HIGH behavior.
10. Confirm Reset, ADC and existing GPIO behavior remain unaffected.

Firmware implementation is included in Phase 3.3. Hardware acceptance remains
pending until the checklist is completed on the physical board.
