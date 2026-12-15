/*
 * Wind view for e-paper displays.
 * Copyright (C) 2026
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../system/SoC.h"

#if defined(USE_EPAPER)

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "../driver/EPD.h"
#include "../driver/GNSS.h"
#include "../driver/LED.h"
#include "../Wind.h"

void EPD_wind_setup(byte display_type)
{
  if (display_type == DISPLAY_EPD_1_54 ||
      display_type == DISPLAY_EPD_2_13) {
    EPD_pages_mask |= (1 << VIEW_MODE_WIND);
  }
}

#if defined(ARDUINO_ARCH_NRF52)
static void EPD_m1_wind()
{
  const int cx = display->width() / 2;
  const int cy = 60;
  const bool fix = isValidFix();
  const bool speed_valid = fix && gnss.speed.isValid() &&
                           gnss.speed.age() < NMEA_EXP_TIME;
  const bool track_valid = speed_valid && gnss.course.isValid() &&
                           gnss.course.age() < NMEA_EXP_TIME &&
                           ThisAircraft.speed >= 2.0f;
  const bool altitude_valid = fix && gnss.altitude.isValid() &&
                              gnss.altitude.age() < NMEA_EXP_TIME;
  const bool wind_direction_valid = wind_estimate_valid && wind_speed >= 0.25f;
  const bool metric_speed = ui->units != UNITS_IMPERIAL;
  const bool metric_altitude = ui->units == UNITS_METRIC;
  const char *speed_units = metric_speed ? "KMH" : "KT";
  char text[24];

  display->fillScreen(GxEPD_WHITE);
  display->setFont(&FreeMonoBold9pt7b);
  if (track_valid) {
    snprintf(text, sizeof(text), "TRK %03d", ((int)(ThisAircraft.course + 0.5f)) % 360);
  } else {
    snprintf(text, sizeof(text), "TRK ---");
  }
  display->setCursor(cx - 38, 14);
  display->print(text);
  display->drawCircle(cx, cy, 35, GxEPD_BLACK);
  if (track_valid) {
    display->fillTriangle(cx, cy - 11, cx - 6, cy + 8, cx + 6, cy + 8, GxEPD_BLACK);
    if (wind_direction_valid) {
      float angle = (wind_direction - ThisAircraft.course) * 0.0174532925f;
      display->drawCircle(cx + (int)(27 * sinf(angle)),
                          cy - (int)(27 * cosf(angle)), 5, GxEPD_BLACK);
    }
  }
  display->setCursor(5, 50); display->print("O=");
  display->setCursor(5, 68); display->print("FROM");
  if (wind_estimate_valid) {
    unsigned long minutes = (millis() - wind_estimate_time) / 60000UL;
    display->setCursor(150, 50); display->print("AGE");
    snprintf(text, sizeof(text), "%luM", minutes > 999 ? 999UL : minutes);
    display->setCursor(150, 68); display->print(text);
  }
  if (speed_valid) {
    float speed = ThisAircraft.speed * (metric_speed ? _GPS_KMPH_PER_KNOT : 1.0f);
    snprintf(text, sizeof(text), "GS   %d %s", (int)(speed + 0.5f), speed_units);
  } else {
    snprintf(text, sizeof(text), "GS   ---");
  }
  display->setCursor(8, 115); display->print(text);
  if (track_valid && wind_estimate_valid) {
    float course = ThisAircraft.course * 0.0174532925f;
    float from = wind_direction * 0.0174532925f;
    float ground = ThisAircraft.speed * _GPS_MPS_PER_KNOT;
    float north = ground * cosf(course) + wind_speed * cosf(from);
    float east = ground * sinf(course) + wind_speed * sinf(from);
    float speed = hypotf(north, east) * (metric_speed ? 3.6f : 1.94384f);
    snprintf(text, sizeof(text), "AS~  %d %s", (int)(speed + 0.5f), speed_units);
  } else {
    snprintf(text, sizeof(text), "AS~  ---");
  }
  display->setCursor(8, 135); display->print(text);
  if (altitude_valid) {
    float altitude = ThisAircraft.altitude * (metric_altitude ? 1.0f : _GPS_FEET_PER_METER);
    snprintf(text, sizeof(text), "MSL  %ld %s", lroundf(altitude),
             metric_altitude ? "M" : "FT");
  } else {
    snprintf(text, sizeof(text), "MSL  ---");
  }
  display->setCursor(8, 155); display->print(text);
  if (wind_direction_valid) {
    snprintf(text, sizeof(text), "FROM %03d", ((int)(wind_direction + 0.5f)) % 360);
  } else {
    snprintf(text, sizeof(text), wind_estimate_valid ? "FROM CALM" : "FROM ---");
  }
  display->setCursor(8, 175); display->print(text);
  if (wind_estimate_valid) {
    float speed = wind_speed * (metric_speed ? 3.6f : 1.94384f);
    snprintf(text, sizeof(text), "WIND %d %s", (int)(speed + 0.5f), speed_units);
  } else {
    snprintf(text, sizeof(text), "WIND ---");
  }
  display->setCursor(8, 196); display->print(text);
}
#endif

void EPD_wind_loop()
{
  if (!isTimeToEPD()) {
    return;
  }

#if defined(USE_EPD_TASK)
  if (EPD_update_in_progress != EPD_UPDATE_NONE) {
    return;
  }
#endif

#if defined(ARDUINO_ARCH_NRF52)
  if (hw_info.model == SOFTRF_MODEL_HANDHELD &&
      hw_info.display == DISPLAY_EPD_1_54) {
    EPD_m1_wind();
#if defined(USE_EPD_TASK)
    EPD_update_in_progress = EPD_UPDATE_FAST;
#else
    display->display(true);
#endif
    EPDTimeMarker = millis();
    return;
  }
#endif

  const int16_t center_x = display->width() / 2;
  const int16_t center_y = display->height() / 2 + 8;
  const int16_t radius = min(display->width(), display->height()) / 3;
  const bool has_track = isValidFix() && gnss.course.isValid() &&
                         gnss.course.age() < NMEA_EXP_TIME;
  const bool metric_speed = ui->units != UNITS_IMPERIAL;
  char text[24];

  display->fillScreen(GxEPD_WHITE);
  display->setFont(&FreeMonoBold9pt7b);
  display->setCursor(4, 16);
  display->print(has_track ? "WIND / TRACK" : "WIND");
  display->drawCircle(center_x, center_y, radius, GxEPD_BLACK);

  if (wind_estimate_valid) {
    const float radians = wind_direction * 0.0174532925f;
    const int16_t marker_x = center_x +
        (int16_t) roundf((radius - 6) * sinf(radians));
    const int16_t marker_y = center_y -
        (int16_t) roundf((radius - 6) * cosf(radians));
    display->drawLine(center_x, center_y, marker_x, marker_y, GxEPD_BLACK);
    display->fillCircle(marker_x, marker_y, 3, GxEPD_BLACK);
    snprintf(text, sizeof(text), "%0.1f %s",
             wind_speed * (metric_speed ? 3.6f : 1.94384f),
             metric_speed ? "km/h" : "kt");
  } else {
    strcpy(text, "--.-");
  }

  int16_t bounds_x, bounds_y;
  uint16_t bounds_w, bounds_h;
  display->getTextBounds(text, 0, 0, &bounds_x, &bounds_y,
                         &bounds_w, &bounds_h);
  display->setCursor(center_x - bounds_w / 2, center_y + bounds_h / 2);
  display->print(text);

  if (wind_estimate_valid) {
    snprintf(text, sizeof(text), "FROM %03d", (int) wind_direction);
  } else {
    strcpy(text, "NO ESTIMATE");
  }
  display->getTextBounds(text, 0, 0, &bounds_x, &bounds_y,
                         &bounds_w, &bounds_h);
  display->setCursor(center_x - bounds_w / 2, display->height() - 5);
  display->print(text);

#if defined(USE_EPD_TASK)
  EPD_update_in_progress = EPD_UPDATE_FAST;
#else
  display->display(true);
#endif

  EPDTimeMarker = millis();
}

#endif /* USE_EPAPER */
