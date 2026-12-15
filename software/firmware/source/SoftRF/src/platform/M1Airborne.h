/*
 * Airborne detection adapted from SoftRF-MB's this_airborne().
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_AIRBORNE_H
#define SOFTRF_M1_AIRBORNE_H

#include <math.h>
#include <stdint.h>

struct M1AirborneState {
  bool initialized, previous_valid, anchor_valid;
  int8_t confidence;
  uint32_t previous_ms;
  float anchor_latitude, anchor_longitude, anchor_altitude;
  float previous_altitude, previous_course, candidate_speed;
};

static inline bool M1Airborne_update(
    M1AirborneState *state, uint32_t sample_ms, float latitude, float longitude,
    float altitude, float speed_knots, float course, bool slow_aircraft)
{
  if (!state || !isfinite(latitude) || latitude < -90 || latitude > 90 ||
      !isfinite(longitude) || longitude < -180 || longitude > 180 ||
      !isfinite(altitude) || !isfinite(speed_knots) || speed_knots < 0 ||
      !isfinite(course) || course < 0 || course > 360) return false;
  M1AirborneState next = *state;
  if (!next.initialized) {
    next.initialized = true;
    next.confidence = -4;
  }
  if (!next.anchor_valid) {
    next.anchor_latitude = latitude;
    next.anchor_longitude = longitude;
    next.anchor_altitude = altitude;
    next.anchor_valid = true;
  }
  uint32_t interval = sample_ms - next.previous_ms;
  if (next.previous_valid && (int32_t)interval < 600) return true;
  bool stable = next.previous_valid && interval <= 5500;
  if (stable) {
    if (speed_knots < 1) {
      if (next.confidence > 0) next.confidence -= 2;
      else {
        next.confidence = -4;
        next.anchor_valid = false;
      }
    } else if (next.confidence <= 0) {
      float threshold = slow_aircraft ? 5.0f : 20.0f;
      if (speed_knots > threshold ||
          fabsf(latitude - next.anchor_latitude) > 0.0018f ||
          fabsf(longitude - next.anchor_longitude) > 0.0027f ||
          fabsf(altitude - next.anchor_altitude) > 120.0f) {
        float turn = fabsf(course - next.previous_course);
        if (turn > 180) turn = 360 - turn;
        if (fabsf(altitude - next.previous_altitude) <= 0.020f * interval &&
            turn <= 0.050f * interval &&
            speed_knots <= 4.0f * next.candidate_speed &&
            next.candidate_speed <= 4.0f * speed_knots) {
          ++next.confidence;
          next.anchor_latitude = latitude;
          next.anchor_longitude = longitude;
          next.anchor_altitude = altitude;
        }
        next.candidate_speed = speed_knots;
        if (next.confidence > 0) next.confidence = 60;
      }
    } else if (next.confidence < 60) {
      ++next.confidence;
    }
  }
  next.previous_valid = true;
  next.previous_ms = sample_ms;
  next.previous_altitude = altitude;
  next.previous_course = course;
  *state = next;
  return true;
}

#endif
