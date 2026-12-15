/*
 * M1 Bluetooth power-saving timeout.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_BLUETOOTH_POWER_H
#define SOFTRF_M1_BLUETOOTH_POWER_H

#include <stdint.h>

static inline bool M1BluetoothPower_expired(uint32_t now, bool connected,
                                            uint32_t *last_active)
{
  uint32_t elapsed = now - *last_active;
  if (elapsed > 60000UL && connected) {
    *last_active = now;
    return false;
  }
  return elapsed > 600000UL;
}

#endif
