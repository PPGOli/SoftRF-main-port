#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <initializer_list>

#define SOFTRF_H
#define RFHELPER_H
#define EEPROMHELPER_H
#define ARDUINO_ARCH_NRF52
#define SOFTRF_ENABLE_PAW
#define PROGMEM
#define F(value) value
#define HEX 16
#define PI 3.14159265358979323846
#define pgm_read_byte(p) (*(p))
#define _GPS_MPS_PER_KNOT 0.514444444f
#define _GPS_FEET_PER_METER 3.280839895f
#include <protocol.h>
#include "../src/driver/MultiRF.h"
#include "../src/platform/M1Identity.h"

static bool simulated_m1 = true;
bool nRF52_is_m1() { return simulated_m1; }
M1IdentitySettings m1_identity = {2, 0};
static bool simulated_motion_valid;
static float simulated_turnrate;
static int8_t simulated_circling;
static uint32_t simulated_millis;
unsigned long millis() { return simulated_millis; }
bool Wind_motion(float *rate, int8_t *circling) {
  if (!simulated_motion_valid) return false;
  *rate = simulated_turnrate;
  *circling = simulated_circling;
  return true;
}
struct { uint8_t rf_protocol; bool nmea_p; } test_settings = {RF_PROTOCOL_LEGACY, false}, *settings = &test_settings;
struct {
  void print(const char *) {}
  void println(int, int) {}
} StdOut;
static float radians(float value) { return value * 0.01745329251994329577f; }
static uint8_t parity(uint32_t value)
{
  uint8_t result = 0;
  while (value) {
    result ^= value & 1;
    value >>= 1;
  }
  return result;
}

static bool use_rf_timestamp;
static bool require_rf_timestamp;
static uint32_t rf_timestamp;
uint32_t RF_FLR_timestamp(uint32_t fallback)
{
  return use_rf_timestamp ? rf_timestamp : fallback;
}
bool RF_FLR_timestamp_valid(void)
{
  return use_rf_timestamp;
}
bool RF_FLR_timestamp_required(void)
{
  return require_rf_timestamp;
}

struct ufo_t {
  uint32_t timestamp;
  uint8_t protocol;
  uint32_t addr;
  uint8_t addr_type;
  float latitude, longitude, altitude, course, speed;
  uint8_t aircraft_type;
  float vs;
  bool stealth, no_track;
  int8_t ns[4], ew[4];
  float geoid_separation;
  float m1_v7_turnrate;
  uint32_t m1_v7_sample_ms;
  int8_t m1_v7_circling;
  bool m1_v7_motion;
  bool m1_v7_airborne;
  bool m1_v7_relayed;
  bool m1_target_airborne_known, m1_target_airborne, m1_target_relayed;
};

#include "../src/protocol/radio/Legacy.h"
#include "../src/protocol/radio/Legacy.cpp"

static_assert(sizeof(legacy_v7_packet_t) == LEGACY_PAYLOAD_SIZE,
              "Build with GCC-compatible packed bitfields, e.g. -mno-ms-bitfields");

// Independent form of SoftRF-MB's V7 scramble for wire compatibility checks.
static void mb_scramble(uint32_t *data, uint32_t timestamp)
{
  uint32_t keys[4] = {data[0], data[1], timestamp >> 4, 0x956f6c77};
  uint8_t *bytes = reinterpret_cast<uint8_t *>(keys);
  uint32_t z = bytes[15], sum = 0;
  for (int round = 0; round < 2; ++round) {
    sum += 0x9e3779b9;
    for (int i = 0; i < 16; ++i) {
      uint32_t x = bytes[i], y = bytes[(i + 1) % 16];
      x += (((z >> 5 ^ y << 2) + (y >> 3 ^ z << 4)) ^ (sum ^ y));
      bytes[i] = static_cast<uint8_t>(x);
      z = x & 0xff;
    }
  }
  for (int i = 0; i < 4; ++i) data[i + 2] ^= keys[i];
}

