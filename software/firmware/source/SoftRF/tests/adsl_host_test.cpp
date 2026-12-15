#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>

#define SOFTRF_H
#define RFHELPER_H
#define EEPROMHELPER_H
#define ARDUINO_ARCH_NRF52
#define SOFTRF_ENABLE_PAW
#define _Time_h
#define PROGMEM
#define _GPS_MPS_PER_KNOT 0.514444444f
#define _GPS_FEET_PER_METER 3.280839895f
#include <protocol.h>
#include <ogn.h>
#include "../src/platform/M1Identity.h"

static bool simulated_m1 = true;
bool nRF52_is_m1() { return simulated_m1; }
M1IdentitySettings m1_identity = {2, 0};

struct ufo_t {
  uint32_t timestamp;
  uint8_t protocol;
  uint32_t addr;
  uint8_t addr_type;
  float latitude, longitude, altitude, pressure_altitude, course, speed;
  uint8_t aircraft_type;
  float vs, hdop;
  bool stealth, no_track;
  bool m1_target_airborne_known, m1_target_airborne, m1_target_relayed;
  float geoid_separation;
  int8_t ns[4], ew[4];
};
ufo_t ThisAircraft;

struct TestGnssTime {
  int centisecond() const { return 0; }
};
struct TestGnss { TestGnssTime time; } gnss;
enum { SOFTRF_MODEL_HANDHELD = 1 };
struct { int model; } hw_info = {SOFTRF_MODEL_HANDHELD};
int second() { return 42; }

#include "../src/protocol/radio/Legacy.h"
#include "../src/protocol/radio/P3I.h"
#include "../src/protocol/radio/ADSL.h"
#include "../src/protocol/radio/ADSL.cpp"

int main()
{
  ufo_t &own = ThisAircraft;
  own.addr = 0x123456;
  own.latitude = 47.42f;
  own.longitude = 19.40f;
  own.altitude = 500;
  own.geoid_separation = 40;
  own.aircraft_type = AIRCRAFT_TYPE_PARAGLIDER;
  own.pressure_altitude = 510;
  own.vs = 600;

  alignas(uint32_t) uint8_t packet[ADSL_PAYLOAD_SIZE + ADSL_CRC_SIZE] = {};
  ufo_t received = {};
  adsl_init();
  assert(adsl_encode(packet, &own) == sizeof(packet));
  assert(adsl_decode(packet, &own, &received));
  assert(received.addr_type == ADDR_TYPE_FLARM);
  assert(fabsf(received.vs - own.vs) < 30);
  t.Descramble();
  t.FlightState = 1;
  t.setRelay(1);
  t.Scramble();
  t.setCRC();
  memcpy(packet, &t.Version, t.Length);
  assert(adsl_decode(packet, &own, &received));
  assert(received.m1_target_airborne_known && !received.m1_target_airborne &&
         received.m1_target_relayed);
  t.Descramble();
  t.FlightState = 2;
  t.setRelay(0);
  t.Scramble();
  t.setCRC();
  memcpy(packet, &t.Version, t.Length);
  assert(adsl_decode(packet, &own, &received));
  assert(received.m1_target_airborne_known && received.m1_target_airborne &&
         !received.m1_target_relayed);
  t.Descramble();
  t.FlightState = 0;
  t.Scramble();
  t.setCRC();
  memcpy(packet, &t.Version, t.Length);
  assert(adsl_decode(packet, &own, &received));
  assert(!received.m1_target_airborne_known && !received.m1_target_airborne);
  m1_identity.method = 1;
  assert(adsl_encode(packet, &own) == sizeof(packet));
  assert(adsl_decode(packet, &own, &received));
  assert(received.addr_type == ADDR_TYPE_ICAO);
  m1_identity.method = 7;
  assert(adsl_encode(packet, &own) == sizeof(packet));
  assert(adsl_decode(packet, &own, &received));
  assert(received.addr_type == ADDR_TYPE_FLARM);
  m1_identity.method = 2;

  ufo_t target = own;
  target.addr = 0xabcdef;
  target.addr_type = ADDR_TYPE_ICAO;
  target.altitude = 1200;
  target.geoid_separation = 0;
  target.m1_target_airborne_known = true;
  target.m1_target_airborne = false;
  assert(adsl_encode(packet, &target) == sizeof(packet));
  assert(t.checkCRC() == 0);
  assert(adsl_decode(packet, &own, &received));
  assert(received.addr == target.addr && received.addr_type == ADDR_TYPE_ICAO);
  assert(received.m1_target_relayed && received.m1_target_airborne_known &&
         !received.m1_target_airborne);
  assert(fabsf(received.altitude - target.altitude) < 2);
  target.addr_type = ADDR_TYPE_FLARM;
  target.m1_target_airborne = true;
  assert(adsl_encode(packet, &target) == sizeof(packet));
  assert(adsl_decode(packet, &own, &received));
  assert(received.addr_type == ADDR_TYPE_FLARM && received.m1_target_relayed &&
         received.m1_target_airborne_known && received.m1_target_airborne);
  target.m1_target_airborne_known = false;
  assert(adsl_encode(packet, &target) == sizeof(packet));
  assert(adsl_decode(packet, &own, &received));
  assert(received.m1_target_relayed && !received.m1_target_airborne_known);

  own.pressure_altitude = 0;
  own.stealth = true;
  assert(adsl_encode(packet, &own) == sizeof(packet));
  assert(adsl_decode(packet, &own, &received));
  assert(received.vs == 0);

  own.stealth = false;
  own.vs = 1200;
  assert(adsl_encode(packet, &own) == sizeof(packet));
  assert(adsl_decode(packet, &own, &received));
  assert(fabsf(received.vs - own.vs) < 30);

  hw_info.model = 0;
  simulated_m1 = false;
  assert(adsl_encode(packet, &own) == sizeof(packet));
  assert(adsl_decode(packet, &own, &received));
  assert(received.addr_type == ADDR_TYPE_ANONYMOUS);
  assert(!received.m1_target_airborne_known && !received.m1_target_airborne &&
         !received.m1_target_relayed);
}
