/*
 * EPDHelper.cpp
 * Copyright (C) 2019-2026 Linar Yusupov
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "../system/SoC.h"

#if defined(USE_EPAPER)

#include "EPD.h"
#include "LED.h"
#include "RF.h"
#include "Baro.h"
#include "../TrafficHelper.h"
#include "../protocol/data/NMEA.h"
#include "../system/Time.h"
#if defined(ARDUINO_ARCH_NRF52)
#include "../platform/M1PageRefresh.h"
#include "../platform/M1SettingsEditor.h"
#endif

#include <Fonts/FreeMonoBold24pt7b.h>
#include <Fonts/FreeMonoBold18pt7b.h>
#include <Fonts/FreeMonoBold12pt7b.h>
#include <Fonts/FreeMono18pt7b.h>

#include <Fonts/Org_01.h>
#include <Fonts/FreeMonoBoldOblique9pt7b.h>
#include <Fonts/FreeSerif9pt7b.h>

const char EPD_SoftRF_text1[] = "SoftRF";
const char EPD_SoftRF_text2[] =  "and"  ;
const char EPD_SoftRF_text3[] = "LilyGO";
const char EPD_SoftRF_text4[] = "Author: ";
const char EPD_SoftRF_text5[] = "Linar Yusupov";
const char EPD_SoftRF_text6[] = "(C) 2016-2026";
const char EPD_SoftRF_text7[] = "Elecrow";

const char EPD_Radio_text[]   = "RADIO   ";
const char EPD_GNSS_text[]    = "GNSS    ";
const char EPD_Display_text[] = "DISPLAY ";
const char EPD_RTC_text[]     = "RTC     ";
const char EPD_Flash_text[]   = "FLASH   ";
const char EPD_Card_text[]    = "CARD    ";
const char EPD_Baro_text[]    = "BARO  ";
const char EPD_IMU_text[]     = "IMU   ";

unsigned long EPDTimeMarker = 0;
static unsigned long EPD_anti_ghosting_timer = 0;
static uint8_t anti_ghosting_minutes = 0;

static int EPD_view_mode = 0;
static bool EPD_m1_blanked = false;
#if defined(ARDUINO_ARCH_NRF52)
static M1PageRefresh EPD_m1_page_refresh;
static M1SettingsEditor EPD_m1_editor;
enum M1EditorMessage {
  M1_EDITOR_MESSAGE_NONE, M1_EDITOR_MESSAGE_UNAVAILABLE,
  M1_EDITOR_MESSAGE_INVALID, M1_EDITOR_MESSAGE_USB,
  M1_EDITOR_MESSAGE_ERROR, M1_EDITOR_MESSAGE_SAVED
};
static M1EditorMessage EPD_m1_editor_message = M1_EDITOR_MESSAGE_NONE;
static bool EPD_m1_editing = false;
static bool EPD_m1_editor_dirty = false;
#endif
bool EPD_vmode_updated = true;
uint16_t EPD_pages_mask = (1 << VIEW_MODE_STATUS) |
                          (1 << VIEW_MODE_RADAR ) |
                          (1 << VIEW_MODE_TEXT  ) |
                          (1 << VIEW_MODE_TIME  );

volatile uint8_t EPD_update_in_progress = EPD_UPDATE_NONE;

bool EPD_setup(bool splash_screen)
{
  bool rval = false;

  int16_t  tbx1, tby1;
  uint16_t tbw1, tbh1;
  int16_t  tbx2, tby2;
  uint16_t tbw2, tbh2;
  int16_t  tbx3, tby3;
  uint16_t tbw3, tbh3;
  int16_t  tbx4, tby4;
  uint16_t tbw4, tbh4;
  uint16_t x, y;

  byte dt = DISPLAY_NONE;

  switch (display->epd2.panel)
  {
#if defined(EPD_ASPECT_RATIO_2C1)
    case GxEPD2::GDEM0213B74:
    case GxEPD2::DEPG0213BN:
      dt = DISPLAY_EPD_2_13;
      break;
#endif /* EPD_ASPECT_RATIO_2C1 */
#if defined(EPD_ASPECT_RATIO_1C1)
    case GxEPD2::GDEP015OC1:
    case GxEPD2::GDEH0154D67:
    case GxEPD2::DEPG0150BN:
#endif /* EPD_ASPECT_RATIO_1C1 */
    default:
      dt = DISPLAY_EPD_1_54;
      break;
  }

  const char *partner_text = EPD_SoftRF_text3;
  uint8_t rotate           = ROTATE_270; /* 270 deg. is default angle */;

  if (hw_info.model == SOFTRF_MODEL_HANDHELD ||
      hw_info.model == SOFTRF_MODEL_AIRVENTURE) {
    partner_text = EPD_SoftRF_text7;
    rotate       = ROTATE_0;
  }

  display->init( /* 38400 */ );

  display->setRotation((rotate + ui->rotate) & 0x3);
  display->mirror(false);

  display->setTextColor(GxEPD_BLACK);
  display->setTextWrap(false);

  display->setFullWindow();

  display->fillScreen(GxEPD_WHITE);

