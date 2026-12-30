# Phase 3.4 — PWM acceptance

**Firmware target:** Arduino IDE 2.x, ESP32C3 Dev Module, Arduino-ESP32 Core 4.0.0.
**Board address used in examples:** `192.168.100.129`.
**Status:** implementation delivered; compile, upload and hardware acceptance must be completed by the user.

## 1. Wiring

- Select a free, exposed GPIO. GPIO10 is used in the examples only if it is currently available.
- Connect GPIO → 200–330 Ω resistor → LED anode; connect LED cathode to GND.
- Do not connect 5 V to the GPIO. Use a transistor/MOSFET driver for loads beyond GPIO current limits.

## 2. Confirm GPIO availability

Run in Windows CMD:

```bat
curl.exe -i http://192.168.100.129/api/gpio
curl.exe -i http://192.168.100.129/api/peripherals
```

Use GPIO10 only if it is unassigned and reports `available: true`. If GPIO10 still has the previous test assignment and it is safe to remove, detach it:

```bat
curl.exe -i -X DELETE http://192.168.100.129/api/gpio/10/assignment
```

If GPIO10 is reserved or owned by a system function, choose another available exposed GPIO and replace `10` in every command below.

## 3. Attach PWM — 5 kHz / 8-bit

```bat
curl.exe -i -X PUT http://192.168.100.129/api/gpio/10/assignment -H "Content-Type: application/json" -d "{\"type\":\"PWM\",\"name\":\"PWM LED\",\"enabled\":true,\"settings\":{\"frequency\":5000,\"resolution\":8}}"
```

Read the runtime:

```bat
curl.exe -i http://192.168.100.129/api/peripherals/gpio-10
curl.exe -i http://192.168.100.129/api/peripherals
```

Expected: `status` is `running`, `pwm_valid` is `true`, `pwm_duty` is `0`, `pwm_max_duty` is `256`, `pwm_frequency` is `5000`, and `pwm_resolution` is `8`.

## 4. Duty-cycle sweep

Arduino-ESP32 Core 4.0.x uses an inclusive LEDC duty range: at 8-bit resolution, 256 is full ON (not 255).

```bat
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/value -H "Content-Type: application/json" -d "{\"value\":0}"
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/value -H "Content-Type: application/json" -d "{\"value\":64}"
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/value -H "Content-Type: application/json" -d "{\"value\":128}"
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/value -H "Content-Type: application/json" -d "{\"value\":192}"
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/value -H "Content-Type: application/json" -d "{\"value\":256}"
```

Expected: LED brightness increases monotonically; 0 is OFF and 256 is full ON. `GET /api/peripherals` reports the corresponding `pwm_duty` after each request.

Out-of-range duty must be rejected:

```bat
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/value -H "Content-Type: application/json" -d "{\"value\":257}"
```

Expected: HTTP 409; active PWM remains unchanged.

## 5. Change frequency and resolution

Update the same assignment to 1 kHz / 10-bit:

```bat
curl.exe -i -X PUT http://192.168.100.129/api/gpio/10/assignment -H "Content-Type: application/json" -d "{\"type\":\"PWM\",\"name\":\"PWM LED\",\"enabled\":true,\"settings\":{\"frequency\":1000,\"resolution\":10}}"
curl.exe -i http://192.168.100.129/api/peripherals/gpio-10
```

Expected: `pwm_frequency: 1000`, `pwm_resolution: 10`, `pwm_max_duty: 1024`, and duty resets to 0 after reconfiguration.

```bat
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/value -H "Content-Type: application/json" -d "{\"value\":1024}"
```

Expected: full ON at 100% duty.

Invalid configuration must be rejected without replacing the running assignment:

```bat
curl.exe -i -X PUT http://192.168.100.129/api/gpio/10/assignment -H "Content-Type: application/json" -d "{\"type\":\"PWM\",\"name\":\"Invalid PWM\",\"enabled\":true,\"settings\":{\"frequency\":0,\"resolution\":8}}"
```

Expected: HTTP 500 assignment failure or the structured runtime validation error; the previously stored/running configuration must remain intact. Record the exact response for review.

## 6. Multiple channels

Choose a second free GPIO and attach PWM with the same 5000 Hz / 8-bit settings. Verify both LEDs can be adjusted independently and changing one duty does not change the other. ESP32-C3 provides six LEDC channels; available timers are shared by matching frequency/resolution configurations. The attach call reports allocation/configuration failures.

## 7. Persistence and lifecycle

Before reboot, set the PWM duty to a nonzero value, then restart:

```bat
curl.exe -i -X POST http://192.168.100.129/api/system/restart
```

After the controller reconnects:

```bat
curl.exe -i http://192.168.100.129/api/peripherals
```

Expected: assignment and frequency/resolution settings persist; PWM starts at duty 0 (runtime duty is not persisted).

Disable and re-enable:

```bat
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/enabled -H "Content-Type: application/json" -d "{\"enabled\":false}"
curl.exe -i http://192.168.100.129/api/gpio
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/enabled -H "Content-Type: application/json" -d "{\"enabled\":true}"
curl.exe -i http://192.168.100.129/api/peripherals/gpio-10
```

Expected: disabled state is `stopped`, LEDC is detached and GPIO ownership released; re-enable starts PWM again at duty 0.

Detach:

```bat
curl.exe -i -X DELETE http://192.168.100.129/api/gpio/10/assignment
curl.exe -i http://192.168.100.129/api/gpio
curl.exe -i http://192.168.100.129/api/peripherals
```

Expected: assignment is removed, runtime registry no longer contains the device, and GPIO becomes available.

## 8. Dashboard and regression

- Open the Dashboard and confirm PWM frequency/resolution fields appear when PWM is selected.
- Attach PWM and confirm duty percentage, duty count, frequency and resolution are displayed.
- Move the duty slider; the request should be sent when the slider is released.
- Confirm WebSocket `peripheral_value_changed` updates the PWM runtime.
- Re-run OUTPUT LOW/HIGH, OUTPUT_OPEN_DRAIN PULL LOW/RELEASE, ADC GPIO1/GPIO3 and External Reset checks.
- Check Serial Monitor for LEDC allocation errors, watchdog resets, stack protection faults or Guru Meditation errors.

Record actual HTTP responses, LED/meter observations, board reset behavior and WebSocket observations before marking Phase 3.4 hardware acceptance complete.
