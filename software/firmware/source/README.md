# SoftRF firmware build instructions

* [NodeMCU](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#nodemcu)<br>
* [ESP32](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#esp32)<br>
* [Raspberry Pi](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#raspberry-pi)<br>
* [CC13X0](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#cc13x0)<br>
* [STM32](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#stm32)<br>
* [ASR650x](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#asr650x)<br>
* [nRF52840](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#nrf52840)<br>
* [SAMD21](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#samd21)<br>
* [RP2040](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#rp2040)<br>
* [RA4M1](https://github.com/lyusupov/SoftRF/edit/master/software/firmware/source#ra4m1)<br>
* [RP2350](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#rp2350)<br>
* [Luckfox Lyra](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#luckfox-lyra)<br>
* [nRF54L15](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source#nrf54l15)<br>

<br>

## NodeMCU

1. Follow [these official instructions](https://github.com/esp8266/Arduino#installing-with-boards-manager)
  to install Arduino IDE and latest Arduino ESP8266 Core
2. Become familiar with IDE and **NodeMCU** by building and uploading of a basic **Blink** sketch:<br>

    _File_ -> _Examples_ -> _ESP8266_ -> _Blink_ <br>

    then<br>

    _Sketch_ -> _Upload_

3. When you are done with the lesson, close your **Arduino** application
4. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
5. create **Arduino** sub-directory
6. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

7. start **Arduino** application again
8. open **SoftRF** sketch from _File_ -> _Open_ menu
9. Select _Tools_ -> _Board_ -> _NodeMCU_ _1.0_
10. in _Tools_ -> _lwIP Variant_  -> _v2 Higher Bandwidth_
11. _Sketch_ -> _Upload_

<br>

## ESP32

1. Follow [these official instructions](https://github.com/espressif/arduino-esp32/blob/master/docs/source/installing.rst)
  to install Arduino IDE and a **certain version** of Arduino ESP32 Core<!--[**stable** Arduino ESP32 Core](https://github.com/espressif/arduino-esp32/releases/tag/1.0.5) (1.0.5)--><br>
    For **ESP32**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**1.0.5**](https://github.com/espressif/arduino-esp32/releases/tag/1.0.5)<br>
    For **ESP32-S2**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**2.0.9**](https://github.com/espressif/arduino-esp32/releases/tag/2.0.9)<br>
    For **ESP32-S3**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**2.0.9**](https://github.com/espressif/arduino-esp32/releases/tag/2.0.9)<br>
    For **ESP32-C3**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**2.0.9**](https://github.com/espressif/arduino-esp32/releases/tag/2.0.9)<br>
    For **ESP32-C6**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**3.0.7**](https://github.com/espressif/arduino-esp32/releases/tag/3.0.7)<br>
    For **ESP32-P4**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**3.3.13**](https://github.com/espressif/arduino-esp32/releases/tag/3.3.13)<br>
    For **ESP32-C5**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**3.3.13**](https://github.com/espressif/arduino-esp32/releases/tag/3.3.13)<br>
    For **ESP32-S31**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**4.0.0**](https://github.com/espressif/arduino-esp32/releases/tag/4.0.0)<br>

2. Become familiar with IDE and **DoIt ESP32 DevKit** by building and uploading of a basic **Blink** sketch:<br>
```
int ledPin = 2; // use pin 14 for TTGO T-Beam rev.05 or higher   

void setup()
{
    pinMode(ledPin, OUTPUT);
    Serial.begin(115200);
}

void loop()
{
    Serial.println("Hello, world!");
    digitalWrite(ledPin, HIGH);
    delay(500);
    digitalWrite(ledPin, LOW);
    delay(500);
}
```

3. When you are done with the lesson, close your **Arduino** application
4. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
5. create **Arduino** sub-directory
6. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

7.  For **ESP32-S3**:<br>
    [Install](https://github.com/h2zero/NimBLE-Arduino#arduino-installation) **specific version 1.4.3 of NimBLE library** from [this location](https://github.com/h2zero/NimBLE-Arduino/releases/tag/1.4.3)
8. start **Arduino** application again
9. open **SoftRF** sketch from _File_ -> _Open_ menu
10. For **ESP32**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _ESP32_ _Dev_ _Module_<br>
    For **ESP32-S2**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _ESP32-S2_ _Dev_ _Module_<br>
    For **ESP32-S3**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _ESP32-S3_ _Dev_ _Module_<br>
    For **ESP32-C3**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _ESP32-C3_ _Dev_ _Module_<br>
    For **ESP32-C5**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _ESP32-C5_ _Dev_ _Module_<br>
    For **ESP32-C6**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _ESP32-C6_ _Dev_ _Module_<br>
    For **ESP32-P4**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _ESP32-P4_ _Dev_ _Module_<br>
    For **ESP32-S31**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _ESP32-S31_ _Dev_ _Module_<br>
11. Select _Tools_ -> _Flash_ _Mode_ ->  _DIO_
12. For **ESP32**:<br>
    For **ESP32-S2**:<br>
    For **ESP32-S3**:<br>
    For **ESP32-C3**:<br>
    For **ESP32-C6**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Flash_ _Size_ ->  _4MB_<br>
    For **ESP32-C5**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Flash_ _Size_ ->  _8MB_<br>
    For **ESP32-P4**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Flash_ _Size_ ->  _16MB_<br>
13. For **ESP32**:<br>
    For **ESP32-S2**:<br>
    For **ESP32-S3**:<br>
    For **ESP32-C3**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Partition_ _Scheme_ ->  _Minimal_ _SPIFFS_<br>
    For **ESP32-C5**:<br>
    For **ESP32-C6**:<br>
    For **ESP32-P4**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Partition_ _Scheme_ ->  _No_ _FS_ _4MB_ _(2MB_ _APP_ _x2)_<br>
14. For **ESP32**:<br>
    For **ESP32-S2**:<br>
    For **ESP32-S3**:<br>
    For **ESP32-C3**:<br>
    For **ESP32-C5**:<br>
    For **ESP32-C6**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Flash_ _Frequency_ ->  _80MHz_<br>
    For **ESP32-P4**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Flash_ _Frequency_ ->  _40MHz_<br>
15. For **ESP32**:<br>
    For **ESP32-S2**:<br>
    For **ESP32-S3**:<br>
    For **ESP32-C3**:<br>
    For **ESP32-C5**:<br>
    For **ESP32-C6**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _CPU_ _Frequency_ ->  _80MHz_<br>
    For **ESP32-P4**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _CPU_ _Frequency_ ->  _40MHz_<br>
16. Select _Tools_ -> _PSRAM_ ->  _Enabled_
17. _Sketch_ -> _Upload_

<br>

## Raspberry Pi

Although CLI application's source code for Raspberry Edition is located [at the same place](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source)<br>
and is shared with other SoftRF platforms - build instructions for the code are different.

This build has to be done on a Raspberry Pi host.<br>
A known good Raspbian OS version that fits for this purpose is "Stretch".<br>
Make sure that basic development packages (such as: binutils, g++, GNU make & etc) are installed.<br>

1. transfer full content of **SoftRF** and **libraries** GitHub folders into a temporary build directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<your path>``/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<your path>``/libraries <br>

2. change directory on ``<your path>``/SoftRF and execute **make** as follows:<br>

```
pi@raspberrypi: $ make pi
(cd ../libraries/bcm2835/src/../ ; ./configure ; make)
checking for a BSD-compatible install... /usr/bin/install -c
checking whether build environment is sane... yes
checking for a thread-safe mkdir -p... /bin/mkdir -p
checking for gawk... no

< ... skipped ... >
```

As a result of the build, two program binaries will become created:
- **SoftRF** - the program code designed to work with Raspberry Pi's primary SPI bus (SPI 0);
- **SoftRF-aux** - the same program but to run over auxiliary SPI bus (SPI 1).

<br>

## CC13X0

[Energia](http://energia.nu/download/) IDE has to be pre-installed first.<br>

1. open ``<Home>`` directory
2. create **Energia** sub-directory
3. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Energia/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Energia/libraries <br>

4. start **Energia** application
5. open **SoftRF** sketch from _File_ -> _Open_ menu
6. [install support](http://energia.nu/guide/boards/) for TI CC13XX familiy with _Tools_ -> _Board_ ->  _Boards_ _Manager..._
7. Select _Tools_ -> _Board_ ->  _LaunchPad_ _w/_ _CC1310_ _EMT_ _(48MHz)_
8. Select _Tools_ -> _Port_ ->  ``<your XDS110 port device name>``
9. Select _Tools_ -> _Programmer_ ->  _dslite_
10. try to build and upload using _Sketch_ -> _Upload_

10a. or, to build the firmware using shell prompt, do:

```
$ make cc
energia --verify --verbose-build SoftRF.ino
Picked up JAVA_TOOL_OPTIONS:
Loading configuration...
Initializing packages...
Preparing boards...
Verifying...

< ... skipped ... >
```

11a. inspect **/tmp** directory and sub-folders, take **SoftRF.ino.elf** file and use it with TI's **Uniflash** or **Flash Programmer 2**.<br>


12a. (Optional) if you want to use [**cc2538-bsl.py**](https://github.com/JelmerT/cc2538-bsl) tool to put the firmware into flash memory of CC1310 IC via **boot loader**, run **make ihex**:

```
$ make ihex

< ... skipped ... >
``` 

<br>

## STM32

You will need to have an ST-LINK/V2 USB adapter connected in order to put the firmware into your hardware's flash memory.<br>

1. Follow these official instructions [Version 1.x](https://github.com/stm32duino/Arduino_Core_STM32/tree/1.9.0#getting-started) or [Version 2.x](https://github.com/stm32duino/Arduino_Core_STM32/tree/2.4.0#getting-started)
  to install Arduino IDE and **certain version** of Arduino STM32 Core -<!-- [latest **stable** Arduino STM32 Core](https://github.com/stm32duino/Arduino_Core_STM32/releases/tag/1.9.0) (1.9.0) --><br>
    For **S76G**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**1.9.0**](https://github.com/stm32duino/Arduino_Core_STM32/releases/tag/1.9.0)<br>
    For **STM32F103C8** "Blue Pill":&nbsp;&nbsp;&nbsp;[**1.9.0**](https://github.com/stm32duino/Arduino_Core_STM32/releases/tag/1.9.0)<br>
    For **STM32F103C8** Ebyte E80:&nbsp;&nbsp;&nbsp;[**1.9.0**](https://github.com/stm32duino/Arduino_Core_STM32/releases/tag/1.9.0)<br>
    For **STM32WLE5**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**2.4.0**](https://github.com/stm32duino/Arduino_Core_STM32/releases/tag/2.4.0)<br>
    For **STM32WL55**:&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;[**2.4.0**](https://github.com/stm32duino/Arduino_Core_STM32/releases/tag/2.4.0)<br>

2. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
3. create **Arduino** sub-directory
4. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

5. start **Arduino** application
6. open **SoftRF** sketch from _File_ -> _Open_ menu
7. For **S76G**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _Nucleo_64_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ _part_ _number_ ->  _Nucleo_ _L073RZ_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _U(S)ART_ _support_ ->  _Enabled_ _(no_ _generic_ _'Serial')_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _USB_ _support_ _(if available)_ ->  _CDC_ _(generic_ _'Serial'_ _supersede_ _U(S)ART)_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _USB_ _speed_ _(if available)_ ->  _Low/Full_ _Speed_<br>
    For **STM32WLE5**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _Generic_ _STM32WL_ _series_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ _part_ _number_ ->  _Generic_ _WLE5CCUx_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _U(S)ART_ _support_ ->  _Enabled_ _(generic_ _'Serial')_<br>
    For **STM32WL55**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _Generic_ _STM32WL_ _series_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ _part_ _number_ ->  _Generic_ _WL55CCUx_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _U(S)ART_ _support_ ->  _Enabled_ _(generic_ _'Serial')_<br>
    For **STM32F103C8** "Blue Pill":<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _Generic_ _STM32F1_ _series_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ _part_ _number_ ->  _BluePill_ _F103CB_ _(or_ _C8_ _with_ _128k)_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _U(S)ART_ _support_ ->  _Enabled_ _(generic_ _'Serial')_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _USB_ _support_ _(if available)_ ->  _CDC_ _(no_ _generic_ _'Serial')_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _USB_ _speed_ _(if available)_ ->  _Low/Full_ _Speed_<br>
    For **STM32F103C8** Ebyte E80:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ ->  _Generic_ _STM32F1_ _series_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ _part_ _number_ ->  _BluePill_ _F103CB_ _(or_ _C8_ _with_ _128k)_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _U(S)ART_ _support_ ->  _Enabled_ _(generic_ _'Serial')_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _USB_ _support_ _(if available)_ ->  _None_<br>
8. Select _Tools_ -> _Optimize_ ->  _Smallest_ _(-Os_ _default)_<br>
9. Select _Tools_ -> _C_ _Runtime_ _library_ ->  _Newlib_ _Nano_ _(default)_
10. For **S76G "Dongle"**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Upload_ _method_ ->  _STM32CubeProgrammer_ _(DFU)_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Port_ ->  ``<your Dongle's DFU device name>``<br>
    For **STM32WLE5**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Upload_ _method_ ->  _STM32CubeProgrammer_ _(SWD)_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Port_ ->  ``<your ST-LINK/V2 port device name>``<br>
    For **STM32WL55**:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Upload_ _method_ ->  _STM32CubeProgrammer_ _(Serial)_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Port_ ->  ``<your Serial port device name>``<br>
    For **S76G "SkyWatch"** or **STM32F103C8** "Blue Pill" or **STM32F103C8** Ebyte E80:<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Upload_ _method_ ->  _STM32CubeProgrammer_ _(SWD)_<br>
    &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Port_ ->  ``<your ST-LINK/V2 port device name>``<br>
11. try to build and upload using _Sketch_ -> _Upload_

<br>

## ASR650x

1. Follow [these official instructions](https://heltec-automation-docs.readthedocs.io/en/latest/cubecell/quick_start.html)
  to install Arduino IDE and [latest **stable** Heltec CubeCell (ASR650X) Arduino Support](https://github.com/HelTecAutomation/ASR650x-Arduino/releases/tag/V1.4.0) (1.4.0)
2. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
3. create **Arduino** sub-directory
4. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

5. start **Arduino** application
6. open **SoftRF** sketch from _File_ -> _Open_ menu
7. Select _Tools_ -> _Board_ ->  _CubeCell-GPS_ _(_ _HTC-AB02S_ _)_
8. Select _Tools_ -> _LORAWAN_AT_SUPPORT_ ->  _OFF_
9. Select _Tools_ -> _LORAWAN_RGB_ ->  _DEACTIVE_
10. Select _Tools_ -> _LORAWAN_CLASS_ ->  _CLASS_A_
11. Select _Tools_ -> _LORAWAN_ADR_ ->  _OFF_
12. Select _Tools_ -> _LORAWAN_NETMODE_ ->  _ABP_
13. Select _Tools_ -> _LORAWAN_Net_Reservation_ ->  _OFF_
14. Select _Tools_ -> _LORAWAN_UPLINKMODE_ ->  _UNCONFIRMED_
15. Select _Tools_ -> _LoRaWan_ _Debug_ _Level_ ->  _None_
16. Select _Tools_ -> _LORAWAN_REGION_ ->  _REGION_EU433_
17. Select _Tools_ -> _Port_ ->  ``<your CubeCell port device name>``
18. try to build and upload using _Sketch_ -> _Upload_

<br>

## nRF52840

1. Follow [these official instructions](https://github.com/adafruit/Adafruit_nRF52_Arduino#recommended-adafruit-nrf52-bsp-via-the-arduino-board-manager)
  to install Arduino IDE and [latest **stable** Arduino Core for Adafruit Bluefruit nRF52 Boards](https://github.com/adafruit/Adafruit_nRF52_Arduino/releases/tag/1.3.0) (1.3.0)
2. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
3. create **Arduino** sub-directory
4. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

5. start **Arduino** application
6. open **SoftRF** sketch from _File_ -> _Open_ menu
7. Select _Tools_ -> _Board_ ->  _Nordic_ _nRF52840DK_ _(PCA10056)_
8. Select _Tools_ -> _Bootloader_ ->  _0.3.2_  _SoftDevice_  _s140_  _6.1.1_
9. Select _Tools_ -> _Debug_ ->   _Level_ _0_  _(Release)_
10. Select _Tools_ -> _Port_ ->  ``<your nRF52840 port device name>``
11. try to build and upload using _Sketch_ -> _Upload_

### Experimental MB port

BasicMAC remains the default M1 SX1262 driver. An experimental RadioLib 7.7.1
driver can be selected for M1 builds with the compiler flag
`-DSOFTRF_M1_RADIOLIB` (for Arduino CLI,
`--build-property 'compiler.cpp.extra_flags=-DSOFTRF_M1_RADIOLIB'`).
It supports the experimental FLARM, OGNTP, ADS-L, PAW and FANET paths and
rejects other primary protocols. This is a development build only: RF
interoperability, transmit power, reception, and protocol-switching latency
have not been measured on an M1. Unlike the fork's modified RadioLib, this
version performs full radio initialization when switching between FSK and
LoRa, which may miss time slots. Do not use it for flight or collision warnings.

The nRF52 SX1262 port is incomplete and has not been validated on hardware.
Do not rely on it for collision avoidance. Combined FLARM/ADS-L reception is
experimental. The optional extra FLARM/ADS-L mode is also experimental and
additional recording features are not yet ported.
FLR V7 interoperability with SoftRF-MB is not yet verified around time-slot
boundaries or on air. M1 V7 transmissions include an experimental ground-track
turn estimate and circling indication based on fresh GNSS course samples.
M1 reception retains the V7 turn rate, circling direction, receive time,
airborne state and relay indication for future
trajectory prediction. Fork-style ownship, V7 traffic and closest-approach
projections, source/freshness filtering, alarm-level mapping and per-target
hysteresis and ownship circling averages are host-tested and connected to the
M1 legacy-alarm setting. Circling estimates ignore the first two full turns of
a thermal and require opposing ground-speed observations before they are used.
The upstream alarm interface has no separate "close" level, so the fork's
close level remains silent. The fork setting `alarm,3` (Latest) maps to the
M1 legacy-alarm evaluator. Collision warnings, source priority and sound
output have not been validated on M1 hardware or on air; do not rely on this
port for collision avoidance.
In this mode, direct FLARM, ADS-L, PAW and OGN reports take
precedence over ADS-B for five seconds, and known direct UAT reports take
precedence over TIS-B until the entry expires. Source priority does not infer
whether an unclassified 1090 report or FANET report was relayed.
In New Zealand the upstream and SoftRF-MB frequency plans also
differ (869.250 MHz versus 869.200 MHz for FLR/OGNTP/ADS-L).

The primary RF protocol is configured with the existing `$PSRFC` interface.
The experimental alternate protocol can be queried with `$PSRFM,?*49` and set
with `$PSRFM,1,<number>,<extra>*<checksum>`. Protocol values are 0 (FLR;
FLARM V7 on the M1 build),
1 (OGNTP), 5 (FANET), 7 (ADS-L), 10 (PAW), and 255 (disabled). Set `extra`
to 1 to enable the fork-style extra FLARM/ADS-L mode, or 0 to disable it.
For example, `$PSRFM,1,255,0*45` selects a single protocol and
`$PSRFM,1,5,1*43` selects FANET plus the extra mode.
Omitting `extra` preserves its current setting.
Send the sentence with CRLF; setting it stores the configuration and restarts.
On the M1, `$PSRFM` queries work but its writes are rejected. Experimental
`$PSRFS` writes are available when external flash was not detected and a
validated EEPROM backup was restored, or when valid file-backed settings are
loaded and USB is physically disconnected. The device advertises
`config_transaction,1` in its settings listing; compatible clients must send
`$PSRFS,0,txn_count,<number>` before the individual writes and `$PSRFC,SAV`
after them. Incomplete, duplicate, unsupported, or invalid transactions are
rejected. Other M1 storage states remain read-only. A file-backed save uses
the same guarded file transaction and recovery procedure as the button editor.
The device reboots after saving; reconnect and read back to check the result.
Supported display settings, including the default view and team ID, are
reported and can participate in these transactions. Wind and Settings
view numbers are translated between the fork and newer UI.
GDL90 and D1090 output destinations can also be set to off, USB or Bluetooth.
As in the fork, NMEA output is disabled if it shares a destination with either.
These outputs and their configuration have not been validated on M1 hardware.
FNF `#SYC AIRMODE` accepts 0 (automatic) or 1 (forced airborne); invalid
values return `#FNR ERR,22,Bad airmode` without changing the current mode.
The primary `nmea_g` mask accepts off, `01`, and `03`, mapping enabled values
to the upstream GNSS output; `nmea_t` accepts off, `01`, and `03`, mapping
enabled values to PFLAA/PFLAU. The secondary destination accepts off, USB, or
Bluetooth. Its independent masks support basic GGA/RMC (`nmea2_g,01`),
PFLAA/PFLAU (`nmea2_t,01`), and PGRMZ, LK8EX1 and wind (`nmea2_s`, bits
`01`, `02` and `08`). Other secondary masks and bits remain unsupported. The
secondary stream is disabled when it shares a destination with the primary
stream, GDL90 or D1090. The supplied settings leave its masks at zero. These
secondary outputs and their persistence have not been validated on hardware.
The experimental `gn_to_gp` setting converts forwarded basic GGA/RMC talker
IDs to GP and updates their checksums. It defaults to off for older backups;
its output and persistence require physical-device validation.
On the M1, switching display pages clears to white with a partial refresh,
holds it for half a second, and then draws the new page. The result remains to
be verified on the physical panel, including whether ghosting accumulates
between full refreshes. The D67 manufacturer's general guidance recommends
periodic full updates after partial updates; these may flash black.

The experimental M1 settings page has a button editor. Double-click MODE on
Settings to enter it. Click MODE for the next field, click the other button
to change its value (double-click it to go backwards), and hold MODE to
cancel. At the final ACTION page, choose CANCEL, REVIEW or SAVE with the other
button and confirm with MODE. Invalid combinations are rejected. The editor
changes aircraft type, primary and alternate protocols, region, alarm, units,
orientation and identity; unsupported relay settings are not changed.

File-backed settings can only be saved with USB physically disconnected.
MSC is disabled during the save and remains unavailable until reboot. The
original file is preserved while a candidate is written, checked byte for
byte and parsed before installation. If a save reports an error, reboot and
inspect the USB storage; RF transmission is inhibited until a valid settings
snapshot is loaded. `m1edit.tmp` and `m1edit.bak` are reserved recovery
filenames and must not be used for other files. If either is present at boot,
TX is inhibited. Copy `settings.txt`, `m1edit.tmp` and `m1edit.bak`, if
present, to a computer before changing anything. To roll back, restore
`m1edit.bak` as `settings.txt` if it exists; otherwise keep the original
`settings.txt`. Remove the recovery files only after preserving and checking
the desired settings, safely eject the drive, and reboot. An unmountable
external flash also inhibits TX instead of silently falling back to EEPROM.

On an M1 with no external flash and a valid EEPROM backup, the editor uses the
verified EEPROM save path instead. Bluetooth disconnects during this save.
After a file-backed save, MODE reboots the device; TX stays inhibited until
then. An EEPROM save reboots immediately after verification. The editor and its
recovery procedure have not yet been verified on physical hardware.
The M1 LED GPIO patterns follow the fork: blue indicates GNSS fix, red
indicates USB storage writes, and the separate power channel indicates USB
power or blinks for low battery. The physical LED behavior and polarity require
confirmation on the device.
The primary `nmea_s` mask supports PGRMZ (`01`), LK8EX1 (`02`), and wind (`08`)
independently; other sensor bits are rejected. Sensor availability depends on
the hardware and valid measurements. This mask and its EEPROM migration
remain untested on hardware.
The M1 NMEA traffic export applies the fork's horizontal/vertical range and
expiry settings. A configured FANET name is broadcast in Type 2 packets every
two minutes while FANET transmission is active. Fork options that are inactive
in the supplied settings (for example relay, flight logging, and distress
mode) accept only their safe
disabled/default values; enabling unsupported behavior still rejects the
settings file.
The M1 ADS-L encoder can encode a target with its own address type and relay
marker, but this is only a relay prerequisite: traffic selection, scheduling,
and transmission remain unsupported. Relay stays disabled.
The anti-ghosting interval performs a full e-paper refresh; this briefly
flashes the display and may take longer than a partial refresh.
The M1 `power_save` setting supports off or Bluetooth timeout. When enabled,
Bluetooth stops after ten minutes without a connection and requires a reboot to
restart; this behavior has not been validated on hardware.
The experimental `ignore_id` setting filters matching aircraft from traffic,
except FANET aircraft as in the fork; zero disables this filter.
The experimental `follow_id` setting prioritizes a matching aircraft for
tracking and reporting; zero disables it. Active warnings take priority when
tracking space is full. Neither behavior has been validated on hardware.
The M1 attempts to load
`settings.txt` at startup and stores supported, validated settings in internal
EEPROM emulation. If external flash is absent or unreadable, it attempts to
restore a valid internal backup. A readable but invalid or unsupported
`settings.txt` inhibits transmission instead of using a potentially stale
backup. It can import supported fork-format EEPROM settings without overwriting the
original block. Transmission remains inhibited when settings contain
unsupported active values, no safe settings can be restored, or the backup
fails.
New versioned backups use a separate area, retaining earlier backups during
migration; an unknown version or no valid committed slot is treated as unsafe.
The emulated EEPROM's underlying page migration has not been tested for power
loss; the two backup slots are not independent physical flash pages. App
saves and persistence have not been validated on hardware.
Alternate operation requires normal mode, an SX1262, and valid GNSS time.
Without valid GNSS time the radio falls back to the primary protocol; on the
M1, FLR V7 encoding and decoding are disabled until GNSS time is valid.
PAW requires an explicitly configured EU, UK, or RU band. When FLARM and
ADS-L are selected together, slot 0 uses their shared receive sync word.

With NMEA sensor output enabled, a valid wind estimate is sent every 123
seconds as `$PSWSD` (speed in knots and direction in degrees). Estimates
expire after 20 minutes without a new full circle.

<br>

## SAMD21

1. Follow [these official instructions](https://www.arduino.cc/en/Guide/ArduinoM0)
  to install Arduino IDE and latest Atmel SAMD Core
2. Become familiar with IDE and **Arduino M0** or **Zero** by building and uploading of a basic **Blink** sketch:<br>

    _File_ -> _Examples_ -> _01.Basics_ -> _Blink_ <br>

    then<br>

    _Sketch_ -> _Upload_

3. When you are done with the lesson, close your **Arduino** application
4. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
5. create **Arduino** sub-directory
6. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

7. start **Arduino** application again
8. open **SoftRF** sketch from _File_ -> _Open_ menu
9. _Sketch_ -> _Upload_

<br>

## RP2040

1. Follow [these official instructions](https://github.com/earlephilhower/arduino-pico#installing-via-arduino-boards-manager)
  to install Arduino IDE and [latest **stable** Raspberry Pi Pico Arduino core, for all RP2040 boards](https://github.com/earlephilhower/arduino-pico/releases/tag/3.8.0) (3.8.0)
2. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
3. create **Arduino** sub-directory
4. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

5. start **Arduino** application
6. open **SoftRF** sketch from _File_ -> _Open_ menu
7. For RAK11310 WisBlock Core:<br>
   &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ -> _Generic_ _RP2040_<br>
   For Raspberry Pi Pico with Waveshare modules:<br>
   &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ -> _Raspberry_ _Pi_ _Pico_<br>
8. Select _Tools_ -> _Flash_ _Size_ -> _2MB_ _(Sketch:_ _1MB,_ _FS:_ _1MB)_
9. Select _Tools_ -> _USB_ _Stack_ -> _Adafruit_ _TinyUSB_
10. try to build and upload using _Sketch_ -> _Upload_

<br>

## RA4M1

1. Follow [these official instructions](https://docs.arduino.cc/tutorials/uno-r4-wifi/r4-wifi-getting-started/)
  to install Arduino IDE and latest Renesas Core
2. Become familiar with IDE and **Arduino Uno R4 WiFi** by building and uploading of a basic **Blink** sketch:<br>

    _File_ -> _Examples_ -> _01.Basics_ -> _Blink_ <br>

    then<br>

    _Sketch_ -> _Upload_

3. When you are done with the lesson, close your **Arduino** application
4. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
5. create **Arduino** sub-directory
6. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

7. start **Arduino** application again
8. open **SoftRF** sketch from _File_ -> _Open_ menu
9. _Sketch_ -> _Upload_

<br>

## RP2350

1. Follow [these official instructions](https://github.com/earlephilhower/arduino-pico#installing-via-arduino-boards-manager)
  to install Arduino IDE and [latest **stable** Raspberry Pi Pico Arduino core, for all RP2XXX boards](https://github.com/earlephilhower/arduino-pico/releases/tag/4.5.1) (4.5.1)
2. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
3. create **Arduino** sub-directory
4. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

5. start **Arduino** application
6. open **SoftRF** sketch from _File_ -> _Open_ menu
7. For Raspberry Pi Pico 2W:<br>
   &nbsp;&nbsp;&nbsp;&nbsp;&nbsp;&nbsp;Select _Tools_ -> _Board_ -> _Raspberry_ _Pi_ _Pico_ _2W_<br>
8. Select _Tools_ -> _Flash_ _Size_ -> _4MB_ _(Sketch:_ _1MB,_ _FS:_ _3MB)_
9. Select _Tools_ -> _USB_ _Stack_ -> _Adafruit_ _TinyUSB_
10. Select _Tools_ -> _IP/Bluetooth_ _Stack_ -> _IPv4_ _+_ _Bluetooth_
11. try to build and upload using _Sketch_ -> _Upload_

<br>

## Luckfox Lyra

Although CLI application's source code for Lyra Edition is located [at the same place](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source)<br>
and is shared with other SoftRF platforms - build instructions for the code are different.

This build has to be done on a Luckfox Lyra host.<br>
Make sure that basic development packages (such as: binutils, g++, GNU make & etc) are installed.<br>

1. transfer full content of **SoftRF** and **libraries** GitHub folders into a temporary build directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<your path>``/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<your path>``/libraries <br>

2. change directory on ``<your path>``/SoftRF and execute **make** as follows:<br>

```
pi@raspberrypi: $ make lyra
(cd ../libraries/bcm2835/src/../ ; ./configure ; make)
checking for a BSD-compatible install... /usr/bin/install -c
checking whether build environment is sane... yes
checking for a thread-safe mkdir -p... /bin/mkdir -p
checking for gawk... no

< ... skipped ... >
```

As a result of the build, one program binary will become created:
- **SoftRF** - the program code designed to work with Luckfox Lyra's primary SPI bus;

<br>

## nRF54L15

1. Follow [these instructions](https://github.com/lolren/nrf54-arduino-core?tab=readme-ov-file#-quick-install)
  to install Arduino IDE and [nRF54L Arduino Core](https://github.com/lolren/nrf54-arduino-core/releases) (0.9.167)
2. open ``<My Documents>`` (Windows) , ``<Home>`` (Linux) or ``<Documents>`` (MacOS) directory
3. create **Arduino** sub-directory
4. transfer full content of **SoftRF** and **libraries** GitHub folders into the sub-directory:

    [SoftRF](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/SoftRF) &nbsp;&nbsp;**-->** ``<My Documents>``/Arduino/SoftRF <br>
    [libraries](https://github.com/lyusupov/SoftRF/tree/master/software/firmware/source/libraries) **-->** ``<My Documents>``/Arduino/libraries <br>

5. start **Arduino** application
6. open **SoftRF** sketch from _File_ -> _Open_ menu
7. Select _Tools_ -> _Board_ ->  _XIAO_ _nRF54L15_ _(Nrf54L15-Clean-Implementation)_
8. Select _Tools_ -> _Upload Method_ ->  _pyOCD_ _(CMSIS-DAP)_
9. try to build and upload using _Sketch_ -> _Upload_

<br>