#if defined(EPD_ASPECT_RATIO_1C1) || defined(EPD_ASPECT_RATIO_2C1)
  switch (dt)
  {
#if defined(EPD_ASPECT_RATIO_2C1)
    case DISPLAY_EPD_2_13:
      display->setFont(&FreeMonoBold18pt7b);
      break;
#endif /* EPD_ASPECT_RATIO_2C1 */
#if defined(EPD_ASPECT_RATIO_1C1)
    case DISPLAY_EPD_1_54:
#endif /* EPD_ASPECT_RATIO_1C1 */
    default:
      display->setFont(&FreeMonoBold24pt7b);
      break;
  }

  display->getTextBounds(EPD_SoftRF_text1, 0, 0, &tbx1, &tby1, &tbw1, &tbh1);
  display->getTextBounds(partner_text    , 0, 0, &tbx3, &tby3, &tbw3, &tbh3);

  if (hw_info.model == SOFTRF_MODEL_BADGE    ||
      hw_info.model == SOFTRF_MODEL_INK   /* || */
   /* hw_info.model == SOFTRF_MODEL_HANDHELD || */
   /* hw_info.model == SOFTRF_MODEL_AIRVENTURE  */) {

    x = (display->width()  - tbw1) / 2;
    y = (display->height() + tbh1) / 2 - tbh3;

    if (dt == DISPLAY_EPD_2_13) {
      y -= 10;
    }

    display->setCursor(x, y);
    display->print(EPD_SoftRF_text1);

    display->setFont(&FreeMono18pt7b);
    display->getTextBounds(EPD_SoftRF_text2, 0, 0, &tbx2, &tby2, &tbw2, &tbh2);

    x = (display->width()  - tbw2) / 2;
    y = (display->height() + tbh2) / 2;

    if (dt == DISPLAY_EPD_2_13) {
      y -= 10;
    }

    display->setCursor(x, y);
    display->print(EPD_SoftRF_text2);

    switch (dt)
    {
#if defined(EPD_ASPECT_RATIO_2C1)
      case DISPLAY_EPD_2_13:
        display->setFont(&FreeMonoBold18pt7b);
        break;
#endif /* EPD_ASPECT_RATIO_2C1 */
#if defined(EPD_ASPECT_RATIO_1C1)
      case DISPLAY_EPD_1_54:
#endif /* EPD_ASPECT_RATIO_1C1 */
      default:
        display->setFont(&FreeMonoBold24pt7b);
        break;
    }

    x = (display->width()  - tbw3) / 2;
    y = (display->height() + tbh3) / 2 + tbh3;

    if (dt == DISPLAY_EPD_2_13) {
      y -= 10;
    }

    display->setCursor(x, y);
    display->print(partner_text);
  } else {
    x = (display->width()  - tbw1) / 2;
    y = (display->height() + tbh1) / 2;
    display->setCursor(x, y);
    display->print(EPD_SoftRF_text1);
  }

  char buf[32];
  if (hw_info.model == SOFTRF_MODEL_HANDHELD && dt == DISPLAY_EPD_1_54) {
    display->setFont(&FreeMonoBold9pt7b);
    snprintf(buf, sizeof(buf), "HW: %s", Hardware_Revision);
    display->getTextBounds(buf, 0, 0, &tbx4, &tby4, &tbw4, &tbh4);
    display->setCursor(tbw4 < display->width() ? (display->width() - tbw4) / 2 : 0,
                       display->height() - 30);
    display->print(buf);
    snprintf(buf, sizeof(buf), "SW: %s", SOFTRF_FIRMWARE_VERSION);
    display->getTextBounds(buf, 0, 0, &tbx4, &tby4, &tbw4, &tbh4);
    if (tbw4 > display->width()) {
      display->setFont(&Org_01);
      display->getTextBounds(buf, 0, 0, &tbx4, &tby4, &tbw4, &tbh4);
    }
    display->setCursor(tbw4 < display->width() ? (display->width() - tbw4) / 2 : 0,
                       display->height() - 8);
    display->print(buf);
  } else {
    snprintf(buf, sizeof(buf), "HW: %s SW: %s",
                  Hardware_Revision, SOFTRF_FIRMWARE_VERSION);
    display->setFont(&Org_01);
    display->getTextBounds(buf, 0, 0, &tbx4, &tby4, &tbw4, &tbh4);
    x = (display->width() - tbw4) / 2;
    y = display->height() - tbh4;
#if defined(EPD_ASPECT_RATIO_2C1)
    if ((display->epd2.panel    == GxEPD2::DEPG0213BN   ||
         display->epd2.panel    == GxEPD2::GDEM0213B74) &&
         display->height()      == 128                  &&
         display->getRotation() == ROTATE_270) {
      y -= 6;
    }
#endif /* EPD_ASPECT_RATIO_2C1 */
    display->setCursor(x, y);
    display->print(buf);
  }

#endif /* EPD_ASPECT_RATIO_1C1 || EPD_ASPECT_RATIO_2C1 */

  // first update should be full refresh
  display->display(false);

  EPD_POWEROFF;

  rval = display->probe();

  EPD_status_setup();
  EPD_radar_setup();
  EPD_text_setup();
  EPD_baro_setup();
  EPD_time_setup();
  EPD_imu_setup();
  EPD_wind_setup(dt);
#if defined(ARDUINO_ARCH_NRF52)
  if (hw_info.model == SOFTRF_MODEL_HANDHELD &&
      dt == DISPLAY_EPD_1_54) {
    EPD_pages_mask |= (1 << VIEW_MODE_CONF);
  }
#endif

  EPD_view_mode = ui->vmode;
  if ((EPD_pages_mask & (1 << EPD_view_mode)) == 0) {
    for (int i=0; i < VIEW_MODES_COUNT; i++) {
      int next_view_mode = (EPD_view_mode + i) % VIEW_MODES_COUNT;
      if ((next_view_mode != EPD_view_mode) &&
          (EPD_pages_mask & (1 << next_view_mode))) {
        EPD_view_mode = next_view_mode;
        break;
      }
    }
  }

  switch (ui->aghost)
  {
    case ANTI_GHOSTING_2MIN:
      anti_ghosting_minutes = 2;
      break;
    case ANTI_GHOSTING_5MIN:
    case ANTI_GHOSTING_AUTO:
      anti_ghosting_minutes = 5;
      break;
    case ANTI_GHOSTING_10MIN:
      anti_ghosting_minutes = 10;
      break;
    case ANTI_GHOSTING_OFF:
    default:
      break;
  }

  SoC->ADB_ops && SoC->ADB_ops->setup();

  EPDTimeMarker = millis();
  EPD_anti_ghosting_timer = millis();

  return rval;
}

