/*
 * M1 NMEA sentence selection.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_NMEA_H
#define SOFTRF_M1_NMEA_H

#include <stddef.h>
#include <stdint.h>

static const uint8_t M1_NMEA_SENSOR_PGRMZ = 0x01;
static const uint8_t M1_NMEA_SENSOR_LK8 = 0x02;
static const uint8_t M1_NMEA_SENSOR_WIND = 0x08;
static const uint8_t M1_NMEA_SENSOR_SUPPORTED = 0x0b;
static const uint8_t M1_NMEA_SENSOR_MARKER = 0xa5;
static const uint8_t M1_NMEA_GNSS_SUPPORTED = 0x03;
static const uint8_t M1_NMEA_TRAFFIC_SUPPORTED = 0x03;

static inline bool M1NMEA_talker_restore(uint8_t marker, uint8_t value,
                                        uint8_t *enabled)
{
  if (!enabled) return false;
  if (marker == 0 && value == 0) {
    *enabled = 0;
    return true;
  }
  if (marker != 0xa5 || value > 1) return false;
  *enabled = value;
  return true;
}

static inline int M1NMEA_hex(uint8_t c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

static inline bool M1NMEA_to_gp(uint8_t *sentence, size_t length)
{
  if (!sentence || length < 11 || sentence[0] != '$' || sentence[1] != 'G' ||
      sentence[2] < 'A' || sentence[2] > 'Z' || sentence[6] != ',')
    return false;
  size_t end = length;
  while (end && (sentence[end - 1] == '\r' || sentence[end - 1] == '\n')) --end;
  if (end < 9 || sentence[end - 3] != '*') return false;
  int hi = M1NMEA_hex(sentence[end - 2]), lo = M1NMEA_hex(sentence[end - 1]);
  if (hi < 0 || lo < 0) return false;
  uint8_t checksum = 0;
  for (size_t i = 1; i < end - 3; ++i) checksum ^= sentence[i];
  if (checksum != (uint8_t)(hi * 16 + lo)) return false;
  if (sentence[2] == 'P') return true;
  checksum ^= sentence[2] ^ 'P';
  sentence[2] = 'P';
  const char digits[] = "0123456789ABCDEF";
  sentence[end - 2] = digits[checksum >> 4];
  sentence[end - 1] = digits[checksum & 15];
  return true;
}

struct M1NMEASecondary {
  uint8_t gnss, traffic, sensor;
};

static inline bool M1NMEA_secondary_valid(const M1NMEASecondary &secondary)
{
  return (secondary.gnss & ~0x01) == 0 &&
         (secondary.traffic & ~0x01) == 0 &&
         (secondary.sensor & ~M1_NMEA_SENSOR_SUPPORTED) == 0;
}

static inline bool M1NMEA_secondary_restore(uint8_t marker, uint8_t gnss,
                                            uint8_t traffic, uint8_t sensor,
                                            M1NMEASecondary *secondary)
{
  if (!secondary) return false;
  if (marker == 0) {
    if (gnss || traffic || sensor) return false;
    *secondary = {};
    return true;
  }
  M1NMEASecondary candidate = {gnss, traffic, sensor};
  if (marker != 0xa5 || !M1NMEA_secondary_valid(candidate)) return false;
  *secondary = candidate;
  return true;
}

static inline bool M1NMEA_secondary_destination(uint8_t secondary,
                                                uint8_t primary,
                                                uint8_t gdl90,
                                                uint8_t d1090)
{
  return secondary != 0 && secondary != primary &&
         secondary != gdl90 && secondary != d1090;
}

static inline bool M1NMEA_secondary_selected(uint8_t mask, uint8_t species,
                                             uint8_t secondary, uint8_t primary,
                                             uint8_t gdl90, uint8_t d1090)
{
  return (mask & species) != 0 &&
         M1NMEA_secondary_destination(secondary, primary, gdl90, d1090);
}

static inline bool M1NMEA_sensor_valid(uint8_t mask)
{
  return (mask & ~M1_NMEA_SENSOR_SUPPORTED) == 0;
}

static inline bool M1NMEA_basic_mask_valid(uint8_t mask, uint8_t supported)
{
  return (mask & ~supported) == 0 && (mask == 0 || (mask & 0x01) != 0);
}

static inline bool M1NMEA_sensor_restore(uint8_t marker, uint8_t stored_mask,
                                         bool legacy_enabled, uint8_t *mask)
{
  if (!mask) return false;
  if (marker == 0 && stored_mask == 0) {
    *mask = legacy_enabled ? M1_NMEA_SENSOR_SUPPORTED : 0;
    return true;
  }
  if (marker != M1_NMEA_SENSOR_MARKER || !M1NMEA_sensor_valid(stored_mask) ||
      legacy_enabled != (stored_mask != 0)) return false;
  *mask = stored_mask;
  return true;
}

static inline bool M1NMEA_basic_gnss(const uint8_t *sentence, size_t length)
{
  return sentence && length >= 7 && sentence[0] == '$' && sentence[1] == 'G' &&
         sentence[6] == ',' &&
         ((sentence[3] == 'G' && sentence[4] == 'G' && sentence[5] == 'A') ||
          (sentence[3] == 'R' && sentence[4] == 'M' && sentence[5] == 'C'));
}

#endif
