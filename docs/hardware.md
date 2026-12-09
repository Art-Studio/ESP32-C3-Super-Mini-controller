# Hardware Configuration

## 1. Board

- Board: ESP32-C3 Super Mini
- Connector: USB Type-C
- Arduino IDE board profile: ESP32C3 Dev Module
- Framework: Arduino Core for ESP32
- Initial Blink test: Passed

The physical board has the following exposed pins.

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

## 3. GPIO Restrictions

| GPIO | Hardware function / restriction |
|---|---|
| GPIO0 | ADC1_CH0 |
| GPIO1 | ADC1_CH1 |
| GPIO2 | ADC1_CH2, strapping pin |
| GPIO3 | ADC1_CH3 |
| GPIO4 | ADC1_CH4, JTAG |
| GPIO5 | ADC2_CH0, JTAG |
| GPIO6 | JTAG |
| GPIO7 | JTAG |
| GPIO8 | Strapping pin, may be connected to onboard LED |
| GPIO9 | Strapping pin, commonly used by BOOT button |
| GPIO10 | General-purpose GPIO |
| GPIO11 | Not exposed on this board |
| GPIO12-GPIO17 | Reserved for SPI flash |
| GPIO18-GPIO19 | USB Serial/JTAG |
| GPIO20 | UART0 RX |
| GPIO21 | UART0 TX |

## 4. Initial GPIO Policy

The firmware must distinguish between:

- Standard GPIO pins.
- GPIO pins with hardware restrictions.
- GPIO pins reserved for internal hardware functions.
- GPIO pins not exposed on the board.

Restricted pins must be clearly identified in the web interface.

The initial default GPIO selection should avoid:

- GPIO2, GPIO8 and GPIO9 because of boot strapping.
- GPIO4-GPIO7 because of JTAG.
- GPIO20-GPIO21 because of UART0.
- GPIO12-GPIO19 because of flash and USB functions.

Restricted pins may be enabled later through explicit advanced configuration.

## 5. ADC

ADC1 channels:

- GPIO0: ADC1_CH0
- GPIO1: ADC1_CH1
- GPIO2: ADC1_CH2
- GPIO3: ADC1_CH3
- GPIO4: ADC1_CH4

ADC2:

- GPIO5: ADC2_CH0

ADC1 is preferred for initial analog monitoring.

GPIO2 and GPIO4 have additional hardware restrictions and must be marked accordingly.

## 6. Electrical Safety

- ESP32-C3 GPIO operates at 3.3V logic.
- Never apply 5V directly to GPIO pins.
- Use appropriate voltage dividers or level shifters for external signals.
- Use suitable drivers for relays, motors and other high-current loads.
- Avoid external circuits that change strapping pin levels during reset.

## 7. Verification Status

- [x] Board identified from physical photographs.
- [x] USB-C connection confirmed.
- [x] Arduino IDE compilation and Blink upload tested.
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
