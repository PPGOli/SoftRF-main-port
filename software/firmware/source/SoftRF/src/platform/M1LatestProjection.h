/*
 * Closest-approach portion of Moshe Braner's SoftRF-MB Alarm_Latest.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_LATEST_PROJECTION_H
#define SOFTRF_M1_LATEST_PROJECTION_H

#include <math.h>
#include <stdint.h>

struct M1LatestAircraft {
  int16_t north[6], east[6];
  int8_t circling;
  uint32_t projection_ms;
};

struct M1LatestApproach {
  int8_t level; // SoftRF-MB levels: none, close, low, important, urgent
  int8_t time;
};

struct M1LatestFallbackInput {
  float distance, altitude_difference, relative_climb_fpm;
  float bearing, own_speed, own_course, own_turnrate;
  float target_speed, target_course, target_turnrate;
  bool directional, history_valid;
};

struct M1LatestFallbackResult {
  int8_t level;
  bool retrigger;
};

struct M1LatestAlertState {
  int8_t alerted_level;
  bool notification_pending;
};

static inline bool M1Latest_alert_update(
    M1LatestAlertState *state, const M1LatestFallbackResult &alarm,
    bool *should_notify)
{
  if (!state || !should_notify || state->alerted_level < 0 ||
      state->alerted_level > 4 || alarm.level < 0 || alarm.level > 4)
    return false;
  M1LatestAlertState next = *state;
  if (alarm.retrigger && next.alerted_level > 0) --next.alerted_level;
  if (alarm.level < next.alerted_level) next.alerted_level = alarm.level + 1;
  *should_notify = alarm.level > 1 && alarm.level > next.alerted_level;
  *state = next;
  return true;
}

static inline bool M1Latest_alert_notified(M1LatestAlertState *state, int8_t level)
{
  if (!state || level < 2 || level > 4) return false;
  state->alerted_level = level;
  return true;
}

static inline bool M1Latest_adjusted_distance(
    const M1LatestFallbackInput &input, float *altitude, float *distance)
{
  if (!altitude || !distance || !isfinite(input.distance) ||
      input.distance < 0 || !isfinite(input.altitude_difference) ||
      !isfinite(input.relative_climb_fpm)) return false;
  float delta = input.altitude_difference;
  if (input.directional) {
    float climb = input.relative_climb_fpm;
    if (climb > 2000) climb = 2000;
    if (climb < -2000) climb = -2000;
    float change = climb * 0.05f;
    if (delta > 0 && change < 0) {
      delta += change;
      if (delta < 0) delta = 0;
    } else if (delta < 0 && change > 0) {
      delta += change;
      if (delta > 0) delta = 0;
    }
    if (delta > 30) delta -= 30;
    else if (delta < -30) delta += 30;
    else delta = 0;
  }
  float adjusted = input.distance + 5.0f * fabsf(delta);
  if (!isfinite(adjusted)) return false;
  *altitude = delta;
  *distance = adjusted;
  return true;
}

static inline bool M1Latest_distance_fallback(
    const M1LatestFallbackInput &input, M1LatestFallbackResult *out)
{
  float altitude, distance;
  if (!out || !M1Latest_adjusted_distance(input, &altitude, &distance))
    return false;
  M1LatestFallbackResult result = {0, false};
  if (input.distance <= 1500 && fabsf(altitude) <= 80) {
    result.retrigger = distance < 250;
    result.level = distance < 400 ? 4 : distance < 700 ? 3 :
                   distance < 1000 ? 2 : distance < 1500 ? 1 : 0;
  }
  *out = result;
  return true;
}

static inline bool M1Latest_vector_fallback(
    const M1LatestFallbackInput &input, M1LatestFallbackResult *out)
{
  float altitude, distance;
  if (!out || !M1Latest_adjusted_distance(input, &altitude, &distance) ||
      !isfinite(input.bearing) || input.bearing < 0 || input.bearing >= 360 ||
      !isfinite(input.own_speed) || input.own_speed < 0 ||
      !isfinite(input.target_speed) || input.target_speed < 0 ||
      !isfinite(input.own_course) || input.own_course < 0 || input.own_course > 360 ||
      !isfinite(input.target_course) || input.target_course < 0 || input.target_course > 360 ||
      !isfinite(input.own_turnrate) || !isfinite(input.target_turnrate))
    return false;
  if (!input.directional || input.target_speed == 0 || !input.history_valid)
    return M1Latest_distance_fallback(input, out);

  M1LatestFallbackResult result = {0, false};
  if (input.distance > 3000 || fabsf(altitude) > 80 ||
      input.distance > (input.own_speed + input.target_speed) * (19.0f * 0.51444444f)) {
    *out = result;
    return true;
  }
  if (fabsf(input.own_turnrate) > 3 || fabsf(input.target_turnrate) > 3)
    return M1Latest_distance_fallback(input, out);
  if (fabsf(altitude) < 80) {
    const float radians = 0.01745329251994329577f;
    const float degrees = 57.29577951308232f;
    float own = input.own_course * radians;
    float target = input.target_course * radians;
    float vx = input.own_speed * sinf(own) - input.target_speed * sinf(target);
    float vy = input.own_speed * cosf(own) - input.target_speed * cosf(target);
    float speed = hypotf(vx, vy) * 0.51444444f;
    if (!isfinite(speed)) return false;
    if (speed > 2) {
      float time = distance / speed;
      float direction = atan2f(vx, vy) * degrees;
      if (direction < 0) direction += 360;
      float angle = fabsf(direction - input.bearing);
      if (angle > 180) angle = 360 - angle;
      if (angle < 10 && speed > 6)
        result.level = time < 9 ? 4 : time < 13 ? 3 :
                       time < 19 ? 2 : time < 30 ? 1 : 0;
      else if (angle < 20)
        result.level = time < 6 ? 4 : time < 9 ? 3 :
                       time < 13 ? 2 : time < 19 ? 1 : 0;
      else if (angle < 30)
        result.level = time < 6 ? 3 : time < 9 ? 2 : time < 13 ? 1 : 0;
      result.retrigger = result.level >= 2 && time < 6;
    }
  }
  *out = result;
  return true;
}

static inline bool M1Latest_projected_approach(
    const M1LatestAircraft &own, const M1LatestAircraft &other,
    int32_t dx_m, int32_t dy_m, float altitude_difference,
    float relative_climb_fpm, M1LatestApproach *out)
{
  if (!out || dx_m < -3000 || dx_m > 3000 || dy_m < -3000 || dy_m > 3000 ||
      !isfinite(altitude_difference) || fabsf(altitude_difference) > 100000 ||
      !isfinite(relative_climb_fpm) ||
      own.circling < -1 || own.circling > 1 ||
      other.circling < -1 || other.circling > 1)
    return false;

  M1LatestApproach result = {0, 30};
  int dz = (int)altitude_difference;
  int adjdz = dz < 0 ? -dz : dz;
  int64_t speed_squared = 0;
  if (dz < 0 && !other.circling && relative_climb_fpm > 400)
    speed_squared = (int64_t)other.east[0] * other.east[0] +
                    (int64_t)other.north[0] * other.north[0];
  else if (dz > 0 && !own.circling && relative_climb_fpm < -400)
    speed_squared = (int64_t)own.east[0] * own.east[0] +
                    (int64_t)own.north[0] * own.north[0];

  bool zoom = false;
  int factor = 64;
  if (speed_squared > 20 * 20 * 4 * 4) {
    int64_t excess = speed_squared - 20 * 20 * 4 * 4;
    adjdz -= (int)(excess / 512);
    if (excess > 8000) {
      zoom = true;
      factor = 64 - (int)((int64_t)(5 * 16 * 64) *
                          (dz < 0 ? -dz : dz) / speed_squared);
      if (factor < 48) factor = 48;
    }
  }
  adjdz -= 30;
  if (adjdz < 0) adjdz = 0;
  if (adjdz > 60) {
    *out = result;
    return true;
  }

  int32_t own_x[19], own_y[19], other_x[19], other_y[19];
  for (int i = 0; i < 6; ++i) {
    int ox = own.east[i], oy = own.north[i];
    int tx = other.east[i], ty = other.north[i];
    if (zoom && dz > 15) {
      ox = (int)((int64_t)ox * factor >> 6);
      oy = (int)((int64_t)oy * factor >> 6);
    } else if (zoom && dz < -15) {
      tx = (int)((int64_t)tx * factor >> 6);
      ty = (int)((int64_t)ty * factor >> 6);
    }
    for (int j = 0; j < 3; ++j) {
      own_x[i * 3 + j] = ox;
      own_y[i * 3 + j] = oy;
      other_x[i * 3 + j] = tx;
      other_y[i * 3 + j] = ty;
    }
  }
  own_x[18] = own_x[17]; own_y[18] = own_y[17];
  other_x[18] = other_x[17]; other_y[18] = other_y[17];

  int64_t dx = (int64_t)dx_m * 4, dy = (int64_t)dy_m * 4;
  int i = 0, j = 0;
  int32_t offset = (int32_t)(other.projection_ms - own.projection_ms);
  if (offset > 500) {
    j = 1;
    dx -= own_x[0]; dy -= own_y[0];
  } else if (offset < -500) {
    i = 1;
    dx += other_x[0]; dy += other_y[0];
  }
  int64_t vertical = (int64_t)adjdz * 8;
  int64_t vertical_squared = vertical * vertical;
  int64_t current = dx * dx + dy * dy + vertical_squared;
  int64_t minimum = 200 * 200 * 4 * 4;
  int32_t min_vx = 0, min_vy = 0;
  for (int t = 0; t < 18; ++t, ++i, ++j) {
    int32_t vx = other_x[i] - own_x[j], vy = other_y[i] - own_y[j];
    dx += vx; dy += vy;
    int64_t distance = dx * dx + dy * dy + vertical_squared;
    if (distance < minimum) {
      minimum = distance;
      min_vx = vx; min_vy = vy;
      result.time = t;
    }
  }
  if (current <= minimum || result.time == 0) {
    *out = result;
    return true;
  }
  bool gaggling = own.circling != 0 && own.circling == other.circling;
  if (minimum < 40 * 40 * 4 * 4) {
    result.level = result.time < 9 ? 4 : result.time < 13 ? 3 : 2;
  } else if (minimum < 70 * 70 * 4 * 4 && !gaggling) {
    result.level = result.time < 6 ? 4 : result.time < 9 ? 3 :
                   result.time < 13 ? 2 : 1;
  } else if (minimum < 120 * 120 * 4 * 4 && !gaggling) {
    result.level = result.time < 6 ? 3 : result.time < 9 ? 2 :
                   result.time < 13 ? 1 : 0;
  }
  int64_t relative_speed_squared = (int64_t)min_vx * min_vx +
                                   (int64_t)min_vy * min_vy;
  if (result.level > 0 && relative_speed_squared < 6 * 6 * 4 * 4) {
    --result.level;
    if (relative_speed_squared < 4 * 4 * 4 * 4) {
      --result.level;
      if (relative_speed_squared < 2 * 2 * 4 * 4) --result.level;
    }
    if (result.level < 0) result.level = 0;
  }
  *out = result;
  return true;
}

struct M1LatestAlarmInput {
  M1LatestFallbackInput traffic;
  M1LatestAircraft own, other;
  int32_t dx_m, dy_m;
  bool target_tisb, target_relayed, target_fanet, target_v7;
  bool target_paraglider, own_paraglider, suppress_paraglider;
  bool target_glider, target_towplane, own_glider, own_towplane;
  bool own_projection_valid, other_projection_valid;
};

// Airborne state, freshness, and alert-level hysteresis are handled by the caller.
static inline bool M1Latest_alarm(
    const M1LatestAlarmInput &input, M1LatestFallbackResult *out)
{
  if (!out) return false;
  M1LatestFallbackResult result = {0, false};
  const M1LatestFallbackInput &traffic = input.traffic;
  float altitude, distance;
  if (!M1Latest_adjusted_distance(traffic, &altitude, &distance) ||
      !isfinite(traffic.own_speed) || traffic.own_speed < 0 ||
      !isfinite(traffic.target_speed) || traffic.target_speed < 0 ||
      !isfinite(traffic.own_turnrate) || !isfinite(traffic.target_turnrate))
    return false;

  if (traffic.directional &&
      ((input.own_towplane && input.target_glider) ||
       (input.own_glider && input.target_towplane))) {
    if (!isfinite(traffic.own_course) || traffic.own_course < 0 ||
        traffic.own_course > 360 || !isfinite(traffic.target_course) ||
        traffic.target_course < 0 || traffic.target_course > 360)
      return false;
    float course_difference = fabsf(traffic.own_course - traffic.target_course);
    if (traffic.distance <= 130 &&
        fabsf(traffic.own_speed - traffic.target_speed) <= 10 * 0.51444444f &&
        (course_difference <= 20 || course_difference >= 340) &&
        fabsf(traffic.own_turnrate - traffic.target_turnrate) <= 6 &&
        fabsf(traffic.altitude_difference) <= 80) {
      *out = result;
      return true;
    }
  }

  if (input.target_paraglider) {
    if (input.suppress_paraglider) {
      *out = result;
      return true;
    }
    if (input.own_paraglider)
      return M1Latest_distance_fallback(traffic, out);
  }
  if (traffic.distance > 3000 || input.target_tisb) {
    *out = result;
    return true;
  }
  if (!traffic.directional || traffic.target_speed == 0)
    return M1Latest_distance_fallback(traffic, out);
  if (input.target_relayed || input.target_fanet)
    return M1Latest_vector_fallback(traffic, out);

  float speed_sum = traffic.own_speed + traffic.target_speed;
  if (!isfinite(speed_sum) || speed_sum > 10000 || fabsf(altitude) > 100000)
    return false;
  if (traffic.distance > speed_sum * (19.0f * 0.51444444f)) {
    *out = result;
    return true;
  }
  int velocity = (int)speed_sum;
  int zoom_allowance = (velocity * velocity) >> 8;
  if ((int)fabsf(altitude) - zoom_allowance > 80) {
    *out = result;
    return true;
  }
  if (input.target_v7 && fabsf(traffic.own_turnrate) < 2 &&
      fabsf(traffic.target_turnrate) < 2)
    return M1Latest_vector_fallback(traffic, out);
  if (!input.own_projection_valid || !input.other_projection_valid) return false;
  if (fabsf(traffic.own_turnrate) < 2 && fabsf(traffic.target_turnrate) < 2)
    return M1Latest_vector_fallback(traffic, out);

  M1LatestApproach approach;
  if (!M1Latest_projected_approach(input.own, input.other,
          input.dx_m, input.dy_m, traffic.altitude_difference,
          traffic.relative_climb_fpm, &approach)) return false;
  result.level = approach.level;
  result.retrigger = approach.level >= 2 && approach.time < 6;
  *out = result;
  return true;
}

#endif
