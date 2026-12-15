#ifndef SOFTRF_M1_LED_H
#define SOFTRF_M1_LED_H

#include <stdint.h>

struct M1LEDLevels {
  bool power;
  bool gps;
};

static inline M1LEDLevels M1LED_levels(bool battery_ok, bool usb_power,
                                       bool gps_fix, uint32_t now)
{
  M1LEDLevels levels = {
    battery_ok ? usb_power : (now & 0x0200U) != 0,
    gps_fix ? false : (now & 0x0080U) != 0
  };
  return levels;
}

#endif
