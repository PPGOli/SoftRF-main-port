/*
 * M1 traffic filtering.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_TRAFFIC_H
#define SOFTRF_M1_TRAFFIC_H

#include <stdint.h>
#include <stddef.h>
#include <protocol.h>

static inline bool M1Traffic_ignored(uint32_t ignored, uint32_t aircraft,
                                     uint8_t protocol)
{
  return protocol != RF_PROTOCOL_FANET && ignored != 0 && ignored == aircraft;
}

static inline bool M1Traffic_adsb(uint8_t protocol)
{
  return protocol == RF_PROTOCOL_ADSB_1090 || protocol == RF_PROTOCOL_ADSB_UAT;
}

static inline bool M1Traffic_radio_with_relay_state(uint8_t protocol)
{
  return protocol == RF_PROTOCOL_LEGACY || protocol == RF_PROTOCOL_ADSL_860 ||
         protocol == RF_PROTOCOL_PAW || protocol == RF_PROTOCOL_OGNTP;
}

template <typename Traffic>
static inline bool M1Traffic_accept_update(const Traffic &tracked,
                                            const Traffic &incoming,
                                            uint32_t now_seconds,
                                            uint32_t expiry_seconds)
{
  const uint32_t age = now_seconds - (uint32_t)tracked.timestamp;
  if (age > expiry_seconds) return true;

  const bool old_adsb = M1Traffic_adsb(tracked.protocol);
  const bool new_adsb = M1Traffic_adsb(incoming.protocol);
  if (new_adsb && M1Traffic_radio_with_relay_state(tracked.protocol) &&
      !tracked.m1_target_relayed && age <= 5)
    return false;
  if (old_adsb && M1Traffic_radio_with_relay_state(incoming.protocol) &&
      incoming.m1_target_relayed)
    return false;
  if (old_adsb && new_adsb &&
      incoming.m1_target_tisb_known && incoming.m1_target_tisb &&
      tracked.m1_target_tisb_known && !tracked.m1_target_tisb)
    return false;
  return true;
}

template <typename Traffic>
static inline int M1Traffic_follow_slot(const Traffic *traffic, size_t count,
                                        const Traffic &incoming, uint32_t follow_id)
{
  int farthest = -1, lowest = -1, followed = -1, farthest_unalarmed = -1;
  for (size_t i = 0; i < count; ++i) {
    if (traffic[i].addr == follow_id) {
      followed = (int)i;
      continue;
    }
    if (incoming.alarm_level >= traffic[i].alarm_level &&
        (farthest < 0 || traffic[i].distance > traffic[farthest].distance))
      farthest = (int)i;
    if (lowest < 0 || traffic[i].alarm_level < traffic[lowest].alarm_level)
      lowest = (int)i;
    if (traffic[i].alarm_level == 0 &&
        (farthest_unalarmed < 0 ||
         traffic[i].distance > traffic[farthest_unalarmed].distance))
      farthest_unalarmed = (int)i;
  }
  if (incoming.addr == follow_id) return farthest_unalarmed;
  if (lowest >= 0 && incoming.alarm_level > traffic[lowest].alarm_level)
    return lowest;
  if (followed >= 0 && incoming.alarm_level > traffic[followed].alarm_level)
    return followed;
  if (farthest >= 0 && incoming.distance < traffic[farthest].distance)
    return farthest;
  return -1;
}

static inline bool M1Traffic_export_followed(uint32_t follow_id, uint32_t addr,
                                             float distance)
{
  return follow_id != 0 && addr == follow_id && distance <= 99000.0f;
}

template <typename Traffic>
static inline void M1Traffic_export_order(const Traffic *traffic, size_t count,
                                         uint32_t follow_id, int *order)
{
  bool found = false;
  for (size_t i = 0; i < count; ++i) {
    order[i] = (int)i;
    if (follow_id && traffic[i].addr == follow_id) found = true;
  }
  if (!found) return;
  size_t next = 0;
  for (size_t i = 0; i < count; ++i)
    if (traffic[i].addr && traffic[i].alarm_level > 0) order[next++] = (int)i;
  for (size_t i = 0; i < count; ++i)
    if (traffic[i].addr == follow_id && traffic[i].alarm_level <= 0)
      order[next++] = (int)i;
  for (size_t i = 0; i < count; ++i)
    if (traffic[i].addr != follow_id &&
        (!traffic[i].addr || traffic[i].alarm_level <= 0))
      order[next++] = (int)i;
}

#endif
