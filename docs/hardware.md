# Hardware Configuration

## 1. Board

- Board: ESP32-C3 Super Mini
- Connector: USB Type-C
- Arduino IDE board profile: `ESP32C3 Dev Module`
- Framework: Arduino Core for ESP32
- Logic voltage: 3.3 V

The board pin map is maintained in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`. It describes the 13 GPIO pins currently exposed by the firmware.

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
| GPIO0 | General-purpose GPIO / ADC1_CH0 | None | Yes |
| GPIO1 | General-purpose GPIO / ADC1_CH1 | None | Yes |
| GPIO2 | General-purpose GPIO / ADC1_CH2 | Strapping pin | No |
| GPIO3 | General-purpose GPIO / ADC1_CH3 | None | Yes |
| GPIO4 | General-purpose GPIO / ADC1_CH4 | JTAG may conflict | No |
| GPIO5 | General-purpose GPIO / ADC2_CH0 | JTAG may conflict | No |
| GPIO6 | General-purpose GPIO | JTAG may conflict | No |
| GPIO7 | General-purpose GPIO | JTAG may conflict | No |
| GPIO8 | General-purpose GPIO / Onboard LED | Strapping; may connect to onboard LED | No |
| GPIO9 | BOOT Button | Permanently reserved; normal GPIO operations disabled | No |
| GPIO10 | General-purpose GPIO | Runtime-reserved while External Software Reset is enabled | Yes when available |
| GPIO20 | UART0 RX | UART0 may conflict | No |
| GPIO21 | UART0 TX | UART0 may conflict | No |

Other chip GPIOs are not exposed as general-purpose pins by this board map:

- GPIO11 is not exposed on this board.
- GPIO12–GPIO17 are reserved for SPI flash.
- GPIO18–GPIO19 are used by USB Serial/JTAG.

### Restriction flags

`Pins.h` defines bit flags included in REST and WebSocket metadata:

| Flag | Value | Meaning |
|---|---:|---|
| `PIN_FLAG_STRAPPING` | 1 | Boot strapping pin |
| `PIN_FLAG_JTAG` | 2 | JTAG function |
| `PIN_FLAG_UART` | 4 | UART function |
| `PIN_FLAG_ONBOARD_LED` | 8 | Possible onboard LED connection |
| `PIN_FLAG_BOOT_BUTTON` | 16 | BOOT button function |

Flags can be combined. GPIO8 has value `9` (strapping + onboard LED); GPIO9 has value `17` (strapping + BOOT button).

## 4. GPIO policy

The firmware distinguishes:

1. **Recommended pins** — general-purpose pins without a restriction recorded in the current board metadata.
2. **Restricted pins** — usable GPIO pins with a hardware warning. The Dashboard displays the warning, but configuration is not automatically blocked.
3. **Reserved pins** — unavailable for ordinary GPIO operations.

### GPIO9 — BOOT

GPIO9 is permanently reserved for the BOOT function. It remains visible in REST and Dashboard metadata but cannot be configured, read or written through the GPIO manager. REST attempts to configure or write it return HTTP `409 Conflict` with error code `GPIO_RESERVED`.

### GPIO10 — External Software Reset

GPIO10 is a general-purpose pin when External Software Reset is disabled. External Software Reset is enabled by default and stored in NVS.

While enabled:

- GPIO10 is runtime-reserved by `ControllerGpioManager`.
- The pin is configured as `INPUT_PULLUP`.
- A stable LOW input after a 50 ms debounce interval requests `ESP.restart()`.
- REST and WebSocket metadata identify the pin as `External Software Reset` and `reserved: true`.
- Normal GPIO configuration and read/write operations are unavailable.

When the feature is disabled, GPIO10 is released and can be configured as a normal GPIO. The Dashboard or `PUT /api/system/reset` can change this setting.

To request a restart with an external switch, connect GPIO10 to GND through a momentary switch. The input is active LOW. Do not apply 5 V to GPIO10.

### Other restricted pins

- GPIO2: boot strapping.
- GPIO4–GPIO7: JTAG functions.
- GPIO8: boot strapping and possible onboard LED connection.
- GPIO20–GPIO21: UART0 functions.

Current recommended pins in the board metadata: GPIO0, GPIO1, GPIO3 and GPIO10. GPIO10 is only available for general-purpose use while External Software Reset is disabled.

## 5. ADC channel map

ADC channels recorded in the board map:

ADC1:
- GPIO0: ADC1_CH0
- GPIO1: ADC1_CH1
- GPIO2: ADC1_CH2
- GPIO3: ADC1_CH3
- GPIO4: ADC1_CH4

ADC2:
- GPIO5: ADC2_CH0

ADC monitoring is not yet implemented in the controller firmware. GPIO2 and GPIO4 have additional hardware restrictions; GPIO5 also has a JTAG-related restriction.

## 6. Electrical safety

- ESP32-C3 GPIO operates at 3.3 V logic.
- Never apply 5 V directly to GPIO pins.
- Use appropriate voltage dividers or level shifters for external signals.
- Use suitable drivers for relays, motors and other high-current loads.
- Avoid external circuits that change strapping pin levels during reset.
- Check pin function and restriction metadata before connecting external circuits.
- For the GPIO10 reset input, use a switch to GND; do not drive the pin above its permitted voltage.

## 7. Verification status

- [x] Board identified from physical photographs.
- [x] USB-C connection confirmed.
- [x] Arduino IDE compilation and Blink upload tested.
- [x] GPIO metadata returned by REST API.
- [x] GPIO metadata received in WebSocket `initial_state`.
- [x] GPIO9 reservation enforced by firmware and REST API.
- [x] GPIO10 runtime reservation toggles with External Software Reset.
- [x] GPIO10 can be configured when External Software Reset is disabled.
- [x] Dashboard displays recommended, warning and reserved pin states.
- [x] External Software Reset and software restart behavior tested.
- [ ] Full electrical behavior tested with external GPIO loads.
- [ ] Physical GPIO input change detection tested with external signal wiring.
- [ ] `INPUT_PULLUP` and `INPUT_PULLDOWN` electrical behavior tested.
- [ ] ADC measurements tested.
- [ ] PWM tested.
- [ ] I2C tested.
- [ ] SPI tested.

## 8. References

- Espressif ESP32-C3 Datasheet: https://documentation.espressif.com/esp32-c3_datasheet_en.pdf
- ESP-IDF GPIO documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html
