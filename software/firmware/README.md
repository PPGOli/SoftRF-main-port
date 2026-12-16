# ThinkNode M1 firmware installation

Download the firmware package from the [SoftRF-MB-Thinknode-M1 Releases](https://github.com/PPGOli/SoftRf-MB-Thinknode-M1/releases)
and unzip it. Use the UF2 package for the normal USB update. The HEX package is
for a SWD programmer.

## Install with USB

1. Connect the ThinkNode M1 to the computer with USB.
2. Double-click the device's RESET button to enter its bootloader.
3. Wait for the ThinkNode M1 bootloader drive to appear.
4. Copy the extracted `.uf2` firmware file to that drive. The drive disappears
   while the device restarts.

If the bootloader drive does not appear, consult the
[ThinkNode M1 user manual](../../hardware/ThinkNode-M1-User-Manual.pdf) and
[datasheet](../../hardware/ThinkNode-M1-datasheet.pdf).

For source compilation, see the [build instructions](source/README.md).