void EPD_info1()
{
  switch (hw_info.display)
  {
#if defined(EPD_ASPECT_RATIO_1C1) || defined(EPD_ASPECT_RATIO_2C1)
  case DISPLAY_EPD_1_54:
  case DISPLAY_EPD_2_7:
  case DISPLAY_EPD_2_13:
    int16_t  tbx, tby;
    uint16_t tbw, tbh;

    uint16_t x, y;

#if defined(USE_EPD_TASK)
    while (EPD_update_in_progress != EPD_UPDATE_NONE) delay(100);

//    while (!SoC->Display_lock()) { delay(10); }
#endif
    display->setFont(&FreeMonoBold18pt7b);
    display->getTextBounds(EPD_Radio_text, 0, 0, &tbx, &tby, &tbw, &tbh);

    display->fillScreen(GxEPD_WHITE);

    x = 5;
    y = (tbh + INFO_1_LINE_SPACING - 2);

#if defined(EPD_ASPECT_RATIO_2C1)
    if ((display->epd2.panel    == GxEPD2::DEPG0213BN   ||
         display->epd2.panel    == GxEPD2::GDEM0213B74) &&
         display->height()      == 128                  &&
         display->getRotation() == ROTATE_90) {
      y += 6;
    }
#endif /* EPD_ASPECT_RATIO_2C1 */

    display->setCursor(x, y);
    display->print(EPD_Radio_text);
    display->print(hw_info.rf != RF_IC_NONE ? "+" : "-");

    y += (tbh + INFO_1_LINE_SPACING);

    display->setCursor(x, y);
    display->print(EPD_GNSS_text);
    display->print(hw_info.gnss != GNSS_MODULE_NONE ? "+" : "-");

    if (hw_info.model == SOFTRF_MODEL_BADGE    ||
        hw_info.model == SOFTRF_MODEL_HANDHELD ||
        hw_info.model == SOFTRF_MODEL_NODARA   ||
        hw_info.model == SOFTRF_MODEL_AIRVENTURE) {
      if (hw_info.model != SOFTRF_MODEL_NODARA) {
        y += (tbh + INFO_1_LINE_SPACING);

        display->setCursor(x, y);
        display->print(EPD_Display_text);
        display->print(hw_info.display != DISPLAY_NONE ? "+" : "-");
      }

      y += (tbh + INFO_1_LINE_SPACING);

      display->setCursor(x, y);
      display->print(EPD_RTC_text);
      display->print(hw_info.rtc != RTC_NONE ? "+" : "-");

      if (hw_info.model != SOFTRF_MODEL_AIRVENTURE) {
        y += (tbh + INFO_1_LINE_SPACING);

        display->setCursor(x, y);
        display->print(EPD_Flash_text);
        display->print(hw_info.storage == STORAGE_FLASH ? "+" : "-");
      }
    } else if (hw_info.model == SOFTRF_MODEL_INK) {
      y += (tbh + INFO_1_LINE_SPACING);

      display->setCursor(x, y);
      display->print(EPD_Card_text);
      display->print(hw_info.storage == STORAGE_CARD  ? "+" : "-");
    }

    if (hw_info.model != SOFTRF_MODEL_HANDHELD &&
        hw_info.model != SOFTRF_MODEL_NODARA   &&
        hw_info.model != SOFTRF_MODEL_AIRVENTURE) {
      y += (tbh + INFO_1_LINE_SPACING);

      if (hw_info.baro == BARO_MODULE_NONE) {
        display->setFont(&FreeMono18pt7b);
      }

      display->setCursor(x, y);
      display->print(EPD_Baro_text);
      display->print(hw_info.baro != BARO_MODULE_NONE ? "  +" : "N/A");
    }

    if (hw_info.model == SOFTRF_MODEL_BADGE) {
      y += (tbh + INFO_1_LINE_SPACING);

      if (hw_info.imu == IMU_NONE) {
        display->setFont(&FreeMono18pt7b);
      } else {
        display->setFont(&FreeMonoBold18pt7b);
      }

      display->setCursor(x, y);
      display->print(EPD_IMU_text);
      display->print(hw_info.imu != IMU_NONE ? "  +" : "N/A");
    }

#if defined(USE_EPD_TASK)
    EPD_update_in_progress = EPD_UPDATE_SLOW;
    while (EPD_update_in_progress != EPD_UPDATE_NONE) { delay(100); }
//    SoC->Display_unlock();
#else
    display->display(false);
#endif

    delay(4000);

#if 0
    display->fillScreen(GxEPD_WHITE);

    EPD_update_in_progress = EPD_UPDATE_SLOW;
    while (EPD_update_in_progress != EPD_UPDATE_NONE) { delay(100); }
#endif

    break;
#endif /* EPD_ASPECT_RATIO_1C1 || EPD_ASPECT_RATIO_2C1 */

  case DISPLAY_NONE:
  default:
    break;
  }
}

