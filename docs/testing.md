# Hardware Test Bench

**Platform:** ESP32-C3 Super Mini
**Test Bench Version:** 1.2
**Firmware:** ESP32-C3 Controller
**Hardware Logic:** 3.3 V

## 1. Test Equipment

| Component | Quantity | Purpose |
|---|---:|---|
| ESP32-C3 Super Mini | 1 | Main controller |
| Breadboard | 1 | Circuit prototyping |
| LEDs | 8 | GPIO and PWM testing |
| Push buttons | 3 | GPIO input and system controls |
| 10 kΩ potentiometers | 2 | ADC testing |
| 200 Ω resistors | Several | LED current limiting |
| Resistor assortment | 1 | GPIO and ADC experiments |
| Digital multimeter | 1 | Electrical measurements |
| Dupont M-M / M-F | Set | Circuit connections |
| CH341 MinProgrammer | 1 | External SPI Flash / EEPROM experiments |
| USB-C cable | 1 | Power and firmware upload |

## 2. Current GPIO Test Configuration

| GPIO | Current purpose / status |
|---|---|
| GPIO0 | External Software Reset / Deep Sleep Wake-up; system-owned while active |
| GPIO1 | ADC1_CH1 / Potentiometer 1; default ADC assignment on clean NVS, dynamically configurable |
| GPIO2 | ADC1_CH2 / GPIO; strapping warning |
| GPIO3 | ADC1_CH3 / Potentiometer 2; default ADC assignment on clean NVS, dynamically configurable |
| GPIO8 | Onboard LED test; temporary reservation |
| GPIO9 | BOOT button; permanently reserved |
| GPIO10 | General-purpose GPIO |

The authoritative board pin configuration is maintained in `config/Pins.h`. The table above describes the default test configuration. ADC assignments can be changed through Peripheral Management.

## 3. Current Test Modules

### GPIO

- [ ] OUTPUT HIGH / LOW
- [ ] INPUT
- [ ] INPUT_PULLUP
- [ ] INPUT_PULLDOWN
- [ ] Physical input change detection
- [ ] WebSocket GPIO notifications
- [ ] External load verification

### ADC

- [x] GPIO1 analog input (ADC1_CH1).
- [x] GPIO3 analog input (ADC1_CH3).
- [x] Independent potentiometer operation.
- [x] Raw ADC readings respond to potentiometer rotation.
- [x] 12-bit raw readings (0–4095).
- [x] ADC operation while Wi-Fi is connected.
- [x] ADC pin reservation through GpioManager.
- [x] REST endpoint (`GET /api/adc`).
- [x] WebSocket `adc_changed` event.
- [x] ADC data in WebSocket `initial_state`.
- [ ] Verify calibrated voltage accuracy across the full input range.

### Open-drain output

- [ ] Attach `OUTPUT_OPEN_DRAIN` to an available GPIO.
- [ ] Connect an external pull-up resistor from the GPIO to 3.3 V; do not use 5 V.
- [ ] Confirm the initial runtime command state is HIGH / RELEASED.
- [ ] Click **PULL LOW** and verify the GPIO is near GND.
- [ ] Click **RELEASE (HIGH)** and verify the GPIO rises toward 3.3 V through the external pull-up.
- [ ] Confirm the API runtime `value` is `0` while sinking and `1` while released.
- [ ] Confirm the open-drain line is not actively driven HIGH (it must be pulled up externally).
- [ ] Reboot and confirm assignment persistence and released initial state.
- [ ] Disable and detach; confirm GPIO ownership is released.
- [ ] Reassign the same GPIO as normal `OUTPUT` and verify LOW/HIGH behavior is unchanged.
- [ ] Confirm the mode is not reported as an input and is not sampled by GPIO polling.

### PWM — Phase 3.4 implementation / hardware acceptance

