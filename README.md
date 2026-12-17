# SoftRF for Elecrow ThinkNode M1

This repository contains the ThinkNode M1 adaptation of SoftRF, a radio-based
proximity awareness system for general aviation. The firmware targets the
Nordic nRF52840 (PCA10056) in the Elecrow ThinkNode M1.

![Elecrow ThinkNode M1](software/firmware/documentation/thinknode-m1.webp)

## Firmware

Download the current firmware from the [SoftRF-MB-Thinknode-M1 Releases](https://github.com/PPGOli/SoftRf-MB-Thinknode-M1/releases).
For OO214, choose the UF2 package for USB drag-and-drop installation. The HEX
package is for SWD programmers. Firmware binaries are distributed as releases,
not stored in this source repository.

See [installation instructions](software/firmware/README.md) and the
[ThinkNode M1 datasheet](hardware/ThinkNode-M1-datasheet.pdf) and
[user manual](hardware/ThinkNode-M1-User-Manual.pdf). Build instructions are in
[software/firmware/source/README.md](software/firmware/source/README.md).

## ThinkNode M1 controls

The P1.07 function button does not rotate display pages on a single press. In
radar view, a short press zooms in and a double press zooms out. The P1.10 page
button switches pages.

The wind page estimates wind direction and speed while circling. It derives
airspeed from GPS ground speed and the wind estimate; it does not use an
airspeed sensor. `AS~` marks estimated airspeed, `MSL` is GPS altitude above
mean sea level, and `AGE` is the estimate age in minutes.

## Project resources

- [SoftRF user guide](software/firmware/documentation/SoftRF_MB_user_guide.txt)
- [SoftRF Settings Configurator](https://skysignals.app/skysignalsapp/mysoftrf/) — view device status and change settings over Bluetooth LE or USB.
- [SoftRF community discussion](https://groups.google.com/g/softrf_community)

## License

This project is distributed under the GNU General Public License, version 3 or
later. See [LICENSE](LICENSE) for details.
