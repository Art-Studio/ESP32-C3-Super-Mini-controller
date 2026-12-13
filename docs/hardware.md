# Hardware Configuration

## 1. Board

- Board: ESP32-C3 Super Mini
- Connector: USB Type-C
- Arduino IDE board profile: `ESP32C3 Dev Module`
- Tested Arduino-ESP32 Core: `4.0.0`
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
| GPIO0 | General-purpose GPIO / ADC1_CH0 / External Reset / Deep Sleep wake-up | Runtime-reserved by system functions | Yes when available |
| GPIO1 | General-purpose GPIO / ADC1_CH1 | None | Yes |
| GPIO2 | General-purpose GPIO / ADC1_CH2 | Strapping pin | No |
| GPIO3 | General-purpose GPIO / ADC1_CH3 | None | Yes |
| GPIO4 | General-purpose GPIO / ADC1_CH4 | JTAG may conflict | No |
| GPIO5 | General-purpose GPIO / ADC2_CH0 | JTAG may conflict | No |
| GPIO6 | General-purpose GPIO | JTAG may conflict | No |
| GPIO7 | General-purpose GPIO | JTAG may conflict | No |
| GPIO8 | General-purpose GPIO / Onboard LED | Strapping; may connect to onboard LED; temporarily reserved during LED test | No |
| GPIO9 | BOOT Button | Permanently reserved; normal GPIO operations disabled | No |
| GPIO10 | General-purpose GPIO | No controller system reservation | Yes |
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

## 4. GPIO policy and system functions

The firmware distinguishes:

1. **Recommended pins** — general-purpose pins without a restriction recorded in the current board metadata.
2. **Restricted pins** — usable GPIO pins with a hardware warning. The Dashboard displays the warning, but configuration is not automatically blocked.
3. **Reserved pins** — unavailable for ordinary GPIO operations while a hardware or runtime reservation applies.

### GPIO9 — BOOT

GPIO9 is permanently reserved for the BOOT function. It remains visible in REST and Dashboard metadata but cannot be configured, read or written through the GPIO manager. REST attempts to configure or write it return HTTP `409 Conflict` with error code `GPIO_RESERVED`.

### GPIO0 — External Software Reset and Deep Sleep wake-up

GPIO0 is shared by two system features.

**External Software Reset**

- Enabled by default.
- State stored in NVS namespace `external-reset`, key `enabled`.
- Active LOW, configured as `INPUT_PULLUP`.
- Debounce interval: `50 ms`.
- A stable LOW input requests `ESP.restart()`.
- When enabled, GPIO0 is runtime-reserved and cannot be used as an ordinary GPIO.
- When disabled, GPIO0 is released for ordinary GPIO use.

Connect a momentary switch between GPIO0 and GND to request a software restart. Do not apply 5 V to GPIO0.

**Deep Sleep wake-up**

- GPIO0 is configured as an active-LOW wake-up source.
- Connect a momentary button between GPIO0 and GND.
- The Deep Sleep manager reserves GPIO0 before configuring wake-up, regardless of the External Software Reset setting.
- GPIO0 uses `INPUT_PULLUP` during the transition.
- The controller checks that the button is released before entering sleep. If the input is LOW, sleep entry is rejected.
- Pressing the button while the controller is asleep wakes the ESP32-C3 and starts a normal boot sequence.

The same physical button can serve both functions because the controller is in a different operating state when the pin is used for reset versus wake-up.

### GPIO8 — onboard LED test

GPIO8 is a strapping pin and may be connected to an onboard LED depending on board revision.

The Dashboard provides a test that toggles GPIO8 four times. During the test:

- The manager checks that GPIO8 is not configured or reserved.
- GPIO8 is temporarily reserved.
- The pin is configured as output only for the test.
- On completion, the pin is returned to input/high-impedance mode and released.

Avoid external circuits that change GPIO8's strapping level during reset.

### GPIO10 — general-purpose GPIO

GPIO10 is not used by External Software Reset in the current firmware and is available to the GPIO Manager.

### Other restricted pins

- GPIO2: boot strapping.
- GPIO4–GPIO7: JTAG functions.
- GPIO20–GPIO21: UART0 functions.

Current recommended pins in the board metadata include GPIO1, GPIO3 and GPIO10. GPIO0 is conditionally available when External Software Reset is disabled and Deep Sleep is not being prepared.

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

## 6. Power management and Deep Sleep

### Wi-Fi Modem Sleep

Wi-Fi Modem Sleep is enabled by default and can be changed in the Dashboard or REST API.

- API: `GET /api/system/wifi-sleep`
- Update: `PUT /api/system/wifi-sleep`
- NVS namespace: `wifi-power`
- NVS key: `sleep_enabled`
- Default: `true`

This mode reduces Wi-Fi power consumption while maintaining the station connection. It is not the same as Deep Sleep.

### Deep Sleep

Deep Sleep is requested with a duration in seconds:

```http
POST /api/system/deep-sleep
Content-Type: application/json

{"duration_seconds":300}
```

Accepted range: 1–86400 seconds.

Wake-up sources:

- Timer, using the requested duration.
- GPIO0 LOW, using a button connected to GND.

Before sleep, the firmware sends the HTTP response, stops the HTTP server, disables Wi-Fi and configures the wake-up sources. On wake-up, the ESP32-C3 performs a normal boot; Wi-Fi reconnects and the Dashboard becomes available again.

Deep Sleep does not preserve the previous runtime execution state. Persistent settings are restored from NVS during normal initialization.

## 7. Electrical safety

- ESP32-C3 GPIO operates at 3.3 V logic.
- Never apply 5 V directly to GPIO pins.
- Use appropriate voltage dividers or level shifters for external signals.
- Use suitable drivers for relays, motors and other high-current loads.
- Avoid external circuits that change strapping pin levels during reset.
- Check pin function and restriction metadata before connecting external circuits.
- For the GPIO0 reset/wake button, connect the switch between GPIO0 and GND; do not drive the pin above its permitted voltage.

## 8. Verification status

- [x] Board identified from physical photographs.
- [x] USB-C connection confirmed.
- [x] Arduino IDE compilation and Blink upload tested.
- [x] GPIO metadata returned by REST API.
- [x] GPIO metadata received in WebSocket `initial_state`.
- [x] GPIO9 reservation enforced by firmware and REST API.
- [x] GPIO0 runtime reservation toggles with External Software Reset.
- [x] GPIO0 can be released when External Software Reset is disabled.
- [x] GPIO10 available for ordinary GPIO use.
- [x] Dashboard displays recommended, warning and reserved pin states.
- [x] External Software Reset on GPIO0 tested.
- [x] Wi-Fi Modem Sleep setting tested.
- [x] GPIO8 onboard LED test tested.
- [x] Deep Sleep timer wake-up tested.
- [x] Deep Sleep GPIO0 button wake-up tested.
- [x] Normal boot and Wi-Fi reconnection after Deep Sleep tested.
- [ ] Full electrical behavior tested with external GPIO loads.
- [ ] Physical GPIO input change detection tested with external signal wiring.
- [ ] `INPUT_PULLUP` and `INPUT_PULLDOWN` electrical behavior tested.
- [ ] ADC measurements tested.
- [ ] PWM tested.
- [ ] I2C tested.
- [ ] SPI tested.

## 9. References

- Espressif ESP32-C3 Datasheet: https://documentation.espressif.com/esp32-c3_datasheet_en.pdf
- ESP-IDF GPIO documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/peripherals/gpio.html
- ESP-IDF Sleep Modes documentation: https://docs.espressif.com/projects/esp-idf/en/stable/esp32c3/api-reference/system/sleep_modes.html