- [ ] Attach PWM to an available GPIO with 5000 Hz / 8-bit settings.
- [ ] Confirm runtime reports `status: running`, `pwm_valid: true`, `pwm_max_duty: 256`, `pwm_duty: 0`.
- [ ] Connect an LED through a 200–330 Ω current-limiting resistor and confirm it starts OFF.
- [ ] Set duty to 64, 128 and 192; confirm brightness increases monotonically. At 8-bit resolution the full range is 0–256 in Core 4.0.x.
- [ ] Set duty to 256; confirm full brightness. Set duty to 0; confirm OFF.
- [ ] Confirm `GET /api/peripherals` reports the new duty after each write.
- [ ] Change frequency to 1000 Hz and resolution to 10 bits; confirm `pwm_max_duty: 1024` and duty control follows the new range.
- [ ] Reject invalid frequency/resolution and duty greater than `pwm_max_duty` without changing the active configuration.
- [ ] Attach PWM on a second available GPIO and confirm both channels operate independently.
- [ ] Reboot and confirm PWM assignments/settings restore with initial duty 0.
- [ ] Disable PWM; confirm LEDC detaches and GPIO ownership is released.
- [ ] Re-enable PWM; confirm channel starts at duty 0.
- [ ] Detach PWM; confirm GPIO becomes available and can be assigned as OUTPUT.
- [ ] Confirm WebSocket `peripheral_value_changed` carries PWM duty updates.
- [ ] Confirm OUTPUT, OUTPUT_OPEN_DRAIN, ADC and Reset regressions still pass.

See [`pwm.md`](pwm.md) for API and electrical details.

### System Functions

- [x] External Software Reset
- [x] BOOT button reservation
- [x] GPIO8 LED test
- [x] Deep Sleep timer wake-up
- [x] Deep Sleep GPIO0 wake-up
- [ ] Extended physical GPIO verification

### I2C

Planned external equipment:
- SSD1306 OLED
- BME280 sensor

### SPI

Planned external equipment:
- MicroSD SPI module
- MicroSD card

## 4. Dynamic Peripheral Management acceptance test plan

These are acceptance tests for the target architecture. Do not mark them passed until the corresponding firmware is implemented and tested on the board.

### GPIO resource ownership

- [ ] An unassigned exposed GPIO is reported as available.
- [ ] GPIO9 is always rejected for user assignment.
- [ ] GPIO0 is unavailable while External Software Reset is enabled.
- [ ] GPIO0 becomes available after Reset is disabled, unless another system function owns it.
- [ ] GPIO0 is acquired by Deep Sleep preparation and released appropriately after normal boot.
- [ ] GPIO8 is temporarily unavailable during the onboard LED test and available again afterward.
- [ ] Hardware warning metadata is shown independently from reservation status.
- [ ] Two managers cannot acquire the same GPIO.
- [ ] A manager cannot release a GPIO owned by another manager.
- [ ] A failed acquisition leaves the existing owner and hardware state unchanged.

### Assignment lifecycle

- [ ] Assign GPIO1 → ADC → Potentiometer 1; verify ADC starts.
- [ ] Verify the device appears in Peripherals with type, GPIO, status, raw and voltage.
- [ ] Change GPIO1 from ADC to OUTPUT; verify ADC stops and releases GPIO1 before OUTPUT starts.
- [ ] Remove an assignment; verify the device stops and GPIO is released.
- [ ] Disable a device; verify configuration remains stored but runtime resources are released.
- [ ] Rename a device; verify the runtime registry and Dashboard update.
- [ ] Submit an unsupported type or invalid settings; verify a structured error and no partial resource claim.
- [ ] Force a peripheral startup failure; verify status `error`, not `running`.
- [ ] Force a new assignment failure; verify previous assignment is restored when possible.
- [ ] Verify safe behavior when both new startup and rollback fail.

### NVS persistence and boot restore

- [ ] Save multiple GPIO assignments and reboot.
- [ ] Verify enabled valid assignments start after reboot.
- [ ] Verify disabled assignments remain configured but stopped.
- [ ] Verify an invalid assignment does not prevent unrelated devices from starting.
- [ ] Verify missing, malformed and unsupported-version configuration is handled safely.
- [ ] Verify configuration changes are not written on every live ADC value update.
- [ ] Verify NVS save failure is reported and runtime/configuration consistency is preserved.

### REST, WebSocket and Dashboard

- [ ] Read GPIO assignment and availability through REST.
- [ ] Create, update and delete assignments through REST.
- [ ] Read the generic peripheral registry through REST.
- [ ] Receive `peripheral_added` after a successful assignment create.
- [ ] Receive `peripheral_changed` after an assignment update and enable/disable.
- [ ] Receive `peripheral_removed` after a successful assignment removal.
- [ ] Receive `peripheral_value_changed` on the first valid ADC sample, validity transition and threshold-crossing change; confirm it does not fire on every sample.
- [ ] Confirm failed persistence/start operations do not publish successful lifecycle events.
- [ ] Confirm `initial_state.data.peripherals` contains all configured assignments and runtime snapshots after connect/reconnect.
- [ ] Confirm legacy `adc_changed`, `gpio_changed` and `reset_changed` payloads remain unchanged.
- [ ] Verify the GPIO page lists physical pins and assignments.
- [ ] Verify the Peripherals page lists devices rather than raw GPIO rows.
- [ ] Verify live ADC values update without periodic REST polling.
- [ ] Verify existing Reset, Deep Sleep, GPIO and ADC functions during migration.

