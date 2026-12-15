# Hardware Test Bench

**Platform:** ESP32-C3 Super Mini  
**Test Bench Version:** 1.0  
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

## 2. GPIO Test Configuration

| GPIO | Purpose | Status |
|---|---|---|
| GPIO0 | External Software Reset / Deep Sleep Wake-up | Implemented |
| GPIO1 | ADC1_CH1 / GPIO | Planned |
| GPIO2 | ADC1_CH2 / GPIO | Restricted |
| GPIO3 | ADC1_CH3 / GPIO | Planned |
| GPIO8 | Onboard LED test | Implemented |
| GPIO9 | BOOT button | Reserved |
| GPIO10 | General-purpose GPIO / PWM | Available |

The authoritative pin configuration is maintained in `config/Pins.h`.

## 3. Test Modules

### GPIO

- [ ] OUTPUT HIGH / LOW
- [ ] INPUT
- [ ] INPUT_PULLUP
- [ ] INPUT_PULLDOWN
- [ ] Physical input change detection
- [ ] WebSocket GPIO notifications
- [ ] External load verification

### ADC

- [ ] GPIO1 analog input
- [ ] GPIO3 analog input
- [ ] Potentiometer voltage measurement
- [ ] ADC raw value verification
- [ ] Voltage conversion
- [ ] Measurement stability
- [ ] Wi-Fi interference evaluation

### PWM

- [ ] LED brightness control
- [ ] Duty Cycle adjustment
- [ ] Frequency adjustment
- [ ] Multiple PWM channels
- [ ] PWM stability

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

## 4. Electrical Safety

- ESP32-C3 GPIO operates at 3.3 V logic.
- Never apply 5 V directly to GPIO or ADC inputs.
- Verify potentiometer wiring before powering the circuit.
- Use current-limiting resistors for LEDs.
- Verify external module voltage compatibility.
- Avoid unintended loading of strapping pins.

## 5. Test Results

All physical test results must be recorded separately from software implementation status.

A feature marked as implemented does not automatically mean its electrical behavior has been fully verified on the Hardware Test Bench.