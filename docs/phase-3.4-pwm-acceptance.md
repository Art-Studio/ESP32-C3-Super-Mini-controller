# Phase 3.4 — PWM hardware acceptance

**Board:** ESP32-C3 Super Mini  
**Firmware:** Arduino IDE 2.x, `ESP32C3 Dev Module`, Arduino-ESP32 Core `4.0.0`  
**Test GPIO:** GPIO10  
**Test date:** 2026-12-30  
**Status:** **ACCEPTED — implemented PWM behavior and all executed hardware checks passed.**

## 1. Verified configuration and runtime

Two PWM configurations were tested on GPIO10:

| Frequency | Resolution | Maximum duty | Result |
|---:|---:|---:|---|
| 5000 Hz | 8 bit | 256 | Passed |
| 1000 Hz | 10 bit | 1024 | Passed |

For both configurations, assignment returned HTTP `200`, runtime reported `status: running` and `pwm_valid: true`, and the reported frequency, resolution and duty range matched the requested settings.

## 2. Duty control and electrical behavior

- 8-bit duty writes at `0`, `64`, `128`, `192` and `256` were accepted.
- LED brightness increased smoothly through the Dashboard control; the connected LED responded to duty changes.
- Duty `256` was accepted as the full-scale value for 8-bit resolution in Arduino-ESP32 Core 4.0.0.
- Duty `257` was rejected with HTTP `409`; range protection worked.
- After switching to 10-bit resolution, duty `512` and `1024` were accepted. The returned runtime reported `pwm_duty: 512` / `1024` and `pwm_max_duty: 1024`.
- The final post-detach reassignment to 1000 Hz / 10-bit and duty `512` returned HTTP `200`; runtime reported `pwm_valid: true` and `pwm_duty: 512`.

## 3. Persistence and lifecycle

| Check | Observed result |
|---|---|
| Save 1000 Hz / 10-bit assignment | HTTP 200; settings stored |
| Restart via `POST /api/system/restart` | HTTP 202; restart scheduled |
| Restore after reboot | Assignment and PWM settings restored; runtime running; duty reset to 0 |
| Disable | HTTP 200; runtime stopped; `pwm_valid: false` |
| Enable | HTTP 200; runtime running again with duty 0 and 10-bit range |
| Detach | HTTP 200; `assignment: null`, `runtime: null` |
| GPIO availability after detach | GPIO10 reported unassigned and available |
| Read detached peripheral | HTTP 404 `PERIPHERAL_NOT_FOUND` |
| Reassign after detach | HTTP 200; PWM started normally and accepted duty 512 |

The disabled assignment remained configured, so GPIO availability stayed false until explicit Detach. After Detach, ownership was released and GPIO10 became available. This is the expected distinction between Disable and Detach.

## 4. Dashboard and API checks

- PWM assignment with frequency and resolution settings succeeded.
- PWM duty was adjustable from the Dashboard and the connected LED visibly responded.
- REST responses exposed `pwm_valid`, `pwm_duty`, `pwm_max_duty`, `pwm_frequency` and `pwm_resolution` consistently.
- Out-of-range duty was rejected without accepting an invalid value.

## 5. Commands used for final lifecycle verification

Run in Windows CMD (replace the address if the controller receives a different IP):

```bat
curl.exe -i -X PUT http://192.168.100.129/api/gpio/10/assignment -H "Content-Type: application/json" -d "{\"type\":\"PWM\",\"name\":\"PWM LED\",\"enabled\":true,\"settings\":{\"frequency\":1000,\"resolution\":10}}"
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/value -H "Content-Type: application/json" -d "{\"value\":512}"
curl.exe -i -X POST http://192.168.100.129/api/system/restart
curl.exe -i http://192.168.100.129/api/peripherals/gpio-10
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/enabled -H "Content-Type: application/json" -d "{\"enabled\":false}"
curl.exe -i -X PUT http://192.168.100.129/api/peripherals/gpio-10/enabled -H "Content-Type: application/json" -d "{\"enabled\":true}"
curl.exe -i -X DELETE http://192.168.100.129/api/gpio/10/assignment
curl.exe -i http://192.168.100.129/api/gpio
curl.exe -i http://192.168.100.129/api/peripherals/gpio-10
```

## 6. Scope note

The executed acceptance covered one PWM channel, two frequency/resolution configurations, duty-range validation, visible LED brightness control, NVS restoration, disable/enable, detach and reassignment. Independent operation of multiple simultaneous PWM channels was not part of the reported test run and remains an additional hardware check; it does not invalidate the single-channel acceptance recorded above.

**Phase 3.4 result:** accepted for the tested PWM implementation and lifecycle.
