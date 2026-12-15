/*
 * Wind estimation and paragliding alert state.
 * Copyright (C) 2026
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <math.h>

#include "system/SoC.h"
#include "driver/EEPROM.h"
#include "driver/GNSS.h"
#include "driver/RF.h"
#include "TrafficHelper.h"
#include "Wind.h"
#include "WindMotion.h"
#if defined(ARDUINO_ARCH_NRF52)
#include "platform/M1Airborne.h"
#endif

static const float KNOTS_TO_MPS = 0.514444f;
static const float DEGREES_TO_RADIANS = 0.0174532925f;
static const float RADIANS_TO_DEGREES = 57.2957795f;
static const float METERS_PER_DEGREE = 111319.5f;
static const unsigned long WIND_ESTIMATE_TIMEOUT_MS = 1200000UL;

float wind_speed = 0.0f;
float wind_direction = 0.0f;
bool wind_estimate_valid = false;
uint32_t wind_estimate_time = 0;
static unsigned long wind_estimate_marker;
static WindMotion wind_motion;
#if defined(ARDUINO_ARCH_NRF52)
static WindOwnshipProjection wind_ownship_projection;
static WindCircleAverage wind_circle_average;
static M1AirborneState wind_m1_airborne;
#endif

static bool has_previous_sample;
static uint32_t previous_sample_time;
static uint32_t flight_state_timestamp;
static float previous_course;
static int8_t turn_direction;
static float accumulated_turn;
static float accumulated_north_speed;
static float accumulated_east_speed;
static uint16_t accumulated_samples;
static float filtered_north_wind;
static float filtered_east_wind;

static bool launch_reference_valid;
static float launch_latitude;
static float launch_longitude;
static float launch_altitude;
static bool flight_active;
static uint8_t flight_mode_override;
static uint8_t takeoff_samples;
static uint32_t slow_since;

static float course_delta(float current, float previous)
{
  float delta = current - previous;
  if (delta > 180.0f) {
    delta -= 360.0f;
  } else if (delta < -180.0f) {
    delta += 360.0f;
  }
  return delta;
}

static float distance_from_launch()
{
  const float north = (ThisAircraft.latitude - launch_latitude) *
                      METERS_PER_DEGREE;
  const float east = (ThisAircraft.longitude - launch_longitude) *
                     METERS_PER_DEGREE *
                     cosf(ThisAircraft.latitude * DEGREES_TO_RADIANS);
  return hypotf(north, east);
}

static void reset_circle()
{
  turn_direction = 0;
  accumulated_turn = 0.0f;
  accumulated_north_speed = 0.0f;
  accumulated_east_speed = 0.0f;
  accumulated_samples = 0;
}

static void update_wind_estimate()
{
  const float north_wind = accumulated_north_speed / accumulated_samples;
  const float east_wind = accumulated_east_speed / accumulated_samples;
  const float speed = hypotf(north_wind, east_wind);

  if (speed > 30.0f) {
    reset_circle();
    return;
  }

  if (!wind_estimate_valid) {
    filtered_north_wind = north_wind;
    filtered_east_wind = east_wind;
  } else {
    filtered_north_wind = 0.7f * filtered_north_wind + 0.3f * north_wind;
    filtered_east_wind = 0.7f * filtered_east_wind + 0.3f * east_wind;
  }

  wind_speed = hypotf(filtered_north_wind, filtered_east_wind);
  wind_direction = atan2f(-filtered_east_wind, -filtered_north_wind) *
                   RADIANS_TO_DEGREES;
  if (wind_direction < 0.0f) {
    wind_direction += 360.0f;
  }

  wind_estimate_valid = true;
  wind_estimate_time = ThisAircraft.timestamp;
  wind_estimate_marker = millis();
#if defined(ARDUINO_ARCH_NRF52)
  if (nRF52_is_m1() && m1_identity.method == 0) {
    ThisAircraft.addr = M1Identity_random(m1_identity.method, millis());
  }
#endif
  reset_circle();
}

static void update_flight_state()
{
  if (flight_mode_override != 0) {
    flight_active = flight_mode_override == 1;
    return;
  }

  if (ThisAircraft.timestamp == flight_state_timestamp) {
    return;
  }
  flight_state_timestamp = ThisAircraft.timestamp;

  if (!launch_reference_valid) {
    launch_latitude = ThisAircraft.latitude;
    launch_longitude = ThisAircraft.longitude;
    launch_altitude = ThisAircraft.altitude;
    launch_reference_valid = true;
  }

  if (!flight_active) {
    if (ThisAircraft.speed >= 5.0f) {
      if (takeoff_samples < 5) {
        ++takeoff_samples;
      }
    } else {
      takeoff_samples = 0;
    }

    if (takeoff_samples >= 5 &&
        (distance_from_launch() >= 200.0f ||
         fabsf(ThisAircraft.altitude - launch_altitude) >= 120.0f)) {
      flight_active = true;
      slow_since = 0;
    }
    return;
  }

  if (ThisAircraft.speed < 1.0f) {
    if (slow_since == 0) {
      slow_since = millis();
    } else if (millis() - slow_since >= 180000UL) {
      flight_active = false;
      takeoff_samples = 0;
      launch_latitude = ThisAircraft.latitude;
      launch_longitude = ThisAircraft.longitude;
      launch_altitude = ThisAircraft.altitude;
      slow_since = 0;
    }
  } else {
    slow_since = 0;
  }
}

void Wind_update(bool valid_fix)
{
  if (wind_estimate_valid &&
      millis() - wind_estimate_marker >= WIND_ESTIMATE_TIMEOUT_MS) {
    wind_estimate_valid = false;
  }

  if (!valid_fix) {
    WindMotion_update(&wind_motion, false, 0, millis(), 0, 0);
#if defined(ARDUINO_ARCH_NRF52)
    wind_ownship_projection = {};
    WindMotion_circle_reset(&wind_circle_average);
    if (settings->alarm == TRAFFIC_ALARM_LEGACY)
      wind_m1_airborne.previous_valid = false;
    else
      wind_m1_airborne = {};
#endif
    has_previous_sample = false;
    reset_circle();
    return;
  }

  update_flight_state();

  const uint32_t now_ms = millis();
  const uint32_t course_age = gnss.course.age();
  if (!gnss.course.isValid() || !gnss.speed.isValid() ||
      course_age >= NMEA_EXP_TIME ||
      gnss.speed.age() >= NMEA_EXP_TIME) {
    WindMotion_update(&wind_motion, false, 0, millis(), 0, 0);
#if defined(ARDUINO_ARCH_NRF52)
    wind_ownship_projection = {};
    WindMotion_circle_reset(&wind_circle_average);
    if (settings->alarm == TRAFFIC_ALARM_LEGACY)
      wind_m1_airborne.previous_valid = false;
    else
      wind_m1_airborne = {};
#endif
    has_previous_sample = false;
    reset_circle();
    return;
  }

  const float course = ThisAircraft.course;
  const float speed_mps = ThisAircraft.speed * KNOTS_TO_MPS;
  const uint32_t sample_time = ThisAircraft.timestamp;
  WindMotion_update(&wind_motion, true, now_ms - course_age, now_ms, course, speed_mps);
#if defined(ARDUINO_ARCH_NRF52)
  if (nRF52_is_m1()) {
    uint32_t sample_ms = now_ms - course_age;
    if (settings->alarm == TRAFFIC_ALARM_LEGACY) {
      bool slow = ThisAircraft.aircraft_type == AIRCRAFT_TYPE_PARAGLIDER ||
                  ThisAircraft.aircraft_type == AIRCRAFT_TYPE_HANGGLIDER ||
                  ThisAircraft.aircraft_type == AIRCRAFT_TYPE_BALLOON;
      if (!M1Airborne_update(&wind_m1_airborne, sample_ms, ThisAircraft.latitude,
                             ThisAircraft.longitude, ThisAircraft.altitude,
                             ThisAircraft.speed, course, slow)) {
        wind_m1_airborne.previous_valid = false;
        Serial.println(F("M1: invalid airborne sample"));
      }
    } else {
      wind_m1_airborne = {};
    }
    if (!wind_ownship_projection.sampled ||
        (int32_t)(sample_ms - wind_ownship_projection.timestamp) >= 600) {
      if (!WindMotion_project_ownship(
              &wind_ownship_projection, sample_ms, speed_mps, course,
              wind_estimate_valid ? filtered_north_wind : 0,
              wind_estimate_valid ? filtered_east_wind : 0,
              wind_motion.circling,
              wind_circle_average.average_valid ?
                  wind_circle_average.average_turnrate : 0,
              wind_circle_average.average_valid ?
                  wind_circle_average.average_airspeed : 0))
        wind_ownship_projection = {};
    }
  }
#endif

  if (sample_time == previous_sample_time) {
    return;
  }

  if (!isfinite(course) || !isfinite(speed_mps)) {
    has_previous_sample = false;
    reset_circle();
    return;
  }

  if (!has_previous_sample) {
    has_previous_sample = true;
    previous_sample_time = sample_time;
    previous_course = course;
    return;
  }

  const uint32_t interval = sample_time - previous_sample_time;
  const float delta = course_delta(course, previous_course);
  previous_sample_time = sample_time;
  previous_course = course;

  if (interval == 0 || interval > 4 || speed_mps < 1.0f ||
      fabsf(delta) < 1.0f || fabsf(delta) > 45.0f) {
#if defined(ARDUINO_ARCH_NRF52)
    WindMotion_circle_reset(&wind_circle_average);
#endif
    reset_circle();
    return;
  }

#if defined(ARDUINO_ARCH_NRF52)
  WindMotion_circle_sample(&wind_circle_average, sample_time * 1000UL,
                           course, speed_mps);
#endif

  const int8_t direction = delta > 0.0f ? 1 : -1;
  if (turn_direction != 0 && direction != turn_direction) {
    reset_circle();
  }
  turn_direction = direction;
  accumulated_turn += fabsf(delta);
  accumulated_north_speed += speed_mps * cosf(course * DEGREES_TO_RADIANS);
  accumulated_east_speed += speed_mps * sinf(course * DEGREES_TO_RADIANS);
  ++accumulated_samples;

  if (accumulated_turn >= 360.0f && accumulated_samples >= 12) {
    update_wind_estimate();
  }
}

bool Wind_motion(float *rate, int8_t *circling)
{
  return WindMotion_read(wind_motion, millis(), rate, circling);
}

#if defined(ARDUINO_ARCH_NRF52)
bool Wind_m1_airborne()
{
  return flight_mode_override ? flight_mode_override == 1 :
                                wind_m1_airborne.confidence > 0;
}

void Wind_components(float *north, float *east)
{
  const bool valid = wind_estimate_valid &&
      (uint32_t)(millis() - wind_estimate_marker) < WIND_ESTIMATE_TIMEOUT_MS;
  *north = valid ? filtered_north_wind : 0;
  *east = valid ? filtered_east_wind : 0;
}

bool Wind_ownship_projection(WindOwnshipProjection *projection)
{
  if (!projection || !nRF52_is_m1() || !wind_ownship_projection.sampled ||
      (uint32_t)(millis() - wind_ownship_projection.timestamp) > 5500)
    return false;
  *projection = wind_ownship_projection;
  return true;
}
#endif

bool Wind_should_suppress_paraglider_alarm()
{
  if (ThisAircraft.aircraft_type != AIRCRAFT_TYPE_PARAGLIDER &&
      ThisAircraft.aircraft_type != AIRCRAFT_TYPE_HANGGLIDER) {
    return false;
  }

  if (!flight_active) {
    return false;
  }

  if (settings->alarm == TRAFFIC_ALARM_PG_NONE) {
    return true;
  }

  if (settings->alarm == TRAFFIC_ALARM_PG_HILL &&
      launch_reference_valid) {
    return distance_from_launch() < 2000.0f &&
           fabsf(ThisAircraft.altitude - launch_altitude) < 1000.0f;
  }

  return false;
}

void Wind_set_airmode(uint8_t mode)
{
  flight_mode_override = mode <= 2 ? mode : 0;
  if (flight_mode_override != 0) {
    flight_active = flight_mode_override == 1;
  }
}