void EPD_info2(int acfts, char *reg, char *mam, char *cn)
{
  const char *msg_line;

  switch (hw_info.display)
  {
#if defined(EPD_ASPECT_RATIO_1C1)
  case DISPLAY_EPD_1_54:
  case DISPLAY_EPD_2_7:
    int16_t  tbx, tby;
    uint16_t tbw, tbh;

    uint16_t x, y;

#if defined(USE_EPD_TASK)
    while (EPD_update_in_progress != EPD_UPDATE_NONE) delay(100);

//    while (!SoC->Display_lock()) { delay(10); }
#endif

    display->fillScreen(GxEPD_WHITE);

    if (acfts == -1) {

      display->setFont(&FreeMonoBold18pt7b);

      msg_line = "WARNING";

      display->getTextBounds(msg_line, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display->width() - tbw) / 2;
      y = display->height() / 3;
      display->setCursor(x, y);
      display->print(msg_line);

      display->setFont(&FreeMono18pt7b);

      msg_line = "NO";

      display->getTextBounds(msg_line, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display->width() - tbw) / 2;
      y = (2 * display->height()) / 3 - tbh;
      display->setCursor(x, y);
      display->print(msg_line);

      y += (tbh + INFO_1_LINE_SPACING);

      msg_line = "AIRCRAFTS";

      display->getTextBounds(msg_line, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display->width() - tbw) / 2;
      display->setCursor(x, y);
      display->print(msg_line);

      y += (tbh + INFO_1_LINE_SPACING);

      msg_line = "DATA";

      display->getTextBounds(msg_line, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display->width() - tbw) / 2;
      display->setCursor(x, y);
      display->print(msg_line);

    } else {

      char buf[TEXT_VIEW_LINE_LENGTH+1];

      snprintf(buf, sizeof(buf), "%d", acfts);

      display->setFont(&FreeMonoBold12pt7b);

      display->getTextBounds(buf, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display->width() - tbw) / 2;
      y = display->height() / 4 - tbh;
      display->setCursor(x, y);
      display->print(buf);

      y += (tbh + INFO_1_LINE_SPACING);

      msg_line = "ACFTS LOADED";

      display->getTextBounds(msg_line, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display->width() - tbw) / 2;
      display->setCursor(x, y);
      display->print(msg_line);

      y += (tbh + INFO_1_LINE_SPACING);
      y += (tbh + INFO_1_LINE_SPACING);
      y += (tbh + INFO_1_LINE_SPACING);

      msg_line = "THIS AIRCRAFT:";

      display->getTextBounds(msg_line, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display->width() - tbw) / 2;
      display->setCursor(x, y);
      display->print(msg_line);

      x = 10;
      y += (tbh + INFO_1_LINE_SPACING);

      snprintf(buf, sizeof(buf), "%s", reg);
      display->setCursor(x, y);
      display->print(buf);

      y += (tbh + INFO_1_LINE_SPACING);

      snprintf(buf, sizeof(buf), "%s", mam);
      display->setCursor(x, y);
      display->print(buf);

      y += (tbh + INFO_1_LINE_SPACING);

      snprintf(buf, sizeof(buf), " CN: %s", cn);
      display->setCursor(x, y);
      display->print(buf);
    }

#if defined(USE_EPD_TASK)
    EPD_update_in_progress = EPD_UPDATE_SLOW;
    while (EPD_update_in_progress != EPD_UPDATE_NONE) { delay(100); }
//    SoC->Display_unlock();
#else
    display->display(false);
#endif

    delay(3000);
    break;
#endif /* EPD_ASPECT_RATIO_1C1 */

  case DISPLAY_NONE:
  default:
    break;
  }
}

#if defined(ARDUINO_ARCH_NRF52)
static const char *EPD_m1_protocol_name(uint8_t protocol)
{
  switch (protocol) {
    case RF_PROTOCOL_LEGACY:   return "FLR";
    case RF_PROTOCOL_OGNTP:    return "OGN";
    case RF_PROTOCOL_FANET:    return "FAN";
#if defined(SOFTRF_ENABLE_PAW)
    case RF_PROTOCOL_ADSL_860: return "ADSL";
    case RF_PROTOCOL_PAW:      return "PAW";
    case RF_MULTI_DISABLED:    return "---";
#endif
    default:                   return "?";
  }
}

extern const char *EPD_Aircraft_Type[];

static const char *EPD_m1_region_name(uint8_t band)
{
  switch (band) {
    case RF_BAND_EU: return "EU";
    case RF_BAND_US: return "US";
    case RF_BAND_AU: return "AU";
    case RF_BAND_NZ: return "NZ";
    case RF_BAND_RU: return "RU";
    case RF_BAND_CN: return "CN";
    case RF_BAND_UK: return "UK";
    case RF_BAND_IN: return "IN";
    case RF_BAND_IL: return "IL";
    case RF_BAND_KR: return "KR";
    default: return "?";
  }
}

static const char *EPD_m1_alarm_name(uint8_t alarm)
{
  switch (alarm) {
    case TRAFFIC_ALARM_NONE: return "OFF";
    case TRAFFIC_ALARM_DISTANCE: return "DIST";
    case TRAFFIC_ALARM_VECTOR: return "VECTOR";
    case TRAFFIC_ALARM_LEGACY: return "FLR";
    case TRAFFIC_ALARM_PG_HILL: return "PG+";
    case TRAFFIC_ALARM_PG_NONE: return "PG-";
    default: return "?";
  }
}

