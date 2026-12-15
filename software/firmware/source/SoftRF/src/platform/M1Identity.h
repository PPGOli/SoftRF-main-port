#ifndef SOFTRF_M1_IDENTITY_H
#define SOFTRF_M1_IDENTITY_H

#include <stdint.h>

struct M1IdentitySettings {
  uint8_t method;
  uint32_t aircraft_id;
} __attribute__((packed));

static inline bool M1Identity_valid(const M1IdentitySettings &identity)
{
  return identity.aircraft_id <= 0xffffffu &&
         (identity.method <= 3 || identity.method == 5 || identity.method == 7);
}

static inline uint32_t M1Identity_device_id(uint32_t chip_id)
{
  return 0x00800000u | (chip_id & 0x000fffffu);
}

static inline uint32_t M1Identity_initial(const M1IdentitySettings &identity,
                                          uint32_t device_id, bool stealth)
{
  if (stealth || identity.method == 0 || identity.method == 3) return 0;
  if ((identity.method == 1 || identity.method == 7) && identity.aircraft_id)
    return identity.aircraft_id;
  if (identity.method == 5) return 0x00870000u | (device_id & 0xffffu);
  return device_id & 0xffffffu;
}

static inline uint32_t M1Identity_random(uint8_t method, uint32_t elapsed_ms)
{
  uint32_t id = (elapsed_ms ^ (elapsed_ms << 5) ^ (elapsed_ms >> 5)) & 0xffffu;
  return id | (method == 0 ? 0x008e0000u : 0x008f0000u);
}

static inline uint8_t M1Identity_radio_type(uint8_t method, bool primary_ogn)
{
  uint8_t type = method == 5 || method == 7 ? 2 : method;
  return type == 2 && primary_ogn ? 3 : type;
}

static inline uint8_t M1Identity_fanet_vendor(uint32_t aircraft_id)
{
  return (aircraft_id >> 16) & 0xff;
}

#endif
