/*
 * PilotAware ADS-L over P3I framing.
 * Adapted from SoftRF-MB.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#include "../../driver/RF.h"

#if defined(SOFTRF_ENABLE_PAW)
const rf_proto_desc_t paw_proto_desc = {
  .name             = {'P','A','W', 0},
  .type             = RF_PROTOCOL_PAW,
  .modulation_type  = RF_MODULATION_TYPE_2FSK,
  .preamble_type    = RF_PREAMBLE_TYPE_AA,
  .preamble_size    = 10,
  .syncword         = {0xb4, 0x2b},
  .syncword_size    = 2,
  .net_id           = 0,
  .payload_type     = RF_PAYLOAD_DIRECT,
  .payload_size     = P3I_PAYLOAD_SIZE,
  .payload_offset   = 6,
  .crc_type         = RF_CHECKSUM_TYPE_CRC8_107,
  .crc_size         = 1,
  .bitrate          = RF_BITRATE_38400,
  .deviation        = RF_FREQUENCY_DEVIATION_12_5KHZ,
  .whitening        = RF_WHITENING_NONE,
  .bandwidth        = RF_RX_BANDWIDTH_SS_50KHZ,
  .air_time         = P3I_AIR_TIME,
  .tm_type          = RF_TIMING_INTERVAL,
  .tx_interval_min  = P3I_TX_INTERVAL_MIN,
  .tx_interval_max  = P3I_TX_INTERVAL_MAX,
  .slot0            = {0, 0},
  .slot1            = {0, 0}
};

bool paw_decode(void *packet, ufo_t *this_aircraft, ufo_t *target)
{
  uint8_t *payload = static_cast<uint8_t *>(packet);
  if (ADSL_Packet::checkPI(payload, P3I_PAYLOAD_SIZE) != 0) {
    uint8_t legacy[P3I_PAYLOAD_SIZE];
    for (size_t i = 0; i < sizeof(legacy); ++i) {
      legacy[i] = payload[i] ^ pgm_read_byte(&whitening_pattern[i]);
    }
    return legacy[0] == '$' && p3i_decode(legacy, this_aircraft, target);
  }

  if (!adsl_decode(payload, this_aircraft, target)) {
    return false;
  }
  if (target->addr_type != ADDR_TYPE_FLARM &&
      target->addr_type != ADDR_TYPE_ICAO) {
    target->addr_type = target->addr >= 0xFF0000 ?
                        ADDR_TYPE_FLARM : ADDR_TYPE_ICAO;
  }
  target->protocol = RF_PROTOCOL_PAW;
  return true;
}

size_t paw_encode(void *packet, ufo_t *aircraft)
{
  size_t size = adsl_encode(packet, aircraft);
  if (size != P3I_PAYLOAD_SIZE) {
    Serial.println(F("PAW: unexpected ADS-L packet size"));
    return 0;
  }
  return size;
}
#endif