static void EPD_m1_config_loop()
{
  if (!isTimeToEPD()) return;
#if defined(USE_EPD_TASK)
  if (EPD_update_in_progress != EPD_UPDATE_NONE) return;
#endif
  if (EPD_m1_editing) {
    if (!EPD_m1_editor_dirty) return;
    char line[24];
    display->fillScreen(GxEPD_WHITE);
    display->setFont(&FreeMonoBold9pt7b);
    display->setCursor(5, 18); display->print("EDIT SETTINGS");
    if (EPD_m1_editor_message != M1_EDITOR_MESSAGE_NONE) {
      const char *message = EPD_m1_editor_message == M1_EDITOR_MESSAGE_UNAVAILABLE ?
                            "NOT AVAILABLE" :
                            EPD_m1_editor_message == M1_EDITOR_MESSAGE_INVALID ?
                            "INVALID COMBO" :
                            EPD_m1_editor_message == M1_EDITOR_MESSAGE_USB ?
                            "UNPLUG USB" :
                            EPD_m1_editor_message == M1_EDITOR_MESSAGE_ERROR ?
                            "SAVE ERROR" : "SAVED";
      display->setCursor(5, 60); display->print(message);
      display->setCursor(5, 100);
      display->print(EPD_m1_editor_message == M1_EDITOR_MESSAGE_ERROR ||
                     EPD_m1_editor_message == M1_EDITOR_MESSAGE_SAVED ?
                     "MODE: REBOOT" : "MODE: RETURN");
    } else {
      const char *titles[] = {
        "ACTION", "AIRCRAFT", "PROTOCOL", "ALT PROTOCOL", "REGION",
        "ALARM", "UNITS", "ORIENTATION", "ID METHOD",
        "ID DIGIT 1", "ID DIGIT 2", "ID DIGIT 3", "ID DIGIT 4",
        "ID DIGIT 5", "ID DIGIT 6"
      };
      display->setCursor(5, 53); display->print(titles[EPD_m1_editor.page]);
      if (EPD_m1_editor.page >= M1_EDIT_ID_1 &&
          EPD_m1_editor.page <= M1_EDIT_ID_6) {
        snprintf(line, sizeof(line), "%06lX  DIGIT %X",
                 (unsigned long)EPD_m1_editor.edited.identity.aircraft_id,
                 M1Editor_value(EPD_m1_editor));
      } else {
        const char *label = M1Editor_label(EPD_m1_editor);
        if (strcmp(label, "?") == 0)
          snprintf(line, sizeof(line), "VALUE %u", M1Editor_value(EPD_m1_editor));
        else
          snprintf(line, sizeof(line), "%s", label);
      }
      display->setCursor(5, 83); display->print(line);
      display->setCursor(5, 141); display->print("MODE: NEXT");
      display->setCursor(5, 168); display->print("OTHER: CHANGE");
    }
#if defined(USE_EPD_TASK)
    EPD_update_in_progress = EPD_UPDATE_FAST;
#else
    display->display(true);
#endif
    EPD_m1_editor_dirty = false;
    EPDTimeMarker = millis();
    return;
  }
  if (m1_settings_status.error == M1_SETTINGS_ERROR_STORAGE &&
      m1_settings_status.tx_inhibited) {
    display->fillScreen(GxEPD_WHITE);
    display->setFont(&FreeMonoBold9pt7b);
    display->setCursor(5, 25); display->print("STORAGE ERROR");
    display->setCursor(5, 60); display->print("TX DISABLED");
    display->setCursor(5, 95); display->print("CHECK STORAGE");
    display->setCursor(5, 130); display->print("AND M1EDIT FILES");
#if defined(USE_EPD_TASK)
    EPD_update_in_progress = EPD_UPDATE_FAST;
#else
    display->display(true);
#endif
    EPDTimeMarker = millis();
    return;
  }
  char line[24];
  display->fillScreen(GxEPD_WHITE);
  display->setFont(&FreeMonoBold9pt7b);
  display->setCursor(5, 16);
  display->print("CONFIG 2X MODE");
  snprintf(line, sizeof(line), "ACFT %s",
           settings->aircraft_type <= AIRCRAFT_TYPE_STATIC ?
           EPD_Aircraft_Type[settings->aircraft_type] : "?");
  display->setCursor(5, 39); display->print(line);
  snprintf(line, sizeof(line), "%s TX %s", EPD_m1_region_name(settings->band),
           settings->txpower == RF_TX_POWER_OFF ? "OFF" :
           settings->txpower == RF_TX_POWER_LOW ? "LOW" :
           settings->txpower == RF_TX_POWER_FULL ? "FULL" : "?");
  display->setCursor(5, 62); display->print(line);
  snprintf(line, sizeof(line), "P:%s A:%s",
           EPD_m1_protocol_name(settings->rf_protocol),
           EPD_m1_protocol_name(settings->alt_rf_protocol));
  display->setCursor(5, 85); display->print(line);
  snprintf(line, sizeof(line), "ID %06lX", (unsigned long)(ThisAircraft.addr & 0xFFFFFF));
  display->setCursor(5, 108); display->print(line);
  snprintf(line, sizeof(line), "ALARM %s", EPD_m1_alarm_name(settings->alarm));
  display->setCursor(5, 131); display->print(line);
  snprintf(line, sizeof(line), "NMEA %s %c%c%c%c",
           settings->nmea_out == NMEA_BLUETOOTH ? "BT" :
           settings->nmea_out == NMEA_USB ? "USB" :
           settings->nmea_out == NMEA_OFF ? "OFF" : "?",
           settings->nmea_g ? 'G' : '-', settings->nmea_p ? 'P' : '-',
           settings->nmea_l ? 'L' : '-', settings->nmea_s ? 'S' : '-');
  display->setCursor(5, 154); display->print(line);
  if (m1_nmea_out2 != NMEA_OFF &&
      !M1NMEA_secondary_destination(m1_nmea_out2, settings->nmea_out,
                                    settings->gdl90, settings->d1090)) {
    snprintf(line, sizeof(line), "NMEA2 CONFLICT");
  } else {
    snprintf(line, sizeof(line), "NMEA2 %s %c-%c%c",
             m1_nmea_out2 == NMEA_BLUETOOTH ? "BT" :
             m1_nmea_out2 == NMEA_USB ? "USB" :
             m1_nmea_out2 == NMEA_OFF ? "OFF" : "?",
             m1_nmea2.gnss ? 'G' : '-', m1_nmea2.traffic ? 'L' : '-',
             m1_nmea2.sensor ? 'S' : '-');
  }
  display->setCursor(5, 177); display->print(line);
#if defined(USE_EPD_TASK)
  EPD_update_in_progress = EPD_UPDATE_FAST;
#else
  display->display(true);
#endif
  EPDTimeMarker = millis();
}
#endif

