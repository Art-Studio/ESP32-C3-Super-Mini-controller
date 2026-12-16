# Hardware Test Bench

**Platform:** ESP32-C3 Super Mini  
**Test Bench Version:** 1.1  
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
| GPIO0 | External Software Reset / Deep Sleep Wake-up | Implemented and tested |
| GPIO1 | ADC1_CH1 / Potentiometer 1 | ADC implemented; reserved while ADC manager is active |
| GPIO2 | ADC1_CH2 / GPIO | Restricted |
| GPIO3 | ADC1_CH3 / Potentiometer 2 | ADC implemented; reserved while ADC manager is active |
| GPIO8 | Onboard LED test | Implemented and tested |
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

### PWM

- [ ] LED brightness control
- [ ] Duty-cycle adjustment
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
