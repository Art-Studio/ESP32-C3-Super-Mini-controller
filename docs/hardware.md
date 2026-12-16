# Hardware Configuration

## 1. Board

- Board: ESP32-C3 Super Mini
- Connector: USB Type-C
- Arduino IDE board profile: `ESP32C3 Dev Module`
- Tested Arduino-ESP32 Core: `4.0.0`
- Framework: Arduino Core for ESP32
- Logic voltage: 3.3 V

The board pin map is maintained in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`.

## 2. Pinout

### Left side (USB connector at the top)

| Board label | Function |
|---|---|
| 5V | 5V power |
| GND | Ground |
| 3.3V | 3.3V power |
| 4 | GPIO4 |
| 3 | GPIO3 |
| 2 | GPIO2 |
| 1 | GPIO1 |
| 0 | GPIO0 |

### Right side (USB connector at the top)

| Board label | Function |
|---|---|
| 5 | GPIO5 |
| 6 | GPIO6 |
| 7 | GPIO7 |
| 8 | GPIO8 |
| 9 | GPIO9 |
| 10 | GPIO10 |
| 20 | GPIO20 |
| 21 | GPIO21 |

## 3. GPIO hardware map

| GPIO | Function | Restriction | Recommended |
|---|---|---|---|
| GPIO0 | General-purpose GPIO / ADC1_CH0 / External Reset / Deep Sleep wake-up | Runtime-reserved by system functions | Yes when available |
| GPIO1 | General-purpose GPIO / ADC1_CH1 | Runtime-reserved while ADC monitoring is active | Yes |
| GPIO2 | General-purpose GPIO / ADC1_CH2 | Strapping pin | No |
| GPIO3 | General-purpose GPIO / ADC1_CH3 | Runtime-reserved while ADC monitoring is active | Yes |
| GPIO4 | General-purpose GPIO / ADC1_CH4 | JTAG may conflict | No |
| GPIO5 | General-purpose GPIO / ADC2_CH0 | JTAG may conflict | No |
| GPIO6 | General-purpose GPIO | JTAG may conflict | No |
| GPIO7 | General-purpose GPIO | JTAG may conflict | No |
| GPIO8 | General-purpose GPIO / Onboard LED | Strapping; may connect to onboard LED; temporarily reserved during LED test | No |
| GPIO9 | BOOT Button | Permanently reserved; normal GPIO operations disabled | No |
| GPIO10 | General-purpose GPIO | No controller system reservation | Yes |
| GPIO20 | UART0 RX | UART0 may conflict | No |
| GPIO21 | UART0 TX | UART0 may conflict | No |

GPIO11 is not exposed. GPIO12–GPIO17 are reserved for SPI flash. GPIO18–GPIO19 are used by USB Serial/JTAG.

### Restriction flags

`Pins.h` defines bit flags included in REST and WebSocket metadata:

| Flag | Value | Meaning |
|---|---:|---|
| `PIN_FLAG_STRAPPING` | 1 | Boot strapping pin |
| `PIN_FLAG_JTAG` | 2 | JTAG function |
| `PIN_FLAG_UART` | 4 | UART function |
| `PIN_FLAG_ONBOARD_LED` | 8 | Possible onboard LED connection |
| `PIN_FLAG_BOOT_BUTTON` | 16 | BOOT button function |

## 4. GPIO policy and system functions

The firmware distinguishes recommended pins, restricted pins with hardware warnings, and reserved pins unavailable for ordinary GPIO operations.

### GPIO9 — BOOT

GPIO9 is permanently reserved for BOOT. REST attempts to configure or write it return HTTP `409 Conflict` with error code `GPIO_RESERVED`.

### GPIO0 — External Software Reset and Deep Sleep wake-up

External Software Reset is enabled by default, active LOW, configured as `INPUT_PULLUP`, and uses a 50 ms debounce interval. Its state is stored in NVS (`external-reset` / `enabled`). Connect a momentary switch between GPIO0 and GND.

Deep Sleep also uses GPIO0 as an active-LOW wake-up source. The Deep Sleep manager reserves the pin and checks that the button is released before entering sleep.

### GPIO8 — onboard LED test

GPIO8 is a strapping pin and may be connected to an onboard LED. The test toggles it four times, temporarily reserves it, then returns it to input/high-impedance mode.

### GPIO10 — general-purpose GPIO

GPIO10 is available to the GPIO Manager.

### Other restricted pins

- GPIO2: boot strapping.
- GPIO4–GPIO7: JTAG functions.
- GPIO20–GPIO21: UART0 functions.

## 5. ADC channel map

The controller currently monitors two ADC1 channels:

| GPIO | ADC Unit | ADC Channel | Purpose |
|---|---|---|---|
| GPIO1 | ADC1 | ADC1_CH1 | Potentiometer 1 |
| GPIO3 | ADC1 | ADC1_CH3 | Potentiometer 2 |

The ADC manager validates this mapping against `Pins.h` during initialization.

### ADC configuration

- Resolution: 12 bits.
- Raw reading range: 0–4095.
- Attenuation: `ADC_11db`.
- Samples averaged per measurement: 16.
- Measurement interval: 100 ms.
- WebSocket notification threshold: 8 raw ADC counts.

GPIO1 and GPIO3 are runtime-reserved while ADC monitoring is active. Ordinary GPIO configuration and control are unavailable on these pins. The REST endpoint `GET /api/adc` returns the latest stored readings. WebSocket broadcasts `adc_changed` and includes ADC state in `initial_state`.

### Electrical notes

- Use 3.3 V-compatible potentiometers and circuits.
- Never apply 5 V to ADC inputs.
- A 12-bit raw range does not guarantee accurate voltage measurement across the entire 0–3.3 V range.
- Verify the actual voltage at the ADC pin with a multimeter when calibrating or evaluating measurements.
- Hardware testing showed raw readings approaching 4095 and reported voltage near 2960 mV at the upper end. This indicates possible ADC saturation; full-range voltage accuracy remains unverified.

## 6. Power management and Deep Sleep

### Wi-Fi Modem Sleep

Wi-Fi Modem Sleep is enabled by default and can be changed through REST. It is stored in NVS under `wifi-power` / `sleep_enabled`.

### Deep Sleep

Request Deep Sleep with:

```http
POST /api/system/deep-sleep
Content-Type: application/json

