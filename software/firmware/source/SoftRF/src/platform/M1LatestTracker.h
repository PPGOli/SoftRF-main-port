/*
 * Per-target history for the M1 collision projection, adapted from the
 * SoftRF-MB traffic history logic. Not connected to collision alarms.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_LATEST_TRACKER_H
#define SOFTRF_M1_LATEST_TRACKER_H

#include <stddef.h>
#include "../WindMotion.h"
#include "M1LatestProjection.h"

struct M1LatestTracker {
  bool sampled, previous_valid, v7;
  uint8_t protocol;
  uint32_t sample_ms, previous_ms;
  float latitude, longitude, altitude, previous_heading;
  int8_t circling;
  WindTrafficProjection projection;
};

static inline bool M1LatestTracker_update(
    M1LatestTracker *history, uint8_t protocol, uint32_t sample_ms,
    float latitude, float longitude, float altitude, float speed_mps,
    float course, float wind_north, float wind_east, bool v7,
    float v7_turnrate, int8_t v7_circling)
{
  if (!history || !isfinite(latitude) || latitude < -90 || latitude > 90 ||
      !isfinite(longitude) || longitude < -180 || longitude > 180 ||
      !isfinite(altitude)) return false;
  M1LatestTracker next = *history;
  if (next.sampled && (next.protocol != protocol || next.v7 != v7)) next = {};
  if (next.sampled && next.latitude == latitude &&
      next.longitude == longitude && next.altitude == altitude) return true;
  if (next.sampled && (int32_t)(sample_ms - next.sample_ms) <= 0) return false;
  if (next.sampled && (uint32_t)(sample_ms - next.sample_ms) > 10000) next = {};
  if (next.sampled && ((uint32_t)(sample_ms - next.sample_ms) > 1200 ||
      !next.previous_valid || (uint32_t)(sample_ms - next.previous_ms) > 2600)) {
    next.previous_valid = true;
    next.previous_ms = next.sample_ms;
    next.previous_heading = next.projection.heading;
  }

  WindTrafficProjection projection = {};
  if (v7) {
    if (!WindMotion_project_v7(speed_mps, course, v7_turnrate, v7_circling,
                               wind_north, wind_east,
                               projection.north, projection.east)) return false;
    const float radians = 0.01745329251994329577f;
    const float degrees = 57.29577951308232f;
    projection.heading = atan2f(speed_mps * sinf(radians * course) - wind_east,
                                speed_mps * cosf(radians * course) - wind_north) * degrees;
    if (projection.heading < 0) projection.heading += 360;
    projection.turnrate = v7_turnrate;
    projection.projection_ms = sample_ms;
  } else if (!WindMotion_project_traffic(
                 &projection, sample_ms, speed_mps, course, wind_north, wind_east,
                 next.previous_valid, next.previous_ms, next.previous_heading,
                 next.sampled ? next.projection.turnrate : 0)) {
    return false;
  }
  next.sampled = true;
  next.v7 = v7;
  next.protocol = protocol;
  next.sample_ms = sample_ms;
  next.latitude = latitude;
  next.longitude = longitude;
  next.altitude = altitude;
  next.circling = v7 ? v7_circling : 0;
  next.projection = projection;
  *history = next;
  return true;
}

template <typename Target>
static inline bool M1LatestTracker_prepare(
    Target *target, const Target *tracked, size_t count, uint32_t now_seconds,
    uint32_t expiry_seconds, uint32_t receive_ms, float wind_north, float wind_east)
{
  if (!target || (!tracked && count)) return false;
  M1LatestTracker history = {};
  M1LatestAlertState alert = {};
  for (size_t i = 0; i < count; ++i) {
    if (target->addr && tracked[i].addr == target->addr &&
        (uint32_t)(now_seconds - tracked[i].timestamp) <= expiry_seconds) {
      history = tracked[i].m1_latest_history;
      alert = tracked[i].m1_latest_alert;
      break;
    }
  }
  uint32_t sample_ms = target->m1_v7_motion ? target->m1_v7_sample_ms : receive_ms;
  bool valid = M1LatestTracker_update(
      &history, target->protocol, sample_ms, target->latitude, target->longitude,
      target->altitude, target->speed * 0.51444444f, target->course,
      wind_north, wind_east, target->m1_v7_motion, target->m1_v7_turnrate,
      target->m1_v7_circling);
  target->m1_latest_history = valid ? history : M1LatestTracker{};
  target->m1_latest_alert = alert;
  return valid;
}

#endif