int main()
{
  ufo_t own = {};
  own.timestamp = 1765000007;
  own.addr = 0x123456;
  own.latitude = 47.42f;
  own.longitude = 19.40f;
  own.altitude = 500;
  own.geoid_separation = 40;
  own.course = 180;
  own.speed = 35;
  own.aircraft_type = AIRCRAFT_TYPE_PARAGLIDER;
  own.vs = 300;

  alignas(uint32_t) uint8_t encoded[LEGACY_PAYLOAD_SIZE] = {};
  assert(legacy_encode(encoded, &own) == LEGACY_PAYLOAD_SIZE);

  alignas(uint32_t) uint32_t plain[LEGACY_PAYLOAD_SIZE / 4];
  memcpy(plain, encoded, sizeof(plain));
  const uint32_t xxtea_key[4] = LEGACY_KEY5;
  btea(&plain[2], -4, xxtea_key);
  mb_scramble(plain, own.timestamp);
  const legacy_v7_packet_t *packet = reinterpret_cast<const legacy_v7_packet_t *>(plain);
  assert(packet->type == 2);
  assert(packet->addr_type == ADDR_TYPE_FLARM);
  assert(packet->tstamp == (own.timestamp & 15));
  assert(packet->turn == 0 && packet->airborne != 3);
  // The fork uses ellipsoid altitude internally; the port stores MSL.
  assert(descale(packet->alt, 12, 1) - 1000 == 540);

  ufo_t received = {};
  simulated_millis = 123456;
  assert(legacy_decode(encoded, &own, &received));
  assert(received.addr == own.addr);
  assert(fabsf(received.altitude - own.altitude) < 1.0f);
  assert(fabsf(received.latitude - own.latitude) < 0.001f);
  assert(fabsf(received.longitude - own.longitude) < 0.001f);
  assert(received.m1_v7_motion && received.m1_v7_turnrate == 0 &&
         received.m1_v7_circling == 0);
  assert(received.m1_v7_airborne && !received.m1_v7_relayed &&
         received.m1_v7_sample_ms == 123456);
  assert(received.m1_target_airborne_known && received.m1_target_airborne &&
         !received.m1_target_relayed);

  memcpy(plain, encoded, sizeof(plain));
  btea(&plain[2], -4, xxtea_key);
  mb_scramble(plain, own.timestamp);
  auto *relayed = reinterpret_cast<legacy_v7_packet_t *>(plain);
  relayed->urgency = 1;
  relayed->airborne = 1;
  mb_scramble(plain, own.timestamp);
  btea(&plain[2], 4, xxtea_key);
  memcpy(encoded, plain, sizeof(plain));
  assert(legacy_decode(encoded, &own, &received));
  assert(received.m1_v7_relayed && !received.m1_v7_airborne);
  assert(received.m1_target_airborne_known && !received.m1_target_airborne &&
         received.m1_target_relayed);

  simulated_motion_valid = true;
  simulated_turnrate = -10.0f;
  simulated_circling = -1;
  assert(legacy_encode(encoded, &own) == LEGACY_PAYLOAD_SIZE);
  memcpy(plain, encoded, sizeof(plain));
  btea(&plain[2], -4, xxtea_key);
  mb_scramble(plain, own.timestamp);
  packet = reinterpret_cast<const legacy_v7_packet_t *>(plain);
  assert(descale(packet->turn, 6, 2) == -200);
  assert(packet->airborne == 3);
  assert(legacy_decode(encoded, &own, &received));
  assert(received.m1_v7_motion && received.m1_v7_turnrate == -10.0f &&
         received.m1_v7_circling == -1);
  simulated_turnrate = 3.0f;
  assert(legacy_encode(encoded, &own) == LEGACY_PAYLOAD_SIZE);
  memcpy(plain, encoded, sizeof(plain));
  btea(&plain[2], -4, xxtea_key);
  mb_scramble(plain, own.timestamp);
  packet = reinterpret_cast<const legacy_v7_packet_t *>(plain);
  assert(descale(packet->turn, 6, 2) == 60 && packet->airborne == 2);
  assert(legacy_decode(encoded, &own, &received));
  assert(received.m1_v7_motion && received.m1_v7_turnrate == 3.0f &&
         received.m1_v7_circling == 0);
  simulated_turnrate = 10.0f;
  simulated_circling = 1;
  assert(legacy_encode(encoded, &own) == LEGACY_PAYLOAD_SIZE);
  assert(legacy_decode(encoded, &own, &received));
  assert(received.m1_v7_motion && received.m1_v7_turnrate == 10.0f &&
         received.m1_v7_circling == 1);
  simulated_m1 = false;
  assert(legacy_encode(encoded, &own) == LEGACY_PAYLOAD_SIZE);
  memcpy(plain, encoded, sizeof(plain));
  btea(&plain[2], -4, xxtea_key);
  mb_scramble(plain, own.timestamp);
  packet = reinterpret_cast<const legacy_v7_packet_t *>(plain);
  assert(packet->turn == 0 && packet->airborne != 3);
  assert(legacy_decode(encoded, &own, &received));
  assert(!received.m1_v7_motion && received.m1_v7_turnrate == 0 &&
         received.m1_v7_circling == 0 && received.m1_v7_sample_ms == 0 &&
         !received.m1_v7_airborne && !received.m1_v7_relayed);
  assert(!received.m1_target_airborne_known && !received.m1_target_airborne &&
         !received.m1_target_relayed);
  simulated_m1 = true;
  simulated_motion_valid = false;

  alignas(uint32_t) uint8_t v6[LEGACY_PAYLOAD_SIZE] = {};
  assert(legacy_v6_encode(v6, &own) == LEGACY_PAYLOAD_SIZE);
  auto *v6packet = reinterpret_cast<legacy_v6_packet_t *>(v6);
  uint32_t v6key[4];
  make_v6_key(v6key, own.timestamp, (v6packet->addr << 8) & 0xffffff);
  btea(reinterpret_cast<uint32_t *>(v6) + 1, -5, v6key);
  v6packet->addr_type |= 4;
  v6packet->parity = 0;
  unsigned int parity_sum = 0;
  for (uint8_t byte : v6) parity_sum += parity(byte);
  v6packet->parity = parity_sum % 2;
  btea(reinterpret_cast<uint32_t *>(v6) + 1, 5, v6key);
  assert(legacy_decode(v6, &own, &received));
  assert(received.m1_target_airborne_known && received.m1_target_airborne &&
         received.m1_target_relayed && !received.m1_v7_motion);

  for (uint8_t method : {uint8_t(0), uint8_t(1), uint8_t(2), uint8_t(3),
                         uint8_t(5), uint8_t(7)}) {
    m1_identity.method = method;
    assert(legacy_encode(encoded, &own) == LEGACY_PAYLOAD_SIZE);
    auto *header = reinterpret_cast<const legacy_v7_packet_t *>(encoded);
    assert(header->addr_type == M1Identity_radio_type(method, false));
  }
  m1_identity.method = 2;
  test_settings.rf_protocol = RF_PROTOCOL_OGNTP;
  assert(legacy_encode(encoded, &own) == LEGACY_PAYLOAD_SIZE);
  assert(reinterpret_cast<const legacy_v7_packet_t *>(encoded)->addr_type == 3);
  simulated_m1 = false;
  assert(legacy_encode(encoded, &own) == LEGACY_PAYLOAD_SIZE);
  assert(reinterpret_cast<const legacy_v7_packet_t *>(encoded)->addr_type == ADDR_TYPE_FLARM);
  simulated_m1 = true;
  test_settings.rf_protocol = RF_PROTOCOL_LEGACY;

  assert(MultiRF_flr_time(160, 0) == 159);
  assert(MultiRF_flr_time(160, 299) == 159);
  assert(MultiRF_flr_time(160, 404) == 159);
  assert(MultiRF_flr_time(160, 405) == 160);
  assert(MultiRF_flr_time(160, 999) == 160);

  own.timestamp = 160;
  use_rf_timestamp = true;
  rf_timestamp = MultiRF_flr_time(160, 100);
  alignas(uint32_t) uint8_t at_rollover[LEGACY_PAYLOAD_SIZE] = {};
  assert(legacy_encode(at_rollover, &own) == LEGACY_PAYLOAD_SIZE);
  own.timestamp = 159;
  use_rf_timestamp = false;
  alignas(uint32_t) uint8_t previous_second[LEGACY_PAYLOAD_SIZE] = {};
  assert(legacy_encode(previous_second, &own) == LEGACY_PAYLOAD_SIZE);
  assert(memcmp(at_rollover, previous_second, sizeof(at_rollover)) == 0);

  own.timestamp = 160;
  use_rf_timestamp = true;
  rf_timestamp = 160;
  alignas(uint32_t) uint8_t wrong_key[LEGACY_PAYLOAD_SIZE];
  memcpy(wrong_key, previous_second, sizeof(wrong_key));
  ufo_t invalid = {};
  assert(!legacy_decode(wrong_key, &own, &invalid));
  rf_timestamp = 159;
  ufo_t after_rollover = {};
  assert(legacy_decode(at_rollover, &own, &after_rollover));
  assert(fabsf(after_rollover.altitude - own.altitude) < 1.0f);
  assert(fabsf(after_rollover.latitude - own.latitude) < 0.001f);

  rf_timestamp = 157;
  assert(legacy_encode(previous_second, &own) == LEGACY_PAYLOAD_SIZE);
  memcpy(wrong_key, previous_second, sizeof(wrong_key));
  rf_timestamp = 159;
  assert(!legacy_decode(wrong_key, &own, &invalid));
  rf_timestamp = 158;
  assert(legacy_decode(previous_second, &own, &after_rollover));

  require_rf_timestamp = true;
  use_rf_timestamp = false;
  assert(legacy_encode(previous_second, &own) == 0);
  assert(!legacy_decode(previous_second, &own, &after_rollover));
  require_rf_timestamp = false;
  assert(legacy_encode(previous_second, &own) == LEGACY_PAYLOAD_SIZE);
}
