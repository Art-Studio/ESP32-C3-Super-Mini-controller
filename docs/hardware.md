# Hardware Configuration

## 1. Board

- Board: ESP32-C3 Super Mini
- Connector: USB Type-C
- Arduino IDE board profile: `ESP32C3 Dev Module`
- Tested Arduino-ESP32 Core: `4.0.0`
- Framework: Arduino Core for ESP32
- Logic voltage: 3.3 V

The board pin map is maintained in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`. This file is the authoritative source for exposed GPIOs and hardware metadata.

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

| GPIO | Hardware functions / capabilities | Restriction or warning |
|---|---|---|
| GPIO0 | General-purpose GPIO / ADC1_CH0 / External Reset / Deep Sleep wake-up | Runtime-owned by system functions when active |
| GPIO1 | General-purpose GPIO / ADC1_CH1 | ADC-capable |
| GPIO2 | General-purpose GPIO / ADC1_CH2 | Strapping pin |
| GPIO3 | General-purpose GPIO / ADC1_CH3 | ADC-capable |
| GPIO4 | General-purpose GPIO / ADC1_CH4 | JTAG may conflict |
| GPIO5 | General-purpose GPIO / ADC2_CH0 | JTAG may conflict |
| GPIO6 | General-purpose GPIO | JTAG may conflict |
| GPIO7 | General-purpose GPIO | JTAG may conflict |
| GPIO8 | General-purpose GPIO / Onboard LED | Strapping; may connect to onboard LED; temporary LED-test use |
| GPIO9 | BOOT Button | Permanently reserved |
| GPIO10 | General-purpose GPIO | No controller system reservation |
| GPIO20 | UART0 RX | UART0 may conflict |
| GPIO21 | UART0 TX | UART0 may conflict |

GPIO11 is not exposed. GPIO12–GPIO17 are reserved for SPI flash. GPIO18–GPIO19 are used by USB Serial/JTAG.

A hardware warning is not automatically a software reservation. Dynamic Peripheral Management must expose warnings/capabilities separately from availability and active ownership. The firmware must still reject pins that are not exposed or conflict with active system functions.

## 4. System reservations and dynamic assignment policy

The target firmware uses dynamic user assignments. All exposed pins are initially unassigned, except permanent hardware reservations and pins currently owned by system functions.

### Permanent reservation

- **GPIO9 — BOOT:** always unavailable for user assignment.

### Conditional system ownership

- **GPIO0 — External Software Reset:** enabled by default in the current firmware. While enabled, GPIO0 is system-owned and unavailable to user peripherals.
- **GPIO0 — Deep Sleep:** temporarily system-owned during sleep preparation and used as an active-LOW wake source.
- **GPIO8 — onboard LED test:** temporarily system-owned while the test runs.

When a system feature releases its resource, the pin may become available again if no other owner or hardware restriction prevents use.

### Hardware warnings

- GPIO2: boot strapping.
- GPIO4–GPIO7: JTAG functions.
- GPIO8: strapping and possible onboard LED connection.
- GPIO20–GPIO21: UART0 functions.

These warnings should be visible in the GPIO configuration UI. They do not by themselves mean that the pin is permanently reserved. Assignment validation must consider the selected board capabilities and active firmware functions.

## 5. ADC channel map

The ESP32-C3 ADC-capable pins exposed by the current board configuration include:

| GPIO | ADC Unit | ADC Channel |
|---|---|---|
| GPIO0 | ADC1 | ADC1_CH0 |
| GPIO1 | ADC1 | ADC1_CH1 |
| GPIO2 | ADC1 | ADC1_CH2 |
| GPIO3 | ADC1 | ADC1_CH3 |
| GPIO4 | ADC1 | ADC1_CH4 |
| GPIO5 | ADC2 | ADC2_CH0 |

The currently implemented firmware statically monitors GPIO1 and GPIO3 as two potentiometer channels. Under the approved Dynamic Peripheral Management design, these fixed assignments will be removed. The user will assign any supported ADC-capable exposed pin to an ADC device, subject to system ownership and board restrictions.

### Current ADC implementation

- Resolution: 12 bits.
- Raw reading range: 0–4095.
- Attenuation: `ADC_11db`.
- Samples averaged per measurement: 16.
- Measurement interval: 100 ms.
- WebSocket notification threshold: 8 raw ADC counts.

GPIO1 and GPIO3 are currently runtime-reserved while the ADC manager is active. This is current behavior, not the target dynamic assignment policy.

### Electrical notes

- Use 3.3 V-compatible potentiometers and circuits.
- Never apply 5 V to ADC inputs.
- A 12-bit raw range does not guarantee accurate voltage measurement across the entire 0–3.3 V range.
- Verify the actual voltage at the ADC pin with a multimeter when calibrating or evaluating measurements.
- Hardware testing showed raw readings approaching 4095 and reported voltage near 2960 mV at the upper end. This indicates possible ADC saturation; full-range voltage accuracy remains unverified.

## 6. Future peripheral hardware

### PWM

PWM will use the ESP32-C3 LEDC peripheral. The assignment must define the output GPIO and validated settings such as frequency, resolution and duty cycle. GPIO ownership and LEDC channel/timer allocation must both be checked.

### I²C

I²C is a bus-level resource using SDA and SCL together. The configuration must treat the pair as one bus assignment, not as two unrelated GPIO peripherals. Attached I²C devices will be represented as devices connected to that bus.

### SPI

SPI is a bus-level resource using the required signal pins (typically SCLK, MOSI, MISO and one or more CS pins). The bus and chip-select assignments must be validated as a group. GPIO12–GPIO17 are reserved for flash and GPIO18–GPIO19 are used by USB Serial/JTAG on this board and must not be exposed as ordinary user pins.

## 7. Power management and Deep Sleep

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

## 8. Electrical safety

- ESP32-C3 GPIO operates at 3.3 V logic.
- Never apply 5 V directly to GPIO or ADC pins.
- Use voltage dividers or level shifters where required.
- Use suitable drivers for relays, motors and other high-current loads.
- Avoid external circuits that change strapping pin levels during reset.
- Check pin function and restriction metadata before connecting external circuits.

## 9. Verification status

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
- [ ] Dynamic GPIO assignment and owner-aware resource arbitration.
- [ ] PWM, I2C and SPI tested.

## 10. References

- Espressif ESP32-C3 Datasheet: https://documentation.espressif.com/esp32-c3_datasheet_en.pdf
- ESP-IDF GPIO documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html
- ESP-IDF Sleep Modes documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/system/sleep_modes.html
