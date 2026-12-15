/*
 * M1 RadioLib packet framing, adapted from SoftRF-MB.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_RADIO_FRAME_H
#define SOFTRF_M1_RADIO_FRAME_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>
#include <protocol.h>
#include <manchester.h>
#include <lib_crc.h>
#include <ogn.h>
#include "MultiRF.h"

enum M1RadioFrameResult {
  M1_RADIO_FRAME_OK,
  M1_RADIO_FRAME_SIZE,
  M1_RADIO_FRAME_ENCODING,
  M1_RADIO_FRAME_CHECKSUM,
  M1_RADIO_FRAME_PROTOCOL
};

static inline uint16_t M1RadioFrame_flr_crc(const uint8_t *data, size_t length)
{
  uint16_t crc = 0xffff;
  crc = update_crc_ccitt(crc, 0x31);
  crc = update_crc_ccitt(crc, 0xfa);
  crc = update_crc_ccitt(crc, 0xb6);
  for (size_t i = 0; i < length; ++i) crc = update_crc_ccitt(crc, data[i]);
  return crc;
}

static inline M1RadioFrameResult M1RadioFrame_encode(
    uint8_t protocol, const uint8_t *payload, size_t length,
    uint8_t *wire, size_t capacity, size_t *wire_length)
{
  if (!payload || !wire || !wire_length) return M1_RADIO_FRAME_SIZE;
  *wire_length = 0;
  if (protocol == RF_PROTOCOL_FANET) {
    if (length < 4 || length > capacity) return M1_RADIO_FRAME_SIZE;
    memcpy(wire, payload, length);
    *wire_length = length;
    return M1_RADIO_FRAME_OK;
  }
  if (protocol == RF_PROTOCOL_PAW) {
    if (length != 24 || capacity < length + 7) return M1_RADIO_FRAME_SIZE;
    memset(wire, 0, 4);
    wire[4] = 24;
    wire[5] = 0x71;
    uint8_t crc = 0x71;
    for (size_t i = 0; i < length; ++i) {
      wire[i + 6] = payload[i];
      update_crc8(&crc, payload[i]);
    }
    wire[length + 6] = crc;
    *wire_length = length + 7;
    return M1_RADIO_FRAME_OK;
  }
  size_t encoded = length;
  if (protocol == RF_PROTOCOL_LEGACY) {
    if (length != 24) return M1_RADIO_FRAME_SIZE;
    encoded += 2;
  } else if (protocol == RF_PROTOCOL_ADSL_860) {
    if (length != 24) return M1_RADIO_FRAME_SIZE;
  } else if (protocol == RF_PROTOCOL_OGNTP) {
    if (length != 26) return M1_RADIO_FRAME_SIZE;
  } else {
    return M1_RADIO_FRAME_PROTOCOL;
  }
  if (capacity < encoded * 2) return M1_RADIO_FRAME_SIZE;
  uint16_t crc = protocol == RF_PROTOCOL_LEGACY ?
                 M1RadioFrame_flr_crc(payload, length) : 0;
  for (size_t i = 0; i < encoded; ++i) {
    uint8_t value = i < length ? payload[i] :
                    i == length ? (uint8_t)(crc >> 8) : (uint8_t)crc;
    wire[2 * i] = pgm_read_byte(&ManchesterEncode[value >> 4]);
    wire[2 * i + 1] = pgm_read_byte(&ManchesterEncode[value & 15]);
  }
  *wire_length = encoded * 2;
  return M1_RADIO_FRAME_OK;
}

static inline M1RadioFrameResult M1RadioFrame_decode(
    uint8_t protocol, const uint8_t *wire, size_t length,
    uint8_t *payload, size_t capacity, size_t *payload_length,
    uint8_t *received_protocol)
{
  if (!wire || !payload || !payload_length || !received_protocol)
    return M1_RADIO_FRAME_SIZE;
  *payload_length = 0;
  *received_protocol = RF_MULTI_DISABLED;
  if (protocol == RF_PROTOCOL_FANET) {
    if (length < 4 || length > capacity) return M1_RADIO_FRAME_SIZE;
    memcpy(payload, wire, length);
    *payload_length = length;
    *received_protocol = protocol;
    return M1_RADIO_FRAME_OK;
  }
  if (protocol == RF_PROTOCOL_PAW) {
    if (length != 31 || capacity < 24) return M1_RADIO_FRAME_SIZE;
    uint8_t crc = 0x71;
    for (size_t i = 0; i < 24; ++i) update_crc8(&crc, wire[i + 6]);
    if (crc != wire[30]) return M1_RADIO_FRAME_CHECKSUM;
    memcpy(payload, wire + 6, 24);
    *payload_length = 24;
    *received_protocol = protocol;
    return M1_RADIO_FRAME_OK;
  }
  if (protocol != RF_PROTOCOL_LEGACY && protocol != RF_PROTOCOL_ADSL_860 &&
      protocol != RF_PROTOCOL_OGNTP && protocol != RF_PROTOCOL_FLR_ADSL)
    return M1_RADIO_FRAME_PROTOCOL;
  size_t expected = protocol == RF_PROTOCOL_ADSL_860 ? 24 :
                    protocol == RF_PROTOCOL_FLR_ADSL ? 29 : 26;
  if (length != expected * 2 || capacity < expected) return M1_RADIO_FRAME_SIZE;
  alignas(uint32_t) uint8_t decoded[29];
  unsigned invalid_symbols = 0;
  for (size_t i = 0; i < expected; ++i) {
    uint8_t hi = pgm_read_byte(&ManchesterDecode[wire[i * 2]]);
    uint8_t lo = pgm_read_byte(&ManchesterDecode[wire[i * 2 + 1]]);
    invalid_symbols += ((hi & 0xf0) != 0) + ((lo & 0xf0) != 0);
    if (invalid_symbols > 1) return M1_RADIO_FRAME_ENCODING;
    decoded[i] = (uint8_t)(((hi & 0x0f) << 4) | (lo & 0x0f));
  }
  if (protocol == RF_PROTOCOL_FLR_ADSL) {
    protocol = MultiRF_decode_combined(decoded, &expected);
    if (protocol == RF_MULTI_DISABLED) return M1_RADIO_FRAME_PROTOCOL;
  }
  size_t content_length = expected;
  if (protocol == RF_PROTOCOL_LEGACY) {
    content_length -= 2;
    uint16_t crc = M1RadioFrame_flr_crc(decoded, content_length);
    if (decoded[content_length] != (uint8_t)(crc >> 8) ||
        decoded[content_length + 1] != (uint8_t)crc)
      return M1_RADIO_FRAME_CHECKSUM;
  } else if (protocol == RF_PROTOCOL_ADSL_860) {
    if (ADSL_Packet::checkPI(decoded, expected)) return M1_RADIO_FRAME_CHECKSUM;
    content_length -= 3;
  } else if (LDPC_Check(decoded)) {
    return M1_RADIO_FRAME_CHECKSUM;
  } else {
    content_length -= 6;
  }
  memcpy(payload, decoded, content_length);
  *payload_length = content_length;
  *received_protocol = protocol;
  return M1_RADIO_FRAME_OK;
}

#endif