void EPD_loop()
{
  if (EPD_m1_blanked) return;

  switch (hw_info.display)
  {
  case DISPLAY_EPD_1_54:
  case DISPLAY_EPD_2_13:

    if (EPD_vmode_updated) {
#if defined(ARDUINO_ARCH_NRF52)
      const bool m1_page_refresh = nRF52_is_m1();
#else
      const bool m1_page_refresh = false;
#endif
#if defined(USE_EPD_TASK)
      if (EPD_update_in_progress == EPD_UPDATE_NONE) {
//      while (!SoC->Display_lock()) { delay(10); }
#else
      {
#endif
        display->fillScreen(m1_page_refresh ? GxEPD_WHITE : GxEPD_BLACK);

#if defined(USE_EPD_TASK)
        EPD_update_in_progress = EPD_UPDATE_FAST;
        while (EPD_update_in_progress != EPD_UPDATE_NONE) { delay(100); }
//      SoC->Display_unlock();
#else
        display->display(true);
#endif
        if (m1_page_refresh) {
          EPDTimeMarker = millis() - 1001UL;
#if defined(ARDUINO_ARCH_NRF52)
          EPD_m1_page_refresh.cleared(millis());
#endif
        }
        EPD_vmode_updated = false;
      }

    } else {
#if defined(ARDUINO_ARCH_NRF52)
      if (EPD_m1_page_refresh.waiting(millis())) break;
#endif
      switch (EPD_view_mode)
      {
      case VIEW_MODE_RADAR:
        EPD_radar_loop();
        break;
      case VIEW_MODE_TEXT:
        EPD_text_loop();
        break;
      case VIEW_MODE_BARO:
        EPD_baro_loop();
        break;
      case VIEW_MODE_TIME:
        EPD_time_loop();
        break;
      case VIEW_MODE_IMU:
        EPD_imu_loop();
        break;
      case VIEW_MODE_WIND:
        EPD_wind_loop();
        break;
#if defined(ARDUINO_ARCH_NRF52)
      case VIEW_MODE_CONF:
        EPD_m1_config_loop();
        break;
#endif
      case VIEW_MODE_STATUS:
      default:
        EPD_status_loop();
        break;
      }

      bool auto_ag_condition = ui->aghost == ANTI_GHOSTING_AUTO  &&
                               (EPD_view_mode == VIEW_MODE_RADAR ||
                                EPD_view_mode == VIEW_MODE_TEXT) ?
                               (Traffic_Count() == 0) : true;

      if (anti_ghosting_minutes > 0                                                &&
          (millis() - EPD_anti_ghosting_timer) > (anti_ghosting_minutes * 60000UL) &&
          auto_ag_condition) {
#if defined(USE_EPD_TASK)
        if (EPD_update_in_progress != EPD_UPDATE_NONE) break;
        EPD_update_in_progress = EPD_UPDATE_SLOW;
#else
        display->display(false);
#endif
        EPD_anti_ghosting_timer = millis();
      }
    }
    break;

  case DISPLAY_NONE:
  default:
    break;
  }
}

void EPD_fini(int reason, bool screen_saver)
{
  int16_t  tbx, tby;
  uint16_t tbw, tbh;
  uint16_t x, y;

  uint16_t display_width;
  uint16_t display_height;
  int16_t dy = 0;

  SoC->ADB_ops && SoC->ADB_ops->fini();

  const char *msg = (reason == SOFTRF_SHUTDOWN_LOWBAT ?
                     "LOW BATTERY" : "NORMAL OFF");

  switch (hw_info.display)
  {
#if defined(EPD_ASPECT_RATIO_1C1) || defined(EPD_ASPECT_RATIO_2C1)
  case DISPLAY_EPD_1_54:
  case DISPLAY_EPD_2_13:
#if defined(USE_EPD_TASK)
      while (EPD_update_in_progress != EPD_UPDATE_NONE) delay(100);
//      while (!SoC->Display_lock()) { delay(10); }
#endif
    display_width  = display->width();
    display_height = display->height();

#if defined(EPD_ASPECT_RATIO_2C1)
    if (display->epd2.panel == GxEPD2::DEPG0213BN ||
        display->epd2.panel == GxEPD2::GDEM0213B74) {
      if (display_width  == 128) display_width = 122;
      if (display_height == 128) {
        display_height = 122;
        if (display->getRotation() == ROTATE_90 ) { dy = 6; }
      }
    }
#endif /* EPD_ASPECT_RATIO_2C1 */

    if (screen_saver) {
      const char *msg_line;

      display->setFont(&FreeMonoBold12pt7b);
      display->fillScreen(GxEPD_WHITE);

      msg_line = "POWER OFF";

      display->getTextBounds(msg_line, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display_width - tbw) / 2;
      y = display_height / 3;
      display->setCursor(x, y);
      display->print(msg_line);

      msg_line = "SCREEN SAVER";

      display->getTextBounds(msg_line, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display_width - tbw) / 2;
      y = (2 * display_height) / 3;
      display->setCursor(x, y);
      display->print(msg_line);

#if defined(USE_EPD_TASK)
      /* a signal to background EPD update task */
      EPD_update_in_progress = EPD_UPDATE_SLOW /* EPD_UPDATE_FAST */;
//      SoC->Display_unlock();

//    yield();

      while (EPD_update_in_progress != EPD_UPDATE_NONE) delay(100);
//      while (!SoC->Display_lock()) { delay(10); }
#else
      display->display(false);
#endif

      SoC->loop(); /* reload WDT */

      delay(4000);

      SoC->loop(); /* reload WDT */

      display->fillScreen(GxEPD_WHITE);

    } else {

      display->fillScreen(GxEPD_WHITE);

      display->setFont(&FreeMonoBold12pt7b);
      display->getTextBounds(msg, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display_width - tbw) / 2;
      y = tbh + tbh / 2 + dy;
      display->setCursor(x, y);
      display->print(msg);

#if defined(EPD_ASPECT_RATIO_1C1)
      if (hw_info.display == DISPLAY_EPD_1_54) {
        x = (display_width  - 128) / 2;
        y = (display_height - 128) / 2 - tbh / 2 + dy;
        display->drawBitmap(x, y, sleep_icon_128x128, 128, 128, GxEPD_BLACK);
      }
#endif /* EPD_ASPECT_RATIO_1C1 */

      display->setFont(&Org_01);
      display->getTextBounds(EPD_SoftRF_text4, 0, 0, &tbx, &tby, &tbw, &tbh);

      switch (hw_info.display)
      {
#if defined(EPD_ASPECT_RATIO_2C1)
        case DISPLAY_EPD_2_13:
          x = 30;
          y = (3 * display_height) / 4 + dy;
          break;
#endif /* EPD_ASPECT_RATIO_2C1 */
#if defined(EPD_ASPECT_RATIO_1C1)
        case DISPLAY_EPD_1_54:
#endif /* EPD_ASPECT_RATIO_1C1 */
        default:
          x =  5;
          y += 128 + 17 + dy;
          break;
      }

      display->setCursor(x, y);
      display->print(EPD_SoftRF_text4);

      display->setFont(&FreeMonoBoldOblique9pt7b);
      display->print(EPD_SoftRF_text5);

      display->setFont(&FreeSerif9pt7b);
      display->getTextBounds(EPD_SoftRF_text6, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display_width - tbw) / 2;
      y += 21;
      display->setCursor(x, y);
      display->print(EPD_SoftRF_text6);
    }

#if defined(USE_EPD_TASK)
    /* a signal to background EPD update task */
    EPD_update_in_progress = EPD_UPDATE_SLOW /* EPD_UPDATE_FAST */;
//    SoC->Display_unlock();

//    yield();

    while (EPD_update_in_progress != EPD_UPDATE_NONE) delay(100);
//    while (!SoC->Display_lock()) { delay(10); }
#else
    display->display(false);
#endif

    EPD_HIBERNATE;

//    SoC->Display_unlock();
    break;
#endif /* EPD_ASPECT_RATIO_1C1 || EPD_ASPECT_RATIO_2C1 */

  case DISPLAY_NONE:
  default:
    break;
  }
}

void EPD_Mode()
{
  if (hw_info.display == DISPLAY_EPD_1_54 ||
      hw_info.display == DISPLAY_EPD_2_13) {
    for (int i=0; i < VIEW_MODES_COUNT; i++) {
      int next_view_mode = (EPD_view_mode + i) % VIEW_MODES_COUNT;
      if ((next_view_mode != EPD_view_mode) &&
          (EPD_pages_mask & (1 << next_view_mode))) {
        EPD_view_mode = next_view_mode;
        EPD_vmode_updated = true;
        break;
      }
    }
  }
}

void EPD_ModePrev()
{
  if (hw_info.display == DISPLAY_EPD_1_54 ||
      hw_info.display == DISPLAY_EPD_2_13) {
    for (int i = 1; i < VIEW_MODES_COUNT; i++) {
      int previous = (EPD_view_mode - i + VIEW_MODES_COUNT) % VIEW_MODES_COUNT;
      if (EPD_pages_mask & (1 << previous)) {
        EPD_view_mode = previous;
        EPD_vmode_updated = true;
        break;
      }
    }
  }
}

#if defined(ARDUINO_ARCH_NRF52)
static bool EPD_M1_Wake()
{
  if (!EPD_m1_blanked) return false;
  EPD_m1_blanked = false;
  EPD_vmode_updated = true;
  return true;
}

static void EPD_M1_Step(bool forward)
{
  static const uint8_t order[] = {
    VIEW_MODE_STATUS, VIEW_MODE_RADAR, VIEW_MODE_TEXT, VIEW_MODE_BARO,
    VIEW_MODE_TIME, VIEW_MODE_IMU, VIEW_MODE_CONF, VIEW_MODE_WIND
  };
  const int count = sizeof(order) / sizeof(order[0]);
  int current = 0;
  while (current < count && order[current] != EPD_view_mode) current++;
  if (current == count) current = 0;
  for (int i = 1; i < count; ++i) {
    int index = (current + (forward ? i : count - i)) % count;
    if (EPD_pages_mask & (1 << order[index])) {
      EPD_view_mode = order[index];
      EPD_vmode_updated = true;
      return;
    }
  }
}

void EPD_M1_Mode()
{
  if (EPD_M1_Wake()) return;
  if (EPD_m1_editing) {
    if (EPD_m1_editor_message == M1_EDITOR_MESSAGE_ERROR ||
        EPD_m1_editor_message == M1_EDITOR_MESSAGE_SAVED) {
      SoC->reset();
      return;
    }
    if (EPD_m1_editor_message == M1_EDITOR_MESSAGE_UNAVAILABLE) {
      EPD_m1_editing = false;
    } else if (EPD_m1_editor_message != M1_EDITOR_MESSAGE_NONE) {
      EPD_m1_editor_message = M1_EDITOR_MESSAGE_NONE;
    } else if (EPD_m1_editor.page == M1_EDIT_DECISION) {
      if (EPD_m1_editor.decision == M1_EDIT_CANCEL) {
        EPD_m1_editing = false;
      } else if (EPD_m1_editor.decision == M1_EDIT_REVIEW) {
        M1Editor_next_page(&EPD_m1_editor);
      } else {
        M1SettingsValues changes;
        if (!M1Editor_changes(EPD_m1_editor, &changes)) {
          EPD_m1_editor_message = M1_EDITOR_MESSAGE_INVALID;
        } else if (!changes.present[0] && !changes.present[1]) {
          EPD_m1_editing = false;
        } else {
          M1EditorSaveResult result = nRF52_m1_editor_save(EPD_m1_editor.edited,
                                                          changes);
          EPD_m1_editor_message = result == M1_EDITOR_SAVE_OK ?
              M1_EDITOR_MESSAGE_SAVED : result == M1_EDITOR_SAVE_USB_CONNECTED ?
              M1_EDITOR_MESSAGE_USB : result == M1_EDITOR_SAVE_INVALID ?
              M1_EDITOR_MESSAGE_INVALID : M1_EDITOR_MESSAGE_ERROR;
        }
      }
    } else {
      M1Editor_next_page(&EPD_m1_editor);
    }
    EPD_m1_editor_dirty = true;
    EPDTimeMarker = millis() - 1001UL;
    return;
  }
  EPD_M1_Step(true);
}

void EPD_M1_EditStart()
{
  if (EPD_M1_Wake() || EPD_view_mode != VIEW_MODE_CONF || EPD_m1_editing) return;
  M1SettingsEffective effective;
  EPD_m1_editor_message = nRF52_m1_editor_read(&effective) ?
                          M1_EDITOR_MESSAGE_NONE : M1_EDITOR_MESSAGE_UNAVAILABLE;
  if (EPD_m1_editor_message == M1_EDITOR_MESSAGE_NONE)
    M1Editor_begin(&EPD_m1_editor, effective);
  EPD_m1_editing = true;
  EPD_m1_editor_dirty = true;
  EPDTimeMarker = millis() - 1001UL;
}

void EPD_M1_EditChange(bool forward)
{
  if (!EPD_m1_editing || EPD_m1_editor_message != M1_EDITOR_MESSAGE_NONE) return;
  M1Editor_change(&EPD_m1_editor, forward);
  EPD_m1_editor_dirty = true;
  EPDTimeMarker = millis() - 1001UL;
}

void EPD_M1_EditCancel()
{
  if (!EPD_m1_editing) return;
  if (EPD_m1_editor_message == M1_EDITOR_MESSAGE_ERROR ||
      EPD_m1_editor_message == M1_EDITOR_MESSAGE_SAVED) return;
  EPD_m1_editing = false;
  EPDTimeMarker = millis() - 1001UL;
}

bool EPD_M1_IsEditing()
{
  return EPD_m1_editing;
}

void EPD_M1_Back()
{
  bool woke = EPD_M1_Wake();
  if (EPD_view_mode == VIEW_MODE_RADAR) {
    EPD_radar_zoom();
  } else if (!woke && EPD_view_mode != VIEW_MODE_CONF) {
    EPD_M1_Step(false);
  }
}

bool EPD_M1_IsRadar()
{
  return EPD_view_mode == VIEW_MODE_RADAR;
}

bool EPD_M1_IsConfig()
{
  return EPD_view_mode == VIEW_MODE_CONF;
}

void EPD_M1_RadarUnzoom()
{
  EPD_M1_Wake();
  EPD_radar_unzoom(false);
}

void EPD_M1_Blank()
{
  if (hw_info.display != DISPLAY_EPD_1_54) return;
#if defined(USE_EPD_TASK)
  while (EPD_update_in_progress != EPD_UPDATE_NONE) delay(100);
#endif
  display->fillScreen(GxEPD_WHITE);
#if defined(USE_EPD_TASK)
  EPD_update_in_progress = EPD_UPDATE_SLOW;
  while (EPD_update_in_progress != EPD_UPDATE_NONE) delay(100);
#else
  display->display(false);
#endif
  EPD_HIBERNATE;
  EPD_m1_blanked = true;
}
#endif

void EPD_Up()
{
  if (hw_info.display == DISPLAY_EPD_1_54) {
    switch (EPD_view_mode)
    {
    case VIEW_MODE_RADAR:
      EPD_radar_unzoom();
      break;
    case VIEW_MODE_TEXT:
      EPD_text_next();
      break;
    case VIEW_MODE_BARO:
      EPD_baro_next();
      break;
    case VIEW_MODE_TIME:
      EPD_time_next();
      break;
    case VIEW_MODE_IMU:
      EPD_imu_next();
      break;
    case VIEW_MODE_STATUS:
    default:
      EPD_status_next();
      break;
    }
  }
}

void EPD_Down()
{
  if (hw_info.display == DISPLAY_EPD_1_54) {
    switch (EPD_view_mode)
    {
    case VIEW_MODE_RADAR:
      EPD_radar_zoom();
      break;
    case VIEW_MODE_TEXT:
      EPD_text_prev();
      break;
    case VIEW_MODE_BARO:
      EPD_baro_prev();
      break;
    case VIEW_MODE_TIME:
      EPD_time_prev();
      break;
    case VIEW_MODE_IMU:
      EPD_imu_prev();
      break;
    case VIEW_MODE_STATUS:
    default:
      EPD_status_prev();
      break;
    }
  }
}

void EPD_Message(const char *msg1, const char *msg2)
{
  int16_t  tbx, tby;
  uint16_t tbw, tbh;
  uint16_t x, y;

#if defined(USE_EPD_TASK)
  if (msg1 != NULL && strlen(msg1) != 0 && EPD_update_in_progress == EPD_UPDATE_NONE) {
//  if (msg1 != NULL && strlen(msg1) != 0 && SoC->Display_lock()) {
#else
  if (msg1 != NULL && strlen(msg1) != 0) {
#endif
    display->setFont(&FreeMonoBold18pt7b);

    display->fillScreen(GxEPD_WHITE);

    uint16_t display_width  = display->width();
    uint16_t display_height = display->height();
    int16_t dy              = 0;

#if defined(EPD_ASPECT_RATIO_2C1)
    if (display->epd2.panel == GxEPD2::DEPG0213BN ||
        display->epd2.panel == GxEPD2::GDEM0213B74) {
      if (display_width  == 128) display_width = 122;
      if (display_height == 128) {
        display_height = 122;
        if (display->getRotation() == ROTATE_90 ) { dy = 6; }
      }
    }
#endif /* EPD_ASPECT_RATIO_2C1 */

    if (msg2 == NULL) {

      display->getTextBounds(msg1, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display_width - tbw) / 2;
      y = (display_height + tbh) / 2  + dy;
      display->setCursor(x, y);
      display->print(msg1);

    } else {

      display->getTextBounds(msg1, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display_width - tbw) / 2;
      y = display_height / 2 - tbh + dy;
      display->setCursor(x, y);
      display->print(msg1);

      display->getTextBounds(msg2, 0, 0, &tbx, &tby, &tbw, &tbh);
      x = (display_width - tbw) / 2;
      y = display_height / 2 + tbh + dy;
      display->setCursor(x, y);
      display->print(msg2);
    }

#if defined(USE_EPD_TASK)
    /* a signal to background EPD update task */
    EPD_update_in_progress = EPD_UPDATE_FAST;
//    SoC->Display_unlock();
//    yield();
#else
      display->display(true);
#endif
  }
}

EPD_Task_t EPD_Task( void * pvParameters )
{
//  unsigned long LockTime = millis();

  for( ;; )
  {
    if (EPD_update_in_progress != EPD_UPDATE_NONE) {
//    if (SoC->Display_lock()) {
//Serial.println("EPD_Task: lock"); Serial.flush();

//      LockTime = millis();
      display->display(EPD_update_in_progress == EPD_UPDATE_FAST ? true : false);
//Serial.println("EPD_Task: display"); Serial.flush();
      yield();

      /*
       * SYX 1942 revision of D67 display can use power_off() after partial update,
       * SYX 1948 revision - can not.
       */
      if (EPD_update_in_progress == EPD_UPDATE_FAST) { /* EPD_POWEROFF; */ }

      EPD_update_in_progress = EPD_UPDATE_NONE;
//      SoC->Display_unlock();
//Serial.println("EPD_Task: unlock"); Serial.flush();
//      delay(100);
//    } else {
//      if (millis() - LockTime > 4000) {
//        SoC->Display_unlock();
//Serial.println("EPD_Task: reseet lock"); Serial.flush();
//      }

    }

    yield();
  }
}

#endif /* USE_EPAPER */
