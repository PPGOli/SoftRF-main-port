# Build SoftRF for ThinkNode M1

The ThinkNode M1 build uses the Adafruit nRF52 Arduino core and the PCA10056
board target with S140 v6. The same setup is used by the automated
[ThinkNode M1 firmware workflow](../../../.github/workflows/thinknode-m1.yml).

## Arduino CLI build

Install Arduino CLI, Python 3, and the Adafruit nRF52 core and packaging tool:

```sh
python -m pip install adafruit-nrfutil==0.5.3.post16 intelhex
arduino-cli core update-index \
  --additional-urls https://adafruit.github.io/arduino-board-index/package_adafruit_index.json
arduino-cli core install adafruit:nrf52@1.7.0 \
  --additional-urls https://adafruit.github.io/arduino-board-index/package_adafruit_index.json
arduino-cli lib install 'Adafruit BusIO@1.17.4'
arduino-cli lib install 'Adafruit Unified Sensor@1.2.0'
```

Compile from the repository root:

```sh
arduino-cli compile \
  --fqbn adafruit:nrf52:pca10056:softdevice=s140v6,debug=l0 \
  --libraries software/firmware/source/libraries \
  --warnings none \
  software/firmware/source/SoftRF/SoftRF.ino
```

For installation, use the [ThinkNode M1 firmware instructions](../README.md).
