# PWM peripheral — Phase 3.4

**Implementation target:** ESP32-C3 Super Mini, Arduino IDE 2.x, Arduino-ESP32 Core 4.0.0.

## Runtime implementation

PWM is executed with the Arduino-ESP32 pin-based LEDC API:

- `ledcAttach(gpio, frequency, resolutionBits)` allocates/configures an LEDC channel.
- `ledcWrite(gpio, duty)` sets the duty count.
- `ledcDetach(gpio)` releases the LEDC channel.

The channel is selected automatically by the core. ESP32-C3 provides six LEDC channels; attachment fails cleanly when the hardware channel resources cannot satisfy the request. Matching frequency/resolution configurations may share LEDC timers; distinct frequency/resolution combinations consume timer resources, so the hardware test must cover the intended combination of channels. `PeripheralManager` still acquires the GPIO through `GpioManager` before attaching LEDC and releases it only after LEDC detach. A failed attach releases the GPIO. Disable, detach, reassignment and boot restore use the same lifecycle.

## Configuration

PWM assignment `settings` are stored in the existing `devices-cfg` JSON record. No NVS schema migration is required.

```json
{
  "type": "PWM",
  "name": "LED dimmer",
  "enabled": true,
  "settings": {
    "frequency": 5000,
    "resolution": 8
  }
}
```

Defaults when omitted: 5000 Hz and 8 bits. The implementation validates frequency 1–40000 Hz and resolution 1–14 bits; the LEDC attach call remains the final hardware capability check. For Arduino-ESP32 Core 4.0.x, LEDC duty values are inclusive: `0 .. 2^resolution`. At 8 bits the range is 0–256; at 10 bits it is 0–1024. The exact maximum is 100% duty, as required by the Core 4.0.x LEDC API.

The initial duty is 0 (output low). Live duty changes are runtime-only and are not written to NVS.

## REST contract

Attach PWM:

```http
PUT /api/gpio/10/assignment
Content-Type: application/json

{"type":"PWM","name":"LED dimmer","enabled":true,"settings":{"frequency":5000,"resolution":8}}
```

Set duty (8-bit example):

```http
PUT /api/peripherals/gpio-10/value
Content-Type: application/json

{"value":128}
```

`value` is an unsigned integer duty count for PWM. For `OUTPUT` and `OUTPUT_OPEN_DRAIN`, the existing boolean contract is unchanged. Values greater than the configured maximum are rejected.

`GET /api/peripherals` includes these runtime fields for PWM:

- `pwm_valid`
- `pwm_duty`
- `pwm_max_duty`
- `pwm_frequency`
- `pwm_resolution`

WebSocket `peripheral_added`, `peripheral_changed`, `peripheral_value_changed` and `initial_state` carry the same PWM runtime fields.

## Dashboard

The GPIO assignment editor exposes frequency and resolution for PWM. The running peripheral card displays duty percentage, raw duty count, frequency and resolution, with a slider to update duty. Changes are sent on slider release, not for every pointer movement.

## Electrical notes

- ESP32-C3 GPIO is 3.3 V logic. Do not apply 5 V to a GPIO.
- Use a current-limiting resistor with an LED.
- PWM is a logic-level signal, not a power driver. Use a transistor/MOSFET driver for loads that exceed GPIO current limits.
- PWM duty 0% should be low; 100% should be continuously high. Verify actual frequency and duty with a suitable meter or oscilloscope.

## Acceptance status

The software implementation is delivered for review. It is **not hardware-accepted** until the test checklist in `docs/testing.md` has been run on the target board. In particular, LEDC allocation, multiple simultaneous channels, waveform timing and release after disable/detach require physical verification.
