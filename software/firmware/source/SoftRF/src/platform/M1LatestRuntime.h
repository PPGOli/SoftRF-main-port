/*
 * Runtime collision-alarm inputs for the M1.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_LATEST_RUNTIME_H
#define SOFTRF_M1_LATEST_RUNTIME_H

#include <math.h>
#include <stdint.h>
#include <protocol.h>
#include "M1LatestTracker.h"

enum M1LatestStatus {
  M1_LATEST_OK,
  M1_LATEST_STALE,
  M1_LATEST_UNKNOWN_SOURCE,
  M1_LATEST_INVALID
};

template <typename Aircraft>
static inline M1LatestStatus M1Latest_evaluate(
    const Aircraft &own, const Aircraft &target,
    const WindOwnshipProjection *own_projection, bool own_airborne,
    bool suppress_paraglider, uint32_t now_seconds, uint32_t now_ms,
    uint8_t paraglider_type, uint8_t glider_type, uint8_t towplane_type,
    M1LatestFallbackResult *out)
{
  if (!out) return M1_LATEST_INVALID;
  M1LatestFallbackResult result = {0, false};
  *out = result;

  if (!own_airborne || (target.m1_target_airborne_known &&
                        !target.m1_target_airborne)) {
    *out = result;
    return M1_LATEST_OK;
  }

  if ((uint32_t)(now_seconds - (uint32_t)own.timestamp) > 2 ||
      (uint32_t)(now_seconds - (uint32_t)target.timestamp) > 2)
    return M1_LATEST_STALE;

  if (target.protocol == RF_PROTOCOL_ADSB_UAT) {
    if (!target.m1_target_tisb_known) return M1_LATEST_UNKNOWN_SOURCE;
    if (target.m1_target_tisb) {
      *out = result;
      return M1_LATEST_OK;
    }
  } else if (target.protocol != RF_PROTOCOL_LEGACY &&
             target.protocol != RF_PROTOCOL_ADSL_860 &&
             target.protocol != RF_PROTOCOL_PAW &&
             target.protocol != RF_PROTOCOL_OGNTP &&
             target.protocol != RF_PROTOCOL_FANET) {
    return M1_LATEST_UNKNOWN_SOURCE;
  }

  if (!target.m1_target_airborne_known) {
    if (target.protocol != RF_PROTOCOL_OGNTP ||
        !isfinite(target.speed) || target.speed <= 30.0f) {
      *out = result;
      return target.protocol == RF_PROTOCOL_OGNTP ?
             M1_LATEST_OK : M1_LATEST_UNKNOWN_SOURCE;
    }
  }

  const M1LatestTracker &history = target.m1_latest_history;
  if (!own_projection || !own_projection->sampled || !history.sampled ||
      (uint32_t)(now_ms - own_projection->timestamp) > 5500 ||
      (uint32_t)(now_ms - history.sample_ms) > 5500)
    return M1_LATEST_STALE;

  if (!isfinite(own.speed) || own.speed < 0 ||
      !isfinite(target.speed) || target.speed < 0 ||
      !isfinite(own.course) || own.course < 0 || own.course > 360 ||
      !isfinite(target.course) || target.course < 0 || target.course > 360 ||
      !isfinite(target.distance) || target.distance < 0 ||
      !isfinite(target.bearing) || target.bearing < 0 ||
      target.bearing >= 360)
    return M1_LATEST_INVALID;

  M1LatestAlarmInput input = {};
  input.traffic.distance = target.distance;
  input.traffic.altitude_difference = target.altitude - own.altitude;
  input.traffic.relative_climb_fpm = target.vs - own.vs;
  input.traffic.bearing = target.bearing;
  input.traffic.own_speed = own.speed * 0.51444444f;
  input.traffic.own_course = own.course;
  input.traffic.own_turnrate = own_projection->ground_turnrate;
  input.traffic.target_speed = target.speed * 0.51444444f;
  input.traffic.target_course = target.course;
  input.traffic.target_turnrate = history.projection.turnrate;
  input.traffic.directional = true;
  input.traffic.history_valid = history.previous_valid &&
      (uint32_t)(history.sample_ms - history.previous_ms) <= 3000;
  input.target_tisb = target.m1_target_tisb_known && target.m1_target_tisb;
  input.target_relayed = target.m1_target_relayed;
  input.target_fanet = target.protocol == RF_PROTOCOL_FANET;
  input.target_v7 = target.m1_v7_motion;
  input.target_paraglider = target.aircraft_type == paraglider_type;
  input.own_paraglider = own.aircraft_type == paraglider_type;
  input.suppress_paraglider = suppress_paraglider;
  input.own_glider = own.aircraft_type == glider_type;
  input.own_towplane = own.aircraft_type == towplane_type;
  input.target_glider = target.aircraft_type == glider_type;
  input.target_towplane = target.aircraft_type == towplane_type;
  input.own_projection_valid = true;
  input.other_projection_valid = true;
  input.own.circling = own_projection->circling;
  input.own.projection_ms = own_projection->projection_ms;
  input.other.circling = history.circling;
  input.other.projection_ms = history.projection.projection_ms;
  for (int i = 0; i < 6; ++i) {
    input.own.north[i] = own_projection->north[i];
    input.own.east[i] = own_projection->east[i];
    input.other.north[i] = history.projection.north[i];
    input.other.east[i] = history.projection.east[i];
  }
  if (target.distance <= 3000) {
    const float radians = 0.01745329251994329577f;
    input.dx_m = (int32_t)(target.distance * sinf(radians * target.bearing));
    input.dy_m = (int32_t)(target.distance * cosf(radians * target.bearing));
  }

  if (!M1Latest_alarm(input, &result)) return M1_LATEST_INVALID;
  *out = result;
  return M1_LATEST_OK;
}

static inline int8_t M1Latest_alarm_level(uint8_t level)
{
  return level > 1 && level <= 4 ? (int8_t)(level - 1) : 0;
}

static inline int8_t M1Latest_track_alarm(
    M1LatestAlertState *state, M1LatestStatus status,
    const M1LatestFallbackResult &alarm)
{
  if (!state) return 0;
  M1LatestFallbackResult current = status == M1_LATEST_OK ?
                                   alarm : M1LatestFallbackResult{0, false};
  bool notify = false;
  if (!M1Latest_alert_update(state, current, &notify)) {
    *state = {};
    return 0;
  }
  if (notify) {
    M1Latest_alert_notified(state, current.level);
    state->notification_pending = true;
  }
  return M1Latest_alarm_level(current.level);
}

static inline bool M1Latest_take_notification(M1LatestAlertState *state)
{
  if (!state || !state->notification_pending) return false;
  state->notification_pending = false;
  return true;
}

#endif
