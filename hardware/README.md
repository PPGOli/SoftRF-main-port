# Elecrow ThinkNode M1

The ThinkNode M1 is a handheld, battery-powered LoRa device built around the
Nordic nRF52840 and Semtech SX1262. It includes a GNSS receiver, a 1.54-inch
e-paper display, Bluetooth, physical controls, and an external LoRa antenna
connector. Elecrow sells it as a Meshtastic-compatible device; this repository
provides a SoftRF firmware adaptation for the same hardware.

## Purchase

[Buy the ThinkNode M1 from Elecrow](https://www.elecrow.com/thinknode-m1-meshtastic-lora-signal-transceiver-powered-by-nrf52840-with-154-screen-support-gps.html)

Choose the LoRa frequency option that matches the region where the device will
be used: 868 MHz or 915 MHz.

## Hardware specifications

| Component | Specification |
| --- | --- |
| Processor | Nordic nRF52840, 64 MHz Arm Cortex-M4F |
| RAM | 256 KB |
| Flash | 1 MB internal plus 2 MB external flash |
| LoRa radio | Semtech SX1262, up to +22 dBm transmit power |
| Frequency options | 868 MHz (EU) or 915 MHz (US) |
| GNSS | Quectel L76K; GPS, GLONASS, BeiDou, and QZSS |
| Display | 1.54-inch monochrome e-paper, 200 × 200 pixels, SSD1681 driver |
| Bluetooth | Bluetooth Low Energy / Bluetooth 5 |
| Battery | Built-in 1200 mAh rechargeable lithium battery |
| Connectors | USB-C and RP-SMA LoRa antenna connector |
| Controls | Power/backlight rotary switch, function button, page button, GPS switch, reset button |
| Other hardware | RTC, buzzer, power management, status LEDs |
| Power input | 5 V / 1 A over USB-C |
| Operating temperature | −10 °C to +50 °C |
| Enclosure and size | ABS enclosure, 82 × 51.6 × 26.3 mm |
| Weight | 81 g with enclosure |

## Documents

- [ThinkNode M1 datasheet](ThinkNode-M1-datasheet.pdf)
- [ThinkNode M1 user manual](ThinkNode-M1-User-Manual.pdf)

For SoftRF firmware downloads and installation, see the
[firmware installation guide](../software/firmware/README.md).
