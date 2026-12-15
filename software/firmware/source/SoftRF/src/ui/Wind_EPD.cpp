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

void EPD_wind_setup()
{
  if (hw_info.display == DISPLAY_EPD_1_54 ||
      hw_info.display == DISPLAY_EPD_2_13) {
    EPD_pages_mask |= (1 << VIEW_MODE_WIND);
  }
}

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
