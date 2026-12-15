#include <cassert>
#include <cstdint>
#include <cstring>

#define SOFTRF_H
#define RFHELPER_H
#define EEPROMHELPER_H
#define GDL90HELPER_H
#define ARDUINO_ARCH_NRF52
#define _GPS_FEET_PER_METER 3.280839895f
#define GDL90_TO_AT(value) (value)
#include <protocol.h>
#include <uat.h>
#include <uat_decode.h>

using byte = uint8_t;
enum { ADDR_TYPE_ICAO = 1 };
static bool simulated_m1 = true;
bool nRF52_is_m1() { return simulated_m1; }

struct ufo_t {
  uint32_t timestamp;
  uint8_t protocol;
  uint32_t addr;
  uint8_t addr_type;
  float latitude, longitude, altitude, pressure_altitude, course, speed;
  uint8_t aircraft_type;
  float vs, hdop;
  bool stealth, no_track;
  int8_t ns[4], ew[4];
  uint8_t callsign[8];
  bool m1_target_airborne_known, m1_target_airborne, m1_target_relayed;
  bool m1_target_tisb_known, m1_target_tisb;
};

#include "../src/protocol/radio/UAT978.h"
#include "../src/protocol/radio/UAT978.cpp"

int main()
{
  uint8_t packet[LONG_FRAME_DATA_BYTES] = {};
  ufo_t own = {}, target = {};
  packet[0] = AQ_ADSB_ICAO;
  packet[12] = AG_SUBSONIC << 6;
  assert(uat978_decode(packet, &own, &target));
  assert(target.m1_target_airborne_known && target.m1_target_airborne);
  assert(target.m1_target_tisb_known && !target.m1_target_tisb);

  packet[0] = AQ_TISB_ICAO;
  packet[12] = AG_GROUND << 6;
  assert(uat978_decode(packet, &own, &target));
  assert(target.m1_target_airborne_known && !target.m1_target_airborne);
  assert(target.m1_target_tisb_known && target.m1_target_tisb);
  packet[0] = AQ_TISB_OTHER;
  packet[12] = AG_RESERVED << 6;
  assert(uat978_decode(packet, &own, &target));
  assert(!target.m1_target_airborne_known && !target.m1_target_airborne);
  assert(target.m1_target_tisb_known && target.m1_target_tisb);

  packet[0] = (31 << 3) | AQ_NATIONAL;
  assert(uat978_decode(packet, &own, &target));
  assert(!target.m1_target_airborne_known && !target.m1_target_tisb_known &&
         !target.m1_target_tisb);
  simulated_m1 = false;
  packet[0] = AQ_TISB_ICAO;
  packet[12] = AG_SUBSONIC << 6;
  assert(uat978_decode(packet, &own, &target));
  assert(!target.m1_target_airborne_known && !target.m1_target_airborne &&
         !target.m1_target_tisb_known && !target.m1_target_tisb);
}