### Future bus peripherals

- [ ] Reject incomplete/conflicting I²C bus pin pairs.
- [ ] Verify I²C SDA/SCL are acquired and released as one bus resource.
- [ ] Verify multiple I²C devices can be represented on one bus.
- [ ] Reject incomplete/conflicting SPI bus mappings.
- [ ] Verify SPI bus signals and chip-select pins are managed without ownership conflicts.


## 5. Electrical Safety

- ESP32-C3 GPIO operates at 3.3 V logic.
- Never apply 5 V directly to GPIO or ADC inputs.
- Verify potentiometer wiring before powering the circuit.
- Use current-limiting resistors for LEDs.
- Verify external module voltage compatibility.
- Avoid unintended loading of strapping pins.

## 6. Test Results

All physical test results must be recorded separately from software implementation status. A feature marked as implemented does not automatically mean that its electrical behavior has been fully verified.

### ADC hardware observations

GPIO1 and GPIO3 were tested with two independent potentiometers.

Observed behavior:

- Both channels respond independently to potentiometer rotation.
- Raw ADC readings change across the available 12-bit range.
- ADC monitoring operates while Wi-Fi is connected.
- The ADC manager reserves both pins successfully.
- REST and WebSocket ADC integration passed the user's tests.

The reported voltage reached approximately 2960 mV while the raw reading approached 4095. This suggests that the ADC may be saturating before the full potentiometer voltage range is reached.

Voltage accuracy across the complete input range has not been verified. Do not treat the reported millivolt value as a precision measurement outside the ADC's effective measurement range.

## 7. Phase 6 Dashboard migration — browser/hardware acceptance

The updated external Dashboard is designed to exercise the generic peripheral REST and WebSocket contracts together. The implementation is present; do not mark these checks passed until they have been run against the ESP32-C3.

### Deployment

1. Upload the changed files from `web/` to the configured static host, preserving the `js/` and `js/modules/` paths.
2. Confirm the host sends CORS headers that allow the Dashboard origin to load ES modules.
3. In the controller settings page, ensure the configured CSS and JavaScript URLs point to the updated `web.css` and `web.js`.
4. Open `/dashboard`, perform a hard reload and confirm the header reports WebSocket connected.

### Initial state and GPIO assignment view

- [ ] Confirm `initial_state.data.peripherals` populates the Peripherals cards after first connect.
- [ ] Confirm physical GPIO cards show hardware warnings, reservation/owner state, current assignment and availability.
- [ ] Create an assignment on an available GPIO and verify the GPIO card updates without a page reload.
- [ ] Edit the assignment name/type and verify the GPIO and Peripherals views remain synchronized.
- [ ] Remove an assignment and verify the GPIO becomes available again when no system/legacy owner remains.
- [ ] Reconnect the browser and verify the initial snapshot restores both views.

### Peripheral WebSocket event monitor

- [ ] Create a new assignment and observe the `peripheral_added` counter and log entry.
- [ ] Rename the assignment or enable/disable it and observe `peripheral_changed`.
- [ ] Remove the assignment and observe `peripheral_removed`.
- [ ] Configure an ADC-capable GPIO, rotate the connected potentiometer and observe `peripheral_value_changed` with raw/millivolt values.
- [ ] Confirm ADC value notifications are event-driven and do not appear on every 100 ms sample.
- [ ] Confirm the event monitor retains the latest events and increments the correct per-event counters.

### Compatibility

- [ ] Confirm `gpio_changed` continues to update the GPIO view.
- [ ] Confirm `reset_changed` continues to update the System view.
- [ ] Confirm legacy `adc_changed` is still accepted as a fallback while the generic ADC card is updated by `peripheral_value_changed`.
- [ ] Confirm the Dashboard does not issue periodic GPIO/peripheral polling; REST snapshots are used on startup/reconnect and after assignment mutations, while live state uses WebSocket.


## GPIO Dashboard UI — Phase 1 verification