{"duration_seconds":300}
```

Accepted range: 1–86400 seconds. Wake-up sources are the timer and GPIO0 LOW. Before sleep, the firmware sends the HTTP response, stops HTTP, disables Wi-Fi and configures wake-up sources. Wake-up performs a normal boot.

## 7. Electrical safety

- ESP32-C3 GPIO operates at 3.3 V logic.
- Never apply 5 V directly to GPIO or ADC pins.
- Use voltage dividers or level shifters where required.
- Use suitable drivers for relays, motors and other high-current loads.
- Avoid external circuits that change strapping pin levels during reset.
- Check pin function and restriction metadata before connecting external circuits.

## 8. Verification status

- [x] Board identified and USB-C connection confirmed.
- [x] Arduino IDE compilation and Blink upload tested.
- [x] GPIO metadata returned by REST and WebSocket.
- [x] GPIO9 reservation enforced.
- [x] GPIO0 Reset and Deep Sleep wake-up tested.
- [x] GPIO10 available for ordinary GPIO use.
- [x] GPIO8 onboard LED test tested.
- [x] ADC raw readings tested on GPIO1 and GPIO3.
- [x] Independent potentiometer operation tested.
- [x] ADC operation with Wi-Fi tested.
- [x] ADC REST and WebSocket integration tested.
- [ ] ADC voltage accuracy across the full input range.
- [ ] Full electrical behavior with external GPIO loads.
- [ ] Physical GPIO input change detection and pull-up/pull-down behavior.
- [ ] PWM, I2C and SPI tested.

## 9. References

- Espressif ESP32-C3 Datasheet: https://documentation.espressif.com/esp32-c3_datasheet_en.pdf
- ESP-IDF GPIO documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html
- ESP-IDF Sleep Modes documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/system/sleep_modes.html
