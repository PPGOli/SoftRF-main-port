#include <cassert>
#include <cstdint>
#include <cstring>

#define PROGMEM
#define pgm_read_byte(p) (*(p))
#define _Time_h
#include "../src/driver/M1RadioFrame.h"

static void check_packet(uint8_t protocol, const uint8_t *input, size_t length,
                         size_t output_length)
{
  uint8_t wire[128] = {}, output[128] = {};
  size_t wire_length = 0, decoded_length = 0;
  uint8_t detected = 0;
  assert(M1RadioFrame_encode(protocol, input, length, wire, sizeof(wire),
                            &wire_length) == M1_RADIO_FRAME_OK);
  assert(M1RadioFrame_decode(protocol, wire, wire_length, output, sizeof(output),
                            &decoded_length, &detected) == M1_RADIO_FRAME_OK);
  assert(detected == protocol && decoded_length == output_length);
  assert(!memcmp(input, output, output_length));
  if (protocol == RF_PROTOCOL_ADSL_860 || protocol == RF_PROTOCOL_OGNTP) {
    wire[0] = wire[0] == 0xaa ? 0xa9 : 0xaa;
    assert(M1RadioFrame_decode(protocol, wire, wire_length, output, sizeof(output),
                              &decoded_length, &detected) ==
           M1_RADIO_FRAME_CHECKSUM);
    assert(M1RadioFrame_encode(protocol, input, length, wire, sizeof(wire),
                              &wire_length) == M1_RADIO_FRAME_OK);
  }
  if (protocol != RF_PROTOCOL_FANET) {
    if (protocol == RF_PROTOCOL_PAW) {
      wire[wire_length - 1] ^= 1;
    } else {
      wire[wire_length - 1] = 0;
      wire[wire_length - 2] = 0;
    }
    assert(M1RadioFrame_decode(protocol, wire, wire_length, output, sizeof(output),
                              &decoded_length, &detected) != M1_RADIO_FRAME_OK);
  }
}

static void check_combined(uint8_t protocol, const uint8_t *packet, size_t length)
{
  uint8_t framed[29] = {}, wire[58] = {}, output[128] = {};
  framed[0] = protocol == RF_PROTOCOL_LEGACY ? 0x63 : 0xe4;
  framed[1] = protocol == RF_PROTOCOL_LEGACY ? 0xf5 : 0x96;
  framed[2] = packet[0] >> 7;
  for (size_t i = 0; i < length; ++i)
    framed[i + 3] = (uint8_t)((packet[i] << 1) |
                              (i + 1 < length ? packet[i + 1] >> 7 : 0));
  for (size_t i = 0; i < sizeof(framed); ++i) {
    wire[2 * i] = ManchesterEncode[framed[i] >> 4];
    wire[2 * i + 1] = ManchesterEncode[framed[i] & 15];
  }
  size_t output_length = 0;
  uint8_t detected = 0;
  assert(M1RadioFrame_decode(RF_PROTOCOL_FLR_ADSL, wire, sizeof(wire), output,
                            sizeof(output), &output_length, &detected) ==
         M1_RADIO_FRAME_OK);
  size_t expected = protocol == RF_PROTOCOL_LEGACY ? 24 : 21;
  assert(detected == protocol && output_length == expected);
  assert(!memcmp(output, packet, expected));
}

