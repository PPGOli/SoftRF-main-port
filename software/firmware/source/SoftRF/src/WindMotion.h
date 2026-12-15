/*
 * Ownship ground-track motion estimate.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_WIND_MOTION_H
#define SOFTRF_WIND_MOTION_H

#include <math.h>
#include <stdint.h>
#include <limits.h>

struct WindMotion {
  bool sampled, valid;
  uint32_t timestamp, observed_ms, last_turn;
  float course, rate, accumulated;
  int8_t direction, circling;
};

static inline void WindMotion_update(WindMotion *motion, bool valid,
                                     uint32_t timestamp, uint32_t now_ms,
                                     float course, float speed_mps)
{
  if (!valid || !isfinite(course) || course < 0.0f || course > 360.0f ||
      !isfinite(speed_mps) || speed_mps < 1.0f) {
    *motion = {};
    return;
  }
  int32_t elapsed = (int32_t)(timestamp - motion->timestamp);
  if (motion->sampled && elapsed < 600) {
    if ((uint32_t)(now_ms - motion->observed_ms) > 5500) *motion = {};
    return;
  }
  if (!motion->sampled) {
    motion->sampled = true;
    motion->timestamp = timestamp;
    motion->observed_ms = timestamp;
    motion->course = course;
    return;
  }

  uint32_t interval = (uint32_t)elapsed;
  float delta = course - motion->course;
  if (delta > 180.0f) delta -= 360.0f;
  else if (delta < -180.0f) delta += 360.0f;
  motion->timestamp = timestamp;
  motion->observed_ms = timestamp;
  motion->course = course;
  if (interval > 5500 || !isfinite(delta)) {
    motion->valid = false;
    motion->rate = motion->accumulated = 0;
    motion->direction = motion->circling = 0;
    return;
  }

  float rate = delta * 1000.0f / interval;
  if (fabsf(rate) < 2.0f || fabsf(rate) > 50.0f) rate = 0;
  if (interval < 1400 && motion->valid && motion->rate != 0)
    rate = 0.5f * (rate + motion->rate);
  motion->rate = rate;
  motion->valid = true;

  int8_t direction = rate > 2.0f ? 1 : rate < -2.0f ? -1 : 0;
  if (motion->direction && delta * motion->direction < 0) {
    motion->accumulated = 0;
    motion->direction = motion->circling = 0;
  }
  if (direction) {
    if (motion->direction != direction) {
      motion->accumulated = 0;
      motion->circling = 0;
      motion->direction = direction;
    }
    motion->last_turn = timestamp;
    motion->accumulated += fabsf(delta);
    if (motion->accumulated > 210.0f) motion->circling = direction;
  } else if ((uint32_t)(timestamp - motion->last_turn) > 5000) {
    motion->accumulated = 0;
    motion->direction = motion->circling = 0;
  }
}

static inline bool WindMotion_read(const WindMotion &motion, uint32_t now_ms,
                                   float *rate, int8_t *circling)
{
  if (!rate || !circling || !motion.valid ||
      (uint32_t)(now_ms - motion.observed_ms) > 5500)
    return false;
  *rate = motion.rate;
  *circling = motion.circling;
  return true;
}

struct WindOwnshipProjection {
  bool sampled;
  uint32_t timestamp, projection_ms;
  float course, heading, ground_turnrate;
  int8_t circling;
  int16_t north[6], east[6];
};

struct WindTrafficProjection {
  uint32_t projection_ms;
  float heading, turnrate;
  int16_t north[6], east[6];
};

struct WindCircleAverage {
  bool sampled, active, average_valid;
  uint8_t completed_circles, samples;
  int8_t direction;
  uint32_t previous_ms, start_ms;
  float previous_course, accumulated_turn;
  float min_speed, max_speed, min_course, max_course;
  float average_turnrate, average_airspeed;
};

static inline void WindMotion_circle_reset(WindCircleAverage *circle)
{
  if (circle) *circle = {};
}

static inline void WindMotion_circle_begin(WindCircleAverage *circle,
                                           uint32_t sample_ms, float course,
                                           float speed_mps)
{
  circle->sampled = true;
  circle->active = true;
  circle->samples = 1;
  circle->direction = 0;
  circle->previous_ms = circle->start_ms = sample_ms;
  circle->previous_course = course;
  circle->accumulated_turn = 0;
  circle->min_speed = circle->max_speed = speed_mps;
  circle->min_course = circle->max_course = course;
}

static inline bool WindMotion_circle_sample(WindCircleAverage *circle,
                                           uint32_t sample_ms, float course,
                                           float speed_mps)
{
  if (!circle || !isfinite(course) || course < 0 || course > 360 ||
      !isfinite(speed_mps) || speed_mps < 0)
    return false;
  if (!circle->sampled) {
    WindMotion_circle_begin(circle, sample_ms, course, speed_mps);
    return true;
  }

  uint32_t interval = sample_ms - circle->previous_ms;
  float delta = course - circle->previous_course;
  if (delta > 180) delta -= 360;
  else if (delta < -180) delta += 360;
  float turnrate = interval ? fabsf(delta) * 1000.0f / interval : 0;
  if (interval < 600 || interval > 5500 || !isfinite(delta) ||
      fabsf(delta) < 1 || fabsf(delta) > 45 ||
      turnrate < 2.0f || turnrate > 50.0f) {
    WindMotion_circle_reset(circle);
    WindMotion_circle_begin(circle, sample_ms, course, speed_mps);
    return false;
  }

  int8_t direction = delta > 0 ? 1 : -1;
  if (!circle->active || (circle->direction && circle->direction != direction)) {
    circle->completed_circles = 0;
    circle->average_valid = false;
    circle->average_turnrate = circle->average_airspeed = 0;
    WindMotion_circle_begin(circle, sample_ms, course, speed_mps);
    circle->direction = direction;
    return true;
  }
  circle->direction = direction;
  circle->previous_ms = sample_ms;
  circle->previous_course = course;
  circle->accumulated_turn += fabsf(delta);
  if (speed_mps < circle->min_speed) {
    circle->min_speed = speed_mps;
    circle->min_course = course;
  }
  if (speed_mps > circle->max_speed) {
    circle->max_speed = speed_mps;
    circle->max_course = course;
  }
  if (circle->samples < UINT8_MAX) ++circle->samples;
  if (circle->accumulated_turn < 360 || circle->samples < 12) return true;

  if (circle->completed_circles < UINT8_MAX) ++circle->completed_circles;
  uint32_t duration = sample_ms - circle->start_ms;
  float opposite_min_course = circle->min_course + 180.0f;
  if (opposite_min_course >= 360.0f) opposite_min_course -= 360.0f;
  float course_difference = fabsf(opposite_min_course - circle->max_course);
  if (course_difference > 180.0f) course_difference = 360.0f - course_difference;
  float wind_speed = 0.5f * (circle->max_speed - circle->min_speed);
  float average_airspeed = 0.5f * (circle->max_speed + circle->min_speed);
  float average_turnrate = duration ? 360000.0f / duration : 0;
  if (circle->completed_circles > 2 && course_difference < 30.0f &&
      wind_speed < 30.0f && average_turnrate >= 2.0f &&
      average_turnrate <= 50.0f && isfinite(average_airspeed)) {
    if (!circle->average_valid) {
      circle->average_turnrate = average_turnrate;
      circle->average_airspeed = average_airspeed;
      circle->average_valid = true;
    } else {
      circle->average_turnrate =
          0.8f * circle->average_turnrate + 0.2f * average_turnrate;
      circle->average_airspeed =
          0.8f * circle->average_airspeed + 0.2f * average_airspeed;
    }
  }

  WindMotion_circle_begin(circle, sample_ms, course, speed_mps);
  circle->direction = direction;
  return true;
}

// Non-V7 traffic projection adapted from SoftRF-MB project_that().
static inline bool WindMotion_project_traffic(
    WindTrafficProjection *out, uint32_t sample_ms, float speed_mps,
    float course, float wind_north, float wind_east, bool has_history,
    uint32_t previous_ms, float previous_heading, float previous_turnrate)
{
  if (!out || !isfinite(speed_mps) || speed_mps < 0 ||
      !isfinite(course) || course < 0 || course > 360 ||
      !isfinite(wind_north) || !isfinite(wind_east) ||
      !isfinite(previous_heading) || !isfinite(previous_turnrate))
    return false;
  uint32_t interval = sample_ms - previous_ms;
  if (has_history && interval == 0) return false;
  bool history = has_history && interval <= 3000;
  const float radians = 0.01745329251994329577f;
  const float degrees = 57.29577951308232f;
  const float air_north = 4.0f * (speed_mps * cosf(radians * course) - wind_north);
  const float air_east = 4.0f * (speed_mps * sinf(radians * course) - wind_east);
  float airspeed = hypotf(air_north, air_east);
  if (!isfinite(airspeed) || airspeed > INT16_MAX) return false;

  WindTrafficProjection next = {};
  next.projection_ms = sample_ms;
  if (!history) {
    next.heading = course;
    for (int i = 0; i < 6; ++i) {
      next.north[i] = (int16_t)roundf(air_north);
      next.east[i] = (int16_t)roundf(air_east);
    }
    *out = next;
    return true;
  }
  float heading = atan2f(air_east, air_north) * degrees;
  if (heading < 0) heading += 360.0f;
  next.heading = heading;
  float change = heading - previous_heading;
  if (fabsf(change) > 270) change += heading > 270 ? -360 : 360;
  float rate = change * 1000.0f / interval;
  if (fabsf(rate) > 50 || fabsf(rate) < 2) rate = 0;
  next.turnrate = interval < 1400 && previous_turnrate != 0 ?
                  0.5f * (rate + previous_turnrate) : rate;
  next.projection_ms = sample_ms - interval / 2;
  if (rate == 0) {
    for (int i = 0; i < 6; ++i) {
      next.north[i] = (int16_t)air_north;
      next.east[i] = (int16_t)air_east;
    }
  } else {
    heading -= 0.5f * change;
    heading += 1.5f * rate;
    float step = 3.0f * rate;
    int endturn = 6;
    if (fabsf(step) > 15) {
      endturn = (90 * 256) / (int)(256.0f * fabsf(step));
      if (!endturn) endturn = 1;
    }
    int16_t north = 0, east = 0;
    for (int i = 0; i < 6; ++i) {
      if (i < endturn) {
        north = (int16_t)roundf(airspeed * cosf(radians * heading));
        east = (int16_t)roundf(airspeed * sinf(radians * heading));
        heading += step;
      }
      next.north[i] = north;
      next.east[i] = east;
    }
  }
  *out = next;
  return true;
}

// Air-reference ownship projection adapted from SoftRF-MB project_this().
static inline bool WindMotion_project_ownship(
    WindOwnshipProjection *state, uint32_t sample_ms, float speed_mps,
    float course, float wind_north, float wind_east, int8_t circling,
    float average_turnrate, float average_airspeed)
{
  if (!state || !isfinite(speed_mps) || speed_mps < 0 ||
      !isfinite(course) || course < 0 || course > 360 ||
      !isfinite(wind_north) || !isfinite(wind_east) ||
      circling < -1 || circling > 1 ||
      !isfinite(average_turnrate) || average_turnrate < 0 ||
      !isfinite(average_airspeed) || average_airspeed < 0)
    return false;
  const uint32_t interval = sample_ms - state->timestamp;
  if (state->sampled && (int32_t)interval < 600) return false;

  const float radians = 0.01745329251994329577f;
  const float degrees = 57.29577951308232f;
  const float air_north = speed_mps * cosf(radians * course) - wind_north;
  const float air_east = speed_mps * sinf(radians * course) - wind_east;
  float airspeed = hypotf(air_north, air_east);
  float heading = atan2f(air_east, air_north) * degrees;
  if (heading < 0) heading += 360.0f;
  if (!isfinite(airspeed) || airspeed > INT16_MAX / 4.0f) return false;

  WindOwnshipProjection next = *state;
  bool history = state->sampled && interval <= 5500;
  float air_turnrate = 0;
  next.projection_ms = sample_ms;
  next.ground_turnrate = 0;
  if (history) {
    float course_change = course - state->course;
    if (course_change > 180) course_change -= 360;
    else if (course_change < -180) course_change += 360;
    float ground_turnrate = course_change * 1000.0f / interval;
    if (fabsf(ground_turnrate) < 2 || fabsf(ground_turnrate) > 50)
      ground_turnrate = 0;
    next.ground_turnrate = interval < 1400 && state->ground_turnrate != 0 ?
                           0.5f * (ground_turnrate + state->ground_turnrate) :
                           ground_turnrate;
    next.projection_ms = sample_ms - interval / 2;
    float heading_change = heading - state->heading;
    if (heading_change > 180) heading_change -= 360;
    else if (heading_change < -180) heading_change += 360;
    air_turnrate = heading_change * 1000.0f / interval;
    if (fabsf(air_turnrate) < 2 || fabsf(air_turnrate) > 50) air_turnrate = 0;
  }
  if (circling && average_turnrate > 0 && average_airspeed > 0 &&
      ((circling < 0 && next.ground_turnrate < -2) ||
       (circling > 0 && next.ground_turnrate > 2))) {
    if (average_turnrate > 50 || average_airspeed > INT16_MAX / 4.0f) return false;
    air_turnrate = circling * average_turnrate;
    airspeed = average_airspeed;
    next.projection_ms = sample_ms;
  }
  if (fabsf(air_turnrate) < 2) {
    air_turnrate = 0;
    airspeed = hypotf(air_north, air_east);
  }

  float projected_heading = heading;
  if (air_turnrate != 0) {
    projected_heading -= air_turnrate * (sample_ms - next.projection_ms) * 0.001f;
    if (fabsf(air_turnrate) > 9)
      airspeed *= 1.0f - radians * radians * 0.375f * air_turnrate * air_turnrate;
    projected_heading += 1.5f * air_turnrate;
  }
  float change = 3.0f * air_turnrate;
  int endturn = 6;
  if (!circling && fabsf(change) > 15) {
    endturn = (90 * 256) / (int)(256.0f * fabsf(change));
    if (!endturn) endturn = 1;
  }
  int16_t north = 0, east = 0;
  for (int i = 0; i < 6; ++i) {
    if (i < endturn) {
      north = (int16_t)roundf(4.0f * airspeed * cosf(radians * projected_heading));
      east = (int16_t)roundf(4.0f * airspeed * sinf(radians * projected_heading));
      projected_heading += change;
    }
    next.north[i] = north;
    next.east[i] = east;
  }
  next.sampled = true;
  next.timestamp = sample_ms;
  next.course = course;
  next.heading = heading;
  next.circling = circling;
  *state = next;
  return true;
}

// V7 traffic projection adapted from Moshe Braner's SoftRF-MB project_that().
// Wind components are towards north/east in m/s; output is in quarter-m/s.
static inline bool WindMotion_project_v7(float speed_mps, float course,
                                        float turnrate, int8_t circling,
                                        float wind_north, float wind_east,
                                        int16_t north[6], int16_t east[6])
{
  if (!north || !east || !isfinite(speed_mps) || speed_mps < 0 ||
      !isfinite(course) || course < 0 || course > 360 ||
      !isfinite(turnrate) || !isfinite(wind_north) || !isfinite(wind_east) ||
      circling < -1 || circling > 1)
    return false;

  const float radians = 0.01745329251994329577f;
  const float c = cosf(radians * course), s = sinf(radians * course);
  const float air_north = 4.0f * (speed_mps * c - wind_north);
  const float air_east = 4.0f * (speed_mps * s - wind_east);
  float airspeed = hypotf(air_north, air_east);
  float change = 3.0f * turnrate;
  if (hypotf(wind_north, wind_east) > 1.0f && airspeed > 4.0f)
    change *= 1.0f + 4.0f * (c * wind_north + s * wind_east) / airspeed;
  if (!isfinite(airspeed) || !isfinite(change)) return false;
  if (fabsf(change) > 27.0f)
    airspeed *= 1.0f - (radians * radians * 0.04167f) * change * change;
  if (!isfinite(airspeed) || airspeed < 0 || airspeed > INT16_MAX ||
      fabsf(change) > (float)INT_MAX / 256.0f)
    return false;

  float heading = atan2f(air_east, air_north) + radians * change * 0.5f;
  int endturn = 6;
  if (!circling && fabsf(change) > 15.0f) {
    endturn = (90 * 256) / (int)(256.0f * fabsf(change));
    if (!endturn) endturn = 1;
  }
  int16_t projected_north[6], projected_east[6], ns = 0, ew = 0;
  for (int i = 0; i < 6; ++i) {
    if (i < endturn) {
      ns = (int16_t)roundf(airspeed * cosf(heading));
      ew = (int16_t)roundf(airspeed * sinf(heading));
      heading += radians * change;
    }
    projected_north[i] = ns;
    projected_east[i] = ew;
  }
  for (int i = 0; i < 6; ++i) {
    north[i] = projected_north[i];
    east[i] = projected_east[i];
  }
  return true;
}

#endif