1. Open the dashboard and confirm the navigation contains System, GPIO,
   Network, and About; there is no separate Peripherals tab.
2. Open GPIO and confirm each pin card shows `USED`, `AVAILABLE`, or
   `RESERVED` and, where applicable, the assigned device and runtime values.
3. On an AVAILABLE pin, change type/name/enabled state. Confirm the preview
   changes immediately and the browser Network panel shows no assignment
   request until **Attach** is clicked.
4. On a USED pin, edit the fields. Confirm no request is sent until **Save**.
5. Confirm a successful Attach/Save refreshes the assignment/runtime display.
6. Confirm a failed request leaves the edited values visible and shows an error.
7. Try switching tabs or reloading with an edited form; confirm the unsaved
   changes warning appears.
8. Confirm Detach asks for confirmation and removes the assignment only after
   confirmation.
9. Confirm `/api/gpio` and `/api/peripherals` still return successful responses
   and live peripheral WebSocket updates appear in the GPIO view.



## External Reset GPIO reassignment — Phase 3.1–3.2

- [ ] `GET /api/system/reset` returns `enabled: true` and `gpio: 0` on a legacy device with no `gpio` key in `external-reset` NVS.
- [ ] `PUT /api/system/reset` with `{"enabled":true,"gpio":10}` moves Reset ownership to GPIO10; GPIO0 becomes available and GPIO10 reports owner `EXTERNAL_RESET`.
- [ ] A LOW pulse on the configured GPIO triggers a software restart after the 50 ms debounce interval.
- [ ] Attempt to move Reset to a GPIO already owned by a peripheral returns HTTP 409 and leaves the previous GPIO and runtime ownership unchanged.
- [ ] Disable Reset; confirm its selected GPIO is released and the saved GPIO number remains in `GET /api/system/reset`.
- [ ] Re-enable Reset; confirm the saved GPIO is reacquired after reboot and before user peripheral assignments are restored.
- [ ] Deep Sleep reports the configured wake GPIO and rejects scheduling when that GPIO is not wake-capable or is owned by another runtime component.
- [ ] Deep Sleep shares the configured Reset GPIO when Reset is enabled and wakes on active LOW.

## GPIO Runtime — Phase 2 verification

### ADC
- [ ] Existing GPIO1 and GPIO3 ADC readings remain live in their GPIO cards.
- [ ] Rotate each potentiometer and confirm RAW/VOLTAGE update independently.

### Assignment stability / stack regression
- [ ] Attach an OUTPUT assignment to an available GPIO (for example GPIO10).
- [ ] Confirm the PUT request returns HTTP 200 with assignment and runtime data.
- [ ] Confirm the ESP32 does not reboot and Serial Monitor shows no
      `Stack protection fault` / `Guru Meditation Error`.
- [ ] Read `/api/system` immediately after Attach and confirm uptime continues
      increasing rather than restarting.
- [ ] Repeat an assignment update, disable and detach; confirm no reset occurs.

### Digital output
- [ ] Attach an OUTPUT assignment to a safe, available GPIO with an LED and
      current-limiting resistor.
- [ ] Confirm the card shows LOW/HIGH controls only after runtime status is
      `running`.
- [ ] Click HIGH and LOW and verify the physical output with the LED or meter.
- [ ] Confirm `PUT /api/peripherals/gpio-{gpio}/value` returns success and the
      runtime value changes.
- [ ] Disable the assignment and confirm output controls disappear.

### Open-drain electrical safety

Use only a 3.3 V pull-up. Never connect an ESP32-C3 GPIO directly to 5 V.
For loads beyond the GPIO's electrical limits, use a suitable transistor or
driver stage; do not drive the load directly from the GPIO.

### Digital input
- [ ] Attach INPUT, INPUT_PULLUP or INPUT_PULLDOWN to a suitable test GPIO.
- [ ] Confirm the card reports the actual HIGH/LOW state.
- [ ] Change the physical input and confirm the card updates without reload.
- [ ] Confirm WebSocket `peripheral_value_changed` is emitted only on state
      changes, not continuously while the input is stable.

### Ownership safety
- [ ] Confirm output writes to an unassigned GPIO are rejected.
- [ ] Confirm output writes to ADC or INPUT assignments are rejected.
- [ ] Confirm disabled or stopped OUTPUT assignments cannot be controlled.
- [ ] Confirm existing Reset, Deep Sleep and ADC behavior remains operational.