static void check_legacy_wire_vector()
{
  static const uint8_t expected[] = {
    0xaa, 0xaa, 0xaa, 0xa9, 0xaa, 0xa6, 0xaa, 0xa5,
    0xaa, 0x9a, 0xaa, 0x99, 0xaa, 0x96, 0xaa, 0x95,
    0xaa, 0x6a, 0xaa, 0x69, 0xaa, 0x66, 0xaa, 0x65,
    0xaa, 0x5a, 0xaa, 0x59, 0xaa, 0x56, 0xaa, 0x55,
    0xa9, 0xaa, 0xa9, 0xa9, 0xa9, 0xa6, 0xa9, 0xa5,
    0xa9, 0x9a, 0xa9, 0x99, 0xa9, 0x96, 0xa9, 0x95,
    0x5a, 0x69, 0x9a, 0x59
  };
  uint8_t payload[24], wire[52], output[29];
  for (size_t i = 0; i < sizeof(payload); ++i) payload[i] = (uint8_t)i;
  size_t length, decoded;
  uint8_t protocol;
  assert(M1RadioFrame_encode(RF_PROTOCOL_LEGACY, payload, sizeof(payload),
                             wire, sizeof(wire), &length) == M1_RADIO_FRAME_OK);
  assert(length == sizeof(expected) && !memcmp(wire, expected, length));
  assert(M1RadioFrame_decode(RF_PROTOCOL_LEGACY, expected, sizeof(expected),
                             output, sizeof(output), &decoded, &protocol) ==
         M1_RADIO_FRAME_OK);
  assert(decoded == sizeof(payload) && !memcmp(output, payload, decoded));
  wire[0] = 0xa8;
  assert(M1RadioFrame_decode(RF_PROTOCOL_LEGACY, wire, length, output,
                             sizeof(output), &decoded, &protocol) ==
         M1_RADIO_FRAME_OK);
  assert(decoded == sizeof(payload) && !memcmp(output, payload, decoded));
  wire[1] = 0xa8;
  assert(M1RadioFrame_decode(RF_PROTOCOL_LEGACY, wire, length, output,
                             sizeof(output), &decoded, &protocol) ==
         M1_RADIO_FRAME_ENCODING);
  wire[0] = 0xa9;
  wire[1] = 0xaa;
  assert(M1RadioFrame_decode(RF_PROTOCOL_LEGACY, wire, length, output,
                             sizeof(output), &decoded, &protocol) ==
         M1_RADIO_FRAME_CHECKSUM);
}

int main()
{
  check_legacy_wire_vector();
  uint8_t legacy[26] = {};
  for (size_t i = 0; i < 24; ++i) legacy[i] = (uint8_t)(i * 13 + 7);
  uint16_t crc = M1RadioFrame_flr_crc(legacy, 24);
  legacy[24] = (uint8_t)(crc >> 8);
  legacy[25] = (uint8_t)crc;
  check_packet(RF_PROTOCOL_LEGACY, legacy, 24, 24);
  check_combined(RF_PROTOCOL_LEGACY, legacy, 26);

  alignas(uint32_t) ADSL_Packet adsl;
  adsl.Init();
  adsl.setAddress(0x123456);
  adsl.Scramble();
  adsl.setCRC();
  uint8_t adsl_bytes[24];
  memcpy(adsl_bytes, &adsl.Version, sizeof(adsl_bytes));
  check_packet(RF_PROTOCOL_ADSL_860, adsl_bytes, 24, 21);
  check_combined(RF_PROTOCOL_ADSL_860, adsl_bytes, 24);
  check_packet(RF_PROTOCOL_PAW, adsl_bytes, 24, 24);

  uint8_t ogn[26] = {};
  for (size_t i = 0; i < 20; ++i) ogn[i] = (uint8_t)(i * 19 + 3);
  LDPC_Encode(ogn);
  check_packet(RF_PROTOCOL_OGNTP, ogn, sizeof(ogn), 20);
  check_packet(RF_PROTOCOL_FANET, legacy, 4, 4);
  check_packet(RF_PROTOCOL_FANET, legacy, 12, 12);

  uint8_t wire[128] = {}, output[128] = {};
  size_t length = 0, decoded = 0;
  uint8_t protocol = 0;
  assert(M1RadioFrame_encode(RF_PROTOCOL_LEGACY, legacy, 24, wire, 51, &length) ==
         M1_RADIO_FRAME_SIZE);
  assert(M1RadioFrame_decode(RF_PROTOCOL_LEGACY, wire, 51, output, sizeof(output),
                            &decoded, &protocol) == M1_RADIO_FRAME_SIZE);
  assert(M1RadioFrame_encode(0xff, legacy, 24, wire, sizeof(wire), &length) ==
         M1_RADIO_FRAME_PROTOCOL);
}
