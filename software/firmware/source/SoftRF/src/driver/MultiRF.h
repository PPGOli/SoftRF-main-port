/*
 * Time-slot protocol selection adapted from SoftRF-MB.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#ifndef SOFTRF_MULTIRF_H
#define SOFTRF_MULTIRF_H

#include <stdint.h>
#include <stddef.h>
#include <protocol.h>

static const uint8_t RF_MULTI_DISABLED = 0xff;

struct MultiRFSlot {
  uint8_t receive;
  uint8_t transmit;
};

struct MultiRFTime {
  uint32_t second;
  uint16_t start;
  uint16_t end;
  uint8_t slot;
};

static inline MultiRFTime MultiRF_time(uint32_t second, uint16_t phase)
{
  // SoftRF-MB uses a PPS reference shifted by 25 ms.
  if (phase < 405) {
    MultiRFTime result = {second - 1, 825, 1405, 1};
    return result;
  }
  if (phase < 825) {
    MultiRFTime result = {second, 405, 825, 0};
    return result;
  }
  MultiRFTime result = {second, 825, 1405, 1};
  return result;
}

static inline uint32_t MultiRF_flr_time(uint32_t second, uint16_t phase)
{
  return MultiRF_time(second, phase).second;
}

static inline uint16_t MultiRF_tx_start(const MultiRFTime &time, uint8_t protocol)
{
  if (!time.slot && protocol == RF_PROTOCOL_ADSL_860) return time.start + 75;
  return time.start + (time.slot ? 5 : 25);
}

static inline bool MultiRF_supported(uint8_t protocol)
{
  return protocol == RF_PROTOCOL_LEGACY || protocol == RF_PROTOCOL_OGNTP ||
         protocol == RF_PROTOCOL_ADSL_860 || protocol == RF_PROTOCOL_FANET ||
         protocol == RF_PROTOCOL_PAW;
}

static inline bool MultiRF_valid(uint8_t primary, uint8_t alternate)
{
  return MultiRF_supported(primary) &&
         (alternate == RF_MULTI_DISABLED ||
          (MultiRF_supported(alternate) && alternate != primary));
}

static inline uint8_t MultiRF_fanet_paw_receive(uint8_t primary, uint32_t time)
{
  uint8_t phase = time & 7;
  return phase == 0 || phase == 5 ||
         (phase == 2 && primary == RF_PROTOCOL_PAW) ?
         RF_PROTOCOL_PAW : RF_PROTOCOL_FANET;
}

static inline MultiRFSlot MultiRF_select(uint8_t primary, uint8_t alternate,
                                         uint32_t time, uint8_t slot,
                                         bool flr_adsl = false)
{
  MultiRFSlot result = {primary, primary};
  if (alternate == RF_MULTI_DISABLED && !flr_adsl) return result;

  bool fanet = primary == RF_PROTOCOL_FANET || alternate == RF_PROTOCOL_FANET;
  bool paw = primary == RF_PROTOCOL_PAW || alternate == RF_PROTOCOL_PAW;
  bool fourth_second = (time & 3) == 3;

  if (alternate == RF_MULTI_DISABLED) {
    if (flr_adsl && !slot) {
      if (fanet || paw) {
        result.receive = RF_PROTOCOL_FLR_ADSL;
        result.transmit = fourth_second ? RF_PROTOCOL_ADSL_860 : RF_PROTOCOL_LEGACY;
      } else if (primary != RF_PROTOCOL_OGNTP || fourth_second) {
        result.receive = RF_PROTOCOL_FLR_ADSL;
      }
    }
  } else if ((primary == RF_PROTOCOL_LEGACY && alternate == RF_PROTOCOL_ADSL_860) ||
      (primary == RF_PROTOCOL_ADSL_860 && alternate == RF_PROTOCOL_LEGACY)) {
    if (!slot) result.receive = RF_PROTOCOL_FLR_ADSL;
    if (!slot && fourth_second) result.transmit = alternate;
  } else if (fanet && paw) {
    result.receive = MultiRF_fanet_paw_receive(primary, slot ? time : time - 1);
    result.transmit = slot && ((time & 7) == 3 || (time & 7) == 6) ?
                      RF_PROTOCOL_FANET : RF_PROTOCOL_PAW;
    if (!slot) {
      if (flr_adsl) {
        result.receive = RF_PROTOCOL_FLR_ADSL;
        result.transmit = fourth_second ? RF_PROTOCOL_ADSL_860 : RF_PROTOCOL_LEGACY;
      } else {
        result.transmit = RF_MULTI_DISABLED;
      }
    }
  } else if (fanet || paw) {
    uint8_t slow = fanet ? RF_PROTOCOL_FANET : RF_PROTOCOL_PAW;
    uint8_t other = primary == slow ? alternate : primary;
    if (!slot) {
      result.receive = other;
      result.transmit = other;
      if (flr_adsl && (fourth_second || other != RF_PROTOCOL_OGNTP ||
                       primary != slow)) {
        result.receive = RF_PROTOCOL_FLR_ADSL;
      }
      if (flr_adsl && fourth_second) {
        result.transmit = other == RF_PROTOCOL_ADSL_860 ?
                          RF_PROTOCOL_LEGACY : RF_PROTOCOL_ADSL_860;
      }
    } else {
      result.receive = fanet && fourth_second ?
                       static_cast<uint8_t>(flr_adsl ? RF_PROTOCOL_FLR_ADSL :
                                                       RF_PROTOCOL_LEGACY) :
                       slow;
      result.transmit = slow;
    }
  } else if (fourth_second &&
             ((alternate == RF_PROTOCOL_OGNTP && slot == 1) ||
              (alternate != RF_PROTOCOL_OGNTP && slot == 0))) {
    result.transmit = alternate;
  }
  if (flr_adsl && !slot && !fanet && !paw) {
    if (primary != RF_PROTOCOL_OGNTP || fourth_second) {
      result.receive = RF_PROTOCOL_FLR_ADSL;
    }
    if (alternate == RF_PROTOCOL_OGNTP && primary != RF_PROTOCOL_ADSL_860 &&
        (time & 7) == 3) {
      result.transmit = RF_PROTOCOL_ADSL_860;
    }
  }
  if (flr_adsl && slot && !fanet && !paw &&
      alternate == RF_PROTOCOL_OGNTP && primary != RF_PROTOCOL_ADSL_860 &&
      (time & 7) == 3) {
    result.transmit = primary;
  }
  return result;
}

static inline uint8_t MultiRF_decode_combined(uint8_t *frame, size_t *length)
{
  if (!frame || !length || *length < 29) return RF_MULTI_DISABLED;

  uint8_t protocol;
  size_t decoded_length;
  if (frame[0] == 0x63 && frame[1] == 0xf5) {
    protocol = RF_PROTOCOL_LEGACY;
    decoded_length = 26;
  } else if (frame[0] == 0xe4 && frame[1] == 0x96) {
    protocol = RF_PROTOCOL_ADSL_860;
    decoded_length = 24;
  } else {
    return RF_MULTI_DISABLED;
  }

  for (size_t i = 0; i < decoded_length; ++i) {
    frame[i] = (uint8_t) ((frame[i + 2] << 7) | (frame[i + 3] >> 1));
  }
  *length = decoded_length;
  return protocol;
}

#endif
