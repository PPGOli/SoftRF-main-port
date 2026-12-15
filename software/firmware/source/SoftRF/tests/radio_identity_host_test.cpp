#include <cassert>
#include <cmath>
#include <cstdint>
#include <cstring>

#define SOFTRF_H
#define RFHELPER_H
#define EEPROMHELPER_H
#define ARDUINO_ARCH_NRF52
#define _Time_h
#define PROGMEM
#define pgm_read_byte(p) (*(p))
#define constrain(x, low, high) ((x) < (low) ? (low) : (x) > (high) ? (high) : (x))
#define _GPS_MPS_PER_KNOT 0.514444444f
#define _GPS_KMPH_PER_KNOT 1.852f
#define _GPS_FEET_PER_METER 3.280839895f
#define DR_SF7B 0
#include <protocol.h>
#include <ogn.h>
#include "../src/platform/M1Identity.h"

static bool simulated_m1 = true;
bool nRF52_is_m1() { return simulated_m1; }
M1IdentitySettings m1_identity = {2, 0};
struct { uint8_t rf_protocol; uint32_t igc_key[4]; } test_settings = {RF_PROTOCOL_OGNTP, {}}, *settings = &test_settings;
struct { struct { int centisecond() const { return 0; } } time; } gnss;
int second() { return 42; }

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
  int8_t ns[4], ew[4];
};

#include "../src/protocol/radio/Legacy.h"
#include "../src/protocol/radio/OGNTP.h"
#include "../src/protocol/radio/OGNTP.cpp"
#include "../src/protocol/radio/FANET.h"
#include "../src/protocol/radio/FANET.cpp"

int main()
{
  ufo_t own = {};
  own.addr = 0x845678;
  own.latitude = 47.42f;
  own.longitude = 19.40f;
  own.altitude = 500;
  own.aircraft_type = AIRCRAFT_TYPE_PARAGLIDER;
  alignas(uint32_t) uint8_t packet[OGNTP_PAYLOAD_SIZE + OGNTP_CRC_SIZE] = {};
  ufo_t received = {};
  ogntp_init();

  assert(ogntp_encode(packet, &own) == sizeof(packet));
  assert(ogntp_decode(packet, &own, &received));
  assert(received.addr == own.addr && received.addr_type == 3);
  assert(!received.m1_target_airborne_known && !received.m1_target_airborne);
  own.speed = 40;
  assert(ogntp_encode(packet, &own) == sizeof(packet));
  assert(ogntp_decode(packet, &own, &received));
  assert(!received.m1_target_airborne_known && received.m1_target_airborne);
  own.speed = 0;

  ogn_tx_pkt.Packet.Header.RelayCount = 1;
  ogn_tx_pkt.Packet.calcAddrParity();
  memcpy(packet, ogn_tx_pkt.Byte(), sizeof(packet));
  assert(!ogntp_decode(packet, &own, &received));
  ogn_tx_pkt.Packet.Header.Address ^= 1;
  ogn_tx_pkt.Packet.calcAddrParity();
  memcpy(packet, ogn_tx_pkt.Byte(), sizeof(packet));
  assert(ogntp_decode(packet, &own, &received));
  assert(received.m1_target_relayed);

  test_settings.rf_protocol = RF_PROTOCOL_FANET;
  assert(ogntp_encode(packet, &own) == sizeof(packet));
  assert(ogntp_decode(packet, &own, &received));
  assert(received.addr_type == 2);

  m1_identity.method = 1;
  assert(ogntp_encode(packet, &own) == sizeof(packet));
  assert(ogntp_decode(packet, &own, &received));
  assert(received.addr_type == 1);

  simulated_m1 = false;
  assert(ogntp_encode(packet, &own) == sizeof(packet));
  assert(ogntp_decode(packet, &own, &received));
  assert(received.addr_type == ADDR_TYPE_ANONYMOUS);

  simulated_m1 = true;
  uint8_t fanet[FANET_PAYLOAD_SIZE] = {};
  assert(fanet_encode(fanet, &own) == sizeof(fanet));
  auto *frame = reinterpret_cast<fanet_packet_t *>(fanet);
  assert(frame->vendor == 0x84 && frame->address == 0x5678);
  assert(!fanet_decode(fanet, &own, &received));
  frame->vendor = 0x87;
  assert(fanet_decode(fanet, &own, &received));
  assert(received.addr == 0x875678);
  assert(received.m1_target_airborne_known && received.m1_target_airborne &&
         !received.m1_target_relayed);
  simulated_m1 = false;
  assert(fanet_decode(fanet, &own, &received));
  assert(!received.m1_target_airborne_known && !received.m1_target_airborne &&
         !received.m1_target_relayed);
  assert(fanet_encode(fanet, &own) == sizeof(fanet));
  assert(frame->vendor == SOFRF_FANET_VENDOR_ID);
}
