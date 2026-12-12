# Hardware Configuration

## 1. Board

- Board: ESP32-C3 Super Mini
- Connector: USB Type-C
- Arduino IDE board profile: ESP32C3 Dev Module
- Framework: Arduino Core for ESP32
- Initial Blink test: Passed

The board pin map is maintained in `firmware/arduino/ESP32-C3-Controller/config/Pins.h`.
It describes the 13 GPIO pins currently exposed by the firmware.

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

## 3. GPIO Hardware Map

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
| GPIO9 | BOOT Button | Reserved; ordinary GPIO operations disabled | No |
| GPIO10 | General-purpose GPIO | None | Yes |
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

Flags can be combined. GPIO8 has value `9` (strapping + onboard LED);
GPIO9 has value `17` (strapping + BOOT button).

## 4. GPIO Policy

The firmware distinguishes:

1. **Recommended pins** — general-purpose pins without a restriction recorded
   in the current board metadata.
2. **Restricted pins** — usable GPIO pins with a hardware warning. The warning
   is shown in the Dashboard, but configuration is not automatically blocked.
3. **Reserved pins** — unavailable for ordinary GPIO operations.

GPIO9 is reserved for the BOOT function. It remains visible in the GPIO list
and Dashboard, but cannot be configured, read or written through the GPIO
manager.

The REST API rejects attempts to configure or write a reserved pin with
HTTP `409 Conflict` and error code `GPIO_RESERVED`.

Current recommended pins: GPIO0, GPIO1, GPIO3 and GPIO10.

Restricted pins:
- GPIO2: boot strapping.
- GPIO4–GPIO7: JTAG.
- GPIO8: boot strapping and possible onboard LED connection.
- GPIO20–GPIO21: UART0.

## 5. ADC

ADC channels recorded in the board map:

ADC1:
- GPIO0: ADC1_CH0
- GPIO1: ADC1_CH1
- GPIO2: ADC1_CH2
- GPIO3: ADC1_CH3
- GPIO4: ADC1_CH4

ADC2:
- GPIO5: ADC2_CH0

ADC1 is preferred for initial analog monitoring. GPIO2 and GPIO4 have
additional hardware restrictions and are marked accordingly in the Dashboard.

## 6. Electrical Safety

- ESP32-C3 GPIO operates at 3.3V logic.
- Never apply 5V directly to GPIO pins.
- Use appropriate voltage dividers or level shifters for external signals.
- Use suitable drivers for relays, motors and other high-current loads.
- Avoid external circuits that change strapping pin levels during reset.
- Check pin function and restriction metadata before connecting external
  circuits.

## 7. Verification Status

- [x] Board identified from physical photographs.
- [x] USB-C connection confirmed.
- [x] Arduino IDE compilation and Blink upload tested.
- [x] GPIO metadata returned by REST API.
- [x] GPIO metadata received in WebSocket `initial_state`.
- [x] GPIO9 reservation enforced by firmware and REST API.
- [x] Dashboard displays recommended, warning and reserved pin states.
- [ ] GPIO electrical behavior tested.
- [ ] ADC measurements tested.
- [ ] PWM tested.
- [ ] I2C tested.
- [ ] SPI tested.

## 8. References

- Espressif ESP32-C3 Datasheet:
  https://documentation.espressif.com/esp32-c3_datasheet_en.pdf

- ESP-IDF GPIO documentation:
  https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html
