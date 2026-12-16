/*
 * Wind display for the ThinkNode M1.
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../system/SoC.h"

#if defined(USE_EPAPER)

#include <math.h>

#include "../driver/EPD.h"
#include "../driver/GNSS.h"
#include "../driver/Settings.h"
#include "../TrafficHelper.h"
#include "../Wind.h"

#include <Fonts/FreeMonoBold9pt7b.h>

void EPD_wind_loop()
{
  if (!isTimeToEPD())
    return;

#if defined(USE_EPD_TASK)
  if (EPD_update_in_progress != EPD_UPDATE_NONE)
    return;
#endif

  const int cx = display->width() / 2;
  const int cy = 60;
  const int radius = 35;
  const bool has_fix = isValidGNSSFix();
  const bool has_speed = has_fix && gnss.speed.isValid() &&
                         gnss.speed.age() < NMEA_EXP_TIME;
  const bool has_track = has_speed && gnss.course.isValid() &&
                         gnss.course.age() < NMEA_EXP_TIME && ThisAircraft.speed >= 2.0f;
  const bool has_separation = gnss.separation.isValid() &&
                              gnss.separation.age() < NMEA_EXP_TIME;
  const bool has_altitude = has_fix && gnss.altitude.isValid() &&
                            gnss.altitude.age() < NMEA_EXP_TIME &&
                            has_separation;
  const bool has_wind_direction = wind_estimate_valid && wind_speed >= 0.25f;
  const bool metric_speed = ui->units != UNITS_IMPERIAL;
  const bool metric_altitude = ui->units == UNITS_METRIC;
  const char *speed_units = metric_speed ? "KMH" : "KT";
  char text[24];

  display->fillScreen(GxEPD_WHITE);
  display->setFont(&FreeMonoBold9pt7b);
  if (has_track)
    snprintf(text, sizeof(text), "TRK %03d", ((int)(ThisAircraft.course + 0.5f)) % 360);
  else
    snprintf(text, sizeof(text), "TRK ---");
  display->setCursor(cx - 38, 14);
  display->print(text);
  display->drawCircle(cx, cy, radius, GxEPD_BLACK);

  if (has_track) {
    display->fillTriangle(cx, cy - 11, cx - 6, cy + 8, cx + 6, cy + 8, GxEPD_BLACK);
    if (has_wind_direction) {
      float angle = (wind_direction - ThisAircraft.course) * D2R;
      int x = cx + (int)(27 * sin(angle));
      int y = cy - (int)(27 * cos(angle));
      display->drawCircle(x, y, 5, GxEPD_BLACK);
    }
  }
  display->setCursor(5, 50);
  display->print("O=");
  display->setCursor(5, 68);
  display->print("FROM");
  if (wind_estimate_valid) {
    unsigned long minutes = (millis() - wind_estimate_time) / 60000UL;
    display->setCursor(150, 50);
    display->print("AGE");
    snprintf(text, sizeof(text), "%luM", minutes > 999 ? 999UL : minutes);
    display->setCursor(150, 68);
    display->print(text);
  }

  if (has_speed) {
    float speed = ThisAircraft.speed * (metric_speed ? _GPS_KMPH_PER_KNOT : 1.0f);
    snprintf(text, sizeof(text), "GS   %d %s", (int)(speed + 0.5f), speed_units);
  } else {
    snprintf(text, sizeof(text), "GS   ---");
  }
  display->setCursor(8, 115);
  display->print(text);

  if (has_track && wind_estimate_valid) {
    float ground_speed = ThisAircraft.speed * _GPS_MPS_PER_KNOT;
    float course = ThisAircraft.course * D2R;
    float air_ns = ground_speed * cos(course) - wind_best_ns;
    float air_ew = ground_speed * sin(course) - wind_best_ew;
    float airspeed = hypot(air_ns, air_ew) / _GPS_MPS_PER_KNOT;
    airspeed *= metric_speed ? _GPS_KMPH_PER_KNOT : 1.0f;
    snprintf(text, sizeof(text), "AS~  %d %s", (int)(airspeed + 0.5f), speed_units);
  } else {
    snprintf(text, sizeof(text), "AS~  ---");
  }
  display->setCursor(8, 135);
  display->print(text);

  if (has_altitude) {
    float altitude = ThisAircraft.altitude - gnss.separation.meters();
    altitude *= metric_altitude ? 1.0f : _GPS_FEET_PER_METER;
    snprintf(text, sizeof(text), "MSL  %ld %s", lroundf(altitude), metric_altitude ? "M" : "FT");
  } else {
    snprintf(text, sizeof(text), "MSL  ---");
  }
  display->setCursor(8, 155);
  display->print(text);

  if (has_wind_direction)
    snprintf(text, sizeof(text), "FROM %03d", ((int)(wind_direction + 0.5f)) % 360);
  else
    snprintf(text, sizeof(text), wind_estimate_valid ? "FROM CALM" : "FROM ---");
  display->setCursor(8, 175);
  display->print(text);

  if (wind_estimate_valid) {
    float speed = wind_speed / _GPS_MPS_PER_KNOT;
    speed *= metric_speed ? _GPS_KMPH_PER_KNOT : 1.0f;
    snprintf(text, sizeof(text), "WIND %d %s", (int)(speed + 0.5f), speed_units);
  } else {
    snprintf(text, sizeof(text), "WIND ---");
  }
  display->setCursor(8, 196);
  display->print(text);

#if defined(USE_EPD_TASK)
  EPD_update_in_progress = EPD_UPDATE_FAST;
#else
  display->display(true);
#endif
  EPDTimeMarker = millis();
}

#endif /* USE_EPAPER */
