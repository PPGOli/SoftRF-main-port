/*
 * Moshe-format M1 settings parsing.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License, version 3 or later.
 */
#ifndef SOFTRF_M1_SETTINGS_H
#define SOFTRF_M1_SETTINGS_H

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <protocol.h>
#include "../driver/MultiRF.h"
#include "M1Identity.h"
#include "M1NMEA.h"

enum M1SettingKey {
  M1_VERSION, M1_MODE, M1_PROTOCOL, M1_ALTPROTOCOL, M1_FLR_ADSL,
  M1_BAND, M1_AIRCRAFT, M1_ALARM, M1_TXPOWER, M1_VOLUME, M1_POINTER,
  M1_BLUETOOTH, M1_NMEA_OUT, M1_NMEA_G, M1_NMEA_P, M1_NMEA_T, M1_NMEA_S,
  M1_NMEA_OUT2, M1_NMEA2_G, M1_NMEA2_P, M1_NMEA2_T, M1_NMEA2_S,
  M1_GDL90, M1_D1090, M1_STEALTH, M1_NO_TRACK, M1_POWER_SAVE, M1_RFC,
  M1_UNITS, M1_ZOOM, M1_ROTATE, M1_ORIENTATION, M1_ADB, M1_IDPREF,
  M1_ANTIGHOST, M1_TEAM, M1_ID_METHOD, M1_AIRCRAFT_ID, M1_VIEWMODE,
  M1_IGNORE_ID, M1_FOLLOW_ID, M1_HRANGE, M1_VRANGE, M1_FANET_NAME,
  M1_BAUD_RATE, M1_NMEA_E, M1_NMEA_D, M1_NMEA2_E, M1_NMEA2_D,
  M1_RELAY, M1_EXPIRE, M1_PFLAA_CS, M1_POWER_EXT, M1_ALARMLOG,
  M1_LOGFLIGHT, M1_LOGINTERVAL, M1_COMPFLASH, M1_IGC_PILOT,
  M1_IGC_TYPE, M1_IGC_REG, M1_IGC_CS, M1_GN_TO_GP, M1_GEOID,
  M1_LEAPSECS, M1_AUTO_SOS, M1_DEBUG_FLAGS,
  M1_KEY_COUNT
};

struct M1SettingDescriptor {
  const char *name;
  long minimum;
  long maximum;
  uint8_t base;
};

static const M1SettingDescriptor M1_SETTING_DESCRIPTORS[M1_KEY_COUNT] = {
  {"SoftRF", 1, 1, 10}, {"mode", 0, 0, 10},
  {"protocol", 0, 8, 10}, {"altprotocol", 0, 8, 10},
  {"flr_adsl", 0, 1, 10}, {"band", 0, 10, 10},
  {"acft_type", 0, 15, 10}, {"alarm", 0, 5, 10},
  {"tx_power", 0, 2, 10}, {"volume", 0, 3, 10},
  {"pointer", 0, 2, 10}, {"bluetooth", 0, 3, 10},
  {"nmea_out", 0, 6, 10}, {"nmea_g", 0, 255, 16},
  {"nmea_p", 0, 255, 16}, {"nmea_t", 0, 255, 16},
  {"nmea_s", 0, 255, 16}, {"nmea_out2", 0, 6, 10},
  {"nmea2_g", 0, 255, 16}, {"nmea2_p", 0, 255, 16},
  {"nmea2_t", 0, 255, 16}, {"nmea2_s", 0, 255, 16},
  {"gdl90", 0, 6, 10}, {"d1090", 0, 6, 10},
  {"stealth", 0, 1, 10}, {"no_track", 0, 1, 10},
  {"power_save", 0, 255, 10}, {"rfc", -30, 30, 10},
  {"units", 0, 2, 10}, {"zoom", 0, 3, 10},
  {"rotate", 0, 3, 10}, {"orientation", 0, 1, 10},
  {"adb", 0, 4, 10}, {"epdidpref", 0, 4, 10},
  {"antighost", 0, 4, 10}, {"team", 0, 0xffffff, 16},
  {"id_method", 0, 7, 10}, {"aircraft_id", 0, 0xffffff, 16},
  {"viewmode", 0, 7, 10}, {"ignore_id", 0, 0xffffff, 16},
  {"follow_id", 0, 0xffffff, 16}, {"hrange", 0, 255, 10},
  {"vrange", 0, 255, 10}, {"fanet_name", 0, 0, 10},
  {"baud_rate", 0, 5, 10}, {"nmea_e", 0, 3, 10},
  {"nmea_d", 0, 255, 16}, {"nmea2_e", 0, 3, 10},
  {"nmea2_d", 0, 255, 16}, {"relay", 0, 3, 10},
  {"expire", 1, 30, 10}, {"pflaa_cs", 0, 1, 10},
  {"power_ext", 0, 1, 10}, {"alarmlog", 0, 1, 10},
  {"logflight", 0, 4, 10}, {"loginterval", 1, 255, 10},
  {"compflash", 0, 1, 10}, {"igc_pilot", 0, 0, 10},
  {"igc_type", 0, 0, 10}, {"igc_reg", 0, 0, 10},
  {"igc_cs", 0, 0, 10}, {"gn_to_gp", 0, 1, 10},
  {"geoid", -128, 127, 10}, {"leapsecs", 0, 255, 10},
  {"auto_sos", 0, 2, 10}, {"debug_flags", 0, 0xffff, 16}
};

enum M1SettingParseResult {
  M1_SETTING_COMMENT,
  M1_SETTING_KNOWN,
  M1_SETTING_UNKNOWN,
  M1_SETTING_INVALID
};

struct M1SettingsValues {
  uint64_t present[2];
  long values[M1_KEY_COUNT];
  char fanet_name[33];
  char igc_pilot[33], igc_type[33], igc_reg[33], igc_cs[33];
};

static inline bool M1Settings_has(const M1SettingsValues *settings,
                                  M1SettingKey key)
{
  return   settings && key < M1_KEY_COUNT &&
         (settings->present[(unsigned)key / 64] &
          (UINT64_C(1) << ((unsigned)key % 64))) != 0;
}

static inline void M1Settings_mark(M1SettingsValues *settings,
                                  M1SettingKey key)
{
  settings->present[(unsigned)key / 64] |=
      UINT64_C(1) << ((unsigned)key % 64);
}

static inline M1SettingParseResult M1Settings_parse_line(
    const char *line, M1SettingKey *key, long *value)
{
  if (!line || !key || !value) return M1_SETTING_INVALID;
  while (isspace((unsigned char)*line)) ++line;
  if (!*line || *line == '#' || *line == '*' || *line == ';' ||
      *line == '/') {
    return M1_SETTING_COMMENT;
  }
  const char *comma = strchr(line, ',');
  if (!comma) return M1_SETTING_INVALID;

  size_t name_length = (size_t)(comma - line);
  unsigned index;
  for (index = 0; index < M1_KEY_COUNT; ++index) {
    const char *name = M1_SETTING_DESCRIPTORS[index].name;
    if (strlen(name) == name_length && strncmp(line, name, name_length) == 0) break;
  }
  if (index == M1_KEY_COUNT) return M1_SETTING_UNKNOWN;

  const M1SettingDescriptor &desc = M1_SETTING_DESCRIPTORS[index];
  const char *start = comma + 1;
  if (!*start || isspace((unsigned char)*start)) return M1_SETTING_INVALID;
  char *end;
  errno = 0;
  long parsed = strtol(start, &end, desc.base);
  if (end == start || errno == ERANGE || parsed < desc.minimum || parsed > desc.maximum)
    return M1_SETTING_INVALID;
  while (isspace((unsigned char)*end)) ++end;
  if (*end && *end != '#' && *end != '*' && *end != ';' && *end != '/')
    return M1_SETTING_INVALID;
  *key = (M1SettingKey)index;
  *value = parsed;
  return M1_SETTING_KNOWN;
}

static inline M1SettingParseResult M1Settings_collect_line(
    M1SettingsValues *settings, const char *line)
{
  if (!settings || !line) return M1_SETTING_INVALID;
  while (isspace((unsigned char)*line)) ++line;
  static const M1SettingKey text_keys[] = {
    M1_FANET_NAME, M1_IGC_PILOT, M1_IGC_TYPE, M1_IGC_REG, M1_IGC_CS
  };
  for (size_t i = 0; i < sizeof(text_keys) / sizeof(text_keys[0]); ++i) {
    M1SettingKey text_key = text_keys[i];
    const char *name = M1_SETTING_DESCRIPTORS[text_key].name;
    size_t name_length = strlen(name);
    if (strncmp(line, name, name_length) != 0 || line[name_length] != ',')
      continue;
    if (M1Settings_has(settings, text_key)) return M1_SETTING_INVALID;
    const char *start = line + name_length + 1;
    while (isspace((unsigned char)*start)) ++start;
    size_t length = strlen(start);
    while (length && isspace((unsigned char)start[length - 1])) --length;
    if (length > 32) return M1_SETTING_INVALID;
    for (size_t i = 0; i < length; ++i)
      if ((unsigned char)start[i] < 0x20 || (unsigned char)start[i] > 0x7e)
        return M1_SETTING_INVALID;
    char *destination = text_key == M1_FANET_NAME ? settings->fanet_name :
                        text_key == M1_IGC_PILOT ? settings->igc_pilot :
                        text_key == M1_IGC_TYPE ? settings->igc_type :
                        text_key == M1_IGC_REG ? settings->igc_reg :
                        settings->igc_cs;
    memcpy(destination, start, length);
    destination[length] = '\0';
    M1Settings_mark(settings, text_key);
    return M1_SETTING_KNOWN;
  }
  M1SettingKey key;
  long value;
  M1SettingParseResult result = M1Settings_parse_line(line, &key, &value);
  if (result != M1_SETTING_KNOWN) return result;
  if (M1Settings_has(settings, key)) return M1_SETTING_INVALID;
  M1Settings_mark(settings, key);
  settings->values[key] = value;
  return M1_SETTING_KNOWN;
}

static inline bool M1Settings_update_line(const char *line, M1SettingKey key,
                                         long value, char *out, size_t out_size)
{
  M1SettingKey parsed_key;
  long old_value;
  if (!out || !out_size || M1Settings_parse_line(line, &parsed_key, &old_value)
      != M1_SETTING_KNOWN || parsed_key != key) return false;
  const M1SettingDescriptor &desc = M1_SETTING_DESCRIPTORS[key];
  if (value < desc.minimum || value > desc.maximum) return false;
  const char *start = strchr(line, ',') + 1;
  char *end;
  strtol(start, &end, desc.base);
  int count = desc.base == 16 ?
      snprintf(out, out_size, "%.*s%lX%s", (int)(start - line), line,
               (unsigned long)value, end) :
      snprintf(out, out_size, "%.*s%ld%s", (int)(start - line), line, value, end);
  return count >= 0 && (size_t)count < out_size;
}

static inline bool M1Settings_protocol_from_file(long value, bool alternate,
                                                 uint8_t *protocol)
{
  if (!protocol) return false;
  switch (value) {
    case 0: if (!alternate) return false; *protocol = RF_MULTI_DISABLED; return true;
    case 1: *protocol = RF_PROTOCOL_OGNTP; return true;
    case 2: *protocol = RF_PROTOCOL_PAW; return true;
    case 5: *protocol = RF_PROTOCOL_FANET; return true;
    case 7: *protocol = RF_PROTOCOL_LEGACY; return true;
    case 8: *protocol = RF_PROTOCOL_ADSL_860; return true;
    default: return false;
  }
}

static inline bool M1Settings_protocol_to_file(uint8_t protocol, bool alternate,
                                               long *value)
{
  if (!value) return false;
  switch (protocol) {
    case RF_MULTI_DISABLED: if (!alternate) return false; *value = 0; return true;
    case RF_PROTOCOL_OGNTP: *value = 1; return true;
    case RF_PROTOCOL_PAW: *value = 2; return true;
    case RF_PROTOCOL_FANET: *value = 5; return true;
    case RF_PROTOCOL_LEGACY: *value = 7; return true;
    case RF_PROTOCOL_ADSL_860: *value = 8; return true;
    default: return false;
  }
}

static inline bool M1Settings_power_from_file(long value, uint8_t *power)
{
  if (!power || value < 0 || value > 2) return false;
  *power = (uint8_t)(2 - value);
  return true;
}

static inline bool M1Settings_power_to_file(uint8_t power, long *value)
{
  if (!value || power > 2) return false;
  *value = 2 - power;
  return true;
}

static inline bool M1Settings_alarm_from_file(long value, uint8_t *alarm)
{
  if (!alarm || value < 0 || value > 5) return false;
  *alarm = (uint8_t)value;
  return true;
}

enum M1SettingsSource {
  M1_SETTINGS_UNAVAILABLE, M1_SETTINGS_FILE, M1_SETTINGS_EEPROM,
  M1_SETTINGS_DEFAULTS
};

enum M1SettingsReadResult {
  M1_SETTINGS_READ_ERROR, M1_SETTINGS_READ_MALFORMED, M1_SETTINGS_READ_OK
};

template <typename Restore>
static inline bool M1Settings_restore_unreadable_file(M1SettingsReadResult result,
                                                     Restore restore)
{
  return result == M1_SETTINGS_READ_ERROR && restore();
}

enum M1SettingsError {
  M1_SETTINGS_ERROR_NONE, M1_SETTINGS_ERROR_STORAGE, M1_SETTINGS_ERROR_READ,
  M1_SETTINGS_ERROR_UNSAFE, M1_SETTINGS_ERROR_USB_WRITE
};

struct M1SettingsStatus {
  M1SettingsSource source;
  bool tx_inhibited;
  bool unsupported;
  M1SettingsError error;
};

extern volatile M1SettingsStatus m1_settings_status;

static inline void M1Settings_storage_changed(volatile M1SettingsStatus *status,
                                              uint8_t *txpower)
{
  status->tx_inhibited = true;
  status->source = M1_SETTINGS_UNAVAILABLE;
  status->error = M1_SETTINGS_ERROR_USB_WRITE;
  *txpower = 2; // RF_TX_POWER_OFF
}

static inline bool M1Settings_filename_equals(const char *name, const char *expected)
{
  while (*name && *expected &&
         tolower((unsigned char)*name) == (unsigned char)*expected) {
    ++name;
    ++expected;
  }
  return !*name && !*expected;
}

static inline bool M1Settings_is_filename(const char *name)
{
  return M1Settings_filename_equals(name, "settings.txt");
}

// Cross-check iteration against the raw directory; either path can fail.
template <typename DirEntry, typename Root>
static inline int M1Settings_scan_root_name(Root &root, const char *name_to_find)
{
  if (!root || !root.isDir()) return -1;
  unsigned names = 0, entries = 0, matches = 0;
  for (;;) {
    auto entry = root.openNextFile();
    if (!entry) break;
    char name[256];
    if (!entry.getName(name, sizeof(name))) return -1;
    ++names;
    if (M1Settings_filename_equals(name, name_to_find)) {
      if (!entry.isFile()) return -1;
      ++matches;
    }
    entry.close();
  }
  if (root.getError() || !root.seekSet(0)) return -1;
  DirEntry raw;
  int n;
  while ((n = root.readDir(&raw)) > 0) ++entries;
  if (n < 0 || root.getError() || names != entries || matches > 1) return -1;
  return matches ? 1 : 0;
}

template <typename DirEntry, typename Root>
static inline int M1Settings_scan_root(Root &root)
{
  return M1Settings_scan_root_name<DirEntry>(root, "settings.txt");
}

struct M1SettingsDocument {
  M1SettingsValues values;
  bool invalid;
  bool unknown;
};

// Reader returns a byte, -1 at EOF, or -2 on an I/O error.
typedef int (*M1SettingsReadByte)(void *context);

static inline M1SettingsReadResult M1Settings_read_document(
    M1SettingsDocument *doc, M1SettingsReadByte read_byte, void *context)
{
  if (!doc || !read_byte) return M1_SETTINGS_READ_ERROR;
  memset(doc, 0, sizeof(*doc));
  char line[256];
  size_t used = 0;
  size_t total = 0;
  for (;;) {
    int c = read_byte(context);
    if (c < -1 || c > 255) return M1_SETTINGS_READ_ERROR;
    if (c >= 0 && ++total > 65536) return M1_SETTINGS_READ_MALFORMED;
    if (c == 0) return M1_SETTINGS_READ_MALFORMED;
    if (c == -1 || c == '\n') {
      line[used] = '\0';
      M1SettingParseResult result = M1Settings_collect_line(&doc->values, line);
      if (result == M1_SETTING_INVALID) doc->invalid = true;
      if (result == M1_SETTING_UNKNOWN) doc->unknown = true;
      used = 0;
      if (c == -1) break;
    } else {
      if (used + 1 >= sizeof(line)) return M1_SETTINGS_READ_MALFORMED;
      line[used++] = (char)c;
    }
  }
  return M1_SETTINGS_READ_OK;
}

// The fork stores a magic word followed by newline-delimited two-character keys.
typedef uint8_t (*M1SettingsReadEEPROMByte)(void *context, size_t index);

static inline bool M1Settings_read_fork_eeprom(M1SettingsDocument *doc,
                                              M1SettingsReadEEPROMByte read_byte,
                                              void *context, size_t size)
{
  static const char *const shorthand[M1_KEY_COUNT] = {
    "sr", "md", "pc", "ap", "fa", "bd", "at", "al", "tx", "bz", "po",
    "bt", "n1", "g1", "p1", "t1", "s1", "n2", "g2", "p2", "t2", "s2",
    "90", "d9", "st", "nt", "ps", "fc", "un", "zm", "rt", "or", "db",
    "if",     "gh", "tm", "im", "ai", "vm", "ii", "fi", "hr", "vr", "cs",
    "br", "e1", "d1", "e2", "d2", "ry", "ex", "ac", "px", "ag", "lg",
    "li", "cf", "pl", "mm", "rg", "ci", "gn", "ge", "ls", "as", "dg"
  };
  if (!doc || !read_byte || size < 768) return false;
  const uint8_t magic[] = {0xbe, 0xca, 0xde, 0xfa};
  for (size_t i = 0; i < sizeof(magic); ++i)
    if (read_byte(context, i) != magic[i]) return false;
  memset(doc, 0, sizeof(*doc));
  M1Settings_mark(&doc->values, M1_VERSION);
  doc->values.values[M1_VERSION] = 1;
  char line[256];
  size_t used = 0, count = 0;
  for (size_t i = sizeof(magic); i < 768; ++i) {
    uint8_t c = read_byte(context, i);
    if (c == 0) return used == 0 && count != 0;
    if (c != '\n') {
      if (used + 1 >= sizeof(line)) return false;
      line[used++] = (char)c;
      continue;
    }
    if (used < 3) return false;
    line[used] = '\0';
    unsigned key;
    for (key = 1; key < M1_KEY_COUNT; ++key)
      if (line[0] == shorthand[key][0] && line[1] == shorthand[key][1]) break;
    if (key == M1_KEY_COUNT) {
      doc->unknown = true;
    } else {
      char expanded[256];
      const char *value = line + 2;
      if (key == M1_MODE && strcmp(value, "16") == 0) value = "0";
      int n = snprintf(expanded, sizeof(expanded), "%s,%s",
                       M1_SETTING_DESCRIPTORS[key].name, value);
      if (n < 0 || (size_t)n >= sizeof(expanded)) return false;
      M1SettingParseResult result = M1Settings_collect_line(&doc->values, expanded);
      if (result != M1_SETTING_KNOWN) doc->invalid = true;
    }
    used = 0;
    ++count;
  }
  return false;
}

struct M1SettingsEffective {
  uint8_t mode, protocol, alternate, combined, band, aircraft, alarm;
  uint8_t txpower, volume, pointer, nmea_out, stealth, no_track;
  int8_t frequency_correction;
  uint8_t units, zoom, rotate, orientation, adb, idpref, antighost;
  uint32_t team;
  uint8_t nmea_g, nmea_p, nmea_l, nmea_s;
  M1IdentitySettings identity;
  uint8_t viewmode;
  uint8_t gdl90, d1090, power_save;
  uint32_t ignore_id, follow_id;
  uint8_t nmea_out2, hrange, vrange, expire, pflaa_cs;
  char fanet_name[33];
  M1NMEASecondary nmea2;
  uint8_t gn_to_gp;
};

static inline bool M1Settings_output_destination(uint8_t value)
{
  return value == 0 || value == 4 || value == 5;
}

// The fork and the newer UI swapped the Wind and Settings screen numbers.
static inline uint8_t M1Settings_viewmode(uint8_t value)
{
  return value == 6 ? 7 : value == 7 ? 6 : value;
}

static inline bool M1Settings_runtime_valid(const M1SettingsEffective &s)
{
  return s.mode == 0 && s.band >= 1 && s.band <= 10 && s.band != 7 &&
         s.aircraft <= 15 && s.alarm <= 5 && s.txpower <= 2 &&
         s.volume <= 2 && s.pointer <= 2 &&
         M1Settings_output_destination(s.nmea_out) &&
         M1Settings_output_destination(s.gdl90) &&
         M1Settings_output_destination(s.d1090) &&
         M1Settings_output_destination(s.nmea_out2) &&
         s.power_save <= 1 && s.expire >= 1 && s.expire <= 30 &&
         s.pflaa_cs <= 1 && s.gn_to_gp <= 1 &&
         M1NMEA_sensor_valid(s.nmea_s) &&
         M1NMEA_secondary_valid(s.nmea2) &&
         s.frequency_correction >= -30 && s.frequency_correction <= 30 &&
         s.combined <= 1 && s.viewmode <= 7 && s.ignore_id <= 0xffffff &&
         s.follow_id <= 0xffffff &&
         M1Identity_valid(s.identity) &&
         MultiRF_valid(s.protocol, s.alternate) &&
         ((s.protocol != RF_PROTOCOL_PAW && s.alternate != RF_PROTOCOL_PAW) ||
          s.band == 1 || s.band == 5);
}

// Starts with caller-supplied defaults, never with EEPROM values.
static inline bool M1Settings_apply(const M1SettingsDocument *doc,
                                    M1SettingsEffective *out,
                                    bool *unsupported)
{
  if (!doc || !out || !unsupported) return false;
  *unsupported = doc->unknown;
  bool valid = !doc->invalid && !doc->unknown &&
               M1Settings_has(&doc->values, M1_VERSION) &&
               M1Settings_has(&doc->values, M1_PROTOCOL) &&
               M1Settings_has(&doc->values, M1_BAND) &&
               M1Settings_has(&doc->values, M1_AIRCRAFT) &&
               M1Settings_has(&doc->values, M1_TXPOWER);
  const M1SettingsValues *v = &doc->values;
  for (unsigned i = M1_MODE; i < M1_KEY_COUNT; ++i) {
    M1SettingKey key = (M1SettingKey)i;
    if (!M1Settings_has(v, key)) continue;
    long x = v->values[i];
    switch (key) {
      case M1_MODE: out->mode = (uint8_t)x; break;
      case M1_PROTOCOL:
        if (!M1Settings_protocol_from_file(x, false, &out->protocol)) valid = false;
        break;
      case M1_ALTPROTOCOL:
        if (!M1Settings_protocol_from_file(x, true, &out->alternate)) valid = false;
        break;
      case M1_FLR_ADSL: out->combined = (uint8_t)x; break;
      // The port maps AUTO and UK to EU rather than respecting the file.
      case M1_BAND:
        if (x == 0 || x == 7) valid = false;
        else out->band = (uint8_t)x;
        break;
      case M1_AIRCRAFT: out->aircraft = (uint8_t)x; break;
      case M1_ALARM:
        if (!M1Settings_alarm_from_file(x, &out->alarm)) valid = false;
        break;
      case M1_TXPOWER:
        if (!M1Settings_power_from_file(x, &out->txpower)) valid = false;
        break;
      case M1_VOLUME:
        if (!M1Settings_power_from_file(x, &out->volume)) {
          *unsupported = true; valid = false;
        }
        break;
      case M1_POINTER: out->pointer = (uint8_t)x; break;
      case M1_BLUETOOTH:
        if (x != 2) { *unsupported = true; valid = false; }
        break;
      case M1_NMEA_OUT:
        if (M1Settings_output_destination((uint8_t)x)) out->nmea_out = (uint8_t)x;
        else { *unsupported = true; valid = false; }
        break;
      case M1_GDL90:
      case M1_D1090:
        if (!M1Settings_output_destination((uint8_t)x)) {
          *unsupported = true; valid = false;
        } else if (key == M1_GDL90) {
          out->gdl90 = (uint8_t)x;
        } else {
          out->d1090 = (uint8_t)x;
        }
        break;
      case M1_STEALTH: out->stealth = (uint8_t)x; break;
      case M1_NO_TRACK: out->no_track = (uint8_t)x; break;
      case M1_RFC: out->frequency_correction = (int8_t)x; break;
      case M1_UNITS: out->units = (uint8_t)x; break;
      case M1_ZOOM: out->zoom = (uint8_t)x; break;
      case M1_ROTATE: out->rotate = (uint8_t)x; break;
      case M1_ORIENTATION: out->orientation = (uint8_t)x; break;
      case M1_ADB: out->adb = (uint8_t)x; break;
      case M1_IDPREF:
        if (x > 3) { *unsupported = true; valid = false; }
        else out->idpref = (uint8_t)x;
        break;
      case M1_ANTIGHOST: out->antighost = (uint8_t)x; break;
      case M1_TEAM: out->team = (uint32_t)x; break;
      case M1_ID_METHOD: out->identity.method = (uint8_t)x; break;
      case M1_AIRCRAFT_ID: out->identity.aircraft_id = (uint32_t)x; break;
      case M1_VIEWMODE: out->viewmode = M1Settings_viewmode((uint8_t)x); break;
      case M1_IGNORE_ID: out->ignore_id = (uint32_t)x; break;
      case M1_FOLLOW_ID: out->follow_id = (uint32_t)x; break;
      case M1_HRANGE: out->hrange = (uint8_t)x; break;
      case M1_VRANGE: out->vrange = (uint8_t)x; break;
      case M1_FANET_NAME:
        memcpy(out->fanet_name, v->fanet_name, sizeof(out->fanet_name));
        break;
      case M1_BAUD_RATE: case M1_NMEA_E: case M1_NMEA_D:
      case M1_NMEA2_E: case M1_NMEA2_D: case M1_RELAY:
      case M1_POWER_EXT: case M1_ALARMLOG: case M1_LOGFLIGHT:
      case M1_COMPFLASH: case M1_AUTO_SOS:
      case M1_DEBUG_FLAGS:
        if (x != 0) { *unsupported = true; valid = false; }
        break;
      case M1_EXPIRE: out->expire = (uint8_t)x; break;
      case M1_GN_TO_GP: out->gn_to_gp = (uint8_t)x; break;
      case M1_PFLAA_CS: out->pflaa_cs = (uint8_t)x; break;
      case M1_LOGINTERVAL:
        if (M1Settings_has(v, M1_LOGFLIGHT) &&
            v->values[M1_LOGFLIGHT] != 0) {
          *unsupported = true; valid = false;
        }
        break;
      case M1_IGC_PILOT: case M1_IGC_TYPE: case M1_IGC_REG: case M1_IGC_CS:
        if (M1Settings_has(v, M1_LOGFLIGHT) &&
            v->values[M1_LOGFLIGHT] != 0) {
          *unsupported = true; valid = false;
        }
        break;
      case M1_GEOID:
        if (x != 0) { *unsupported = true; valid = false; }
        break;
      case M1_LEAPSECS:
        if (x != 18) { *unsupported = true; valid = false; }
        break;
      case M1_NMEA_G:
      case M1_NMEA_T:
        if (!M1NMEA_basic_mask_valid((uint8_t)x,
                                     key == M1_NMEA_G ?
                                         M1_NMEA_GNSS_SUPPORTED :
                                         M1_NMEA_TRAFFIC_SUPPORTED)) {
          *unsupported = true;
          valid = false;
        } else if (key == M1_NMEA_G) {
          out->nmea_g = x != 0;
        } else {
          out->nmea_l = x != 0;
        }
        break;
      case M1_NMEA_S:
        if (!M1NMEA_sensor_valid((uint8_t)x)) { *unsupported = true; valid = false; }
        else out->nmea_s = (uint8_t)x;
        break;
      case M1_NMEA_P:
        if (x != 0) { *unsupported = true; valid = false; }
        else out->nmea_p = 0;
        break;
      case M1_NMEA_OUT2:
        if (M1Settings_output_destination((uint8_t)x))
          out->nmea_out2 = (uint8_t)x;
        else { *unsupported = true; valid = false; }
        break;
      case M1_NMEA2_G:
        if (x != 0 && x != 1) { *unsupported = true; valid = false; }
        else out->nmea2.gnss = (uint8_t)x;
        break;
      case M1_NMEA2_T:
        if (x != 0 && x != 1) { *unsupported = true; valid = false; }
        else out->nmea2.traffic = (uint8_t)x;
        break;
      case M1_NMEA2_S:
        if (!M1NMEA_sensor_valid((uint8_t)x)) { *unsupported = true; valid = false; }
        else out->nmea2.sensor = (uint8_t)x;
        break;
      case M1_NMEA2_P:
        if (x != 0) { *unsupported = true; valid = false; }
        break;
      case M1_POWER_SAVE:
        if (x > 1) { *unsupported = true; valid = false; }
        else out->power_save = (uint8_t)x;
        break;
      default:
        *unsupported = true; break;
    }
  }
  if (out->nmea_out != 0 &&
      (out->nmea_out == out->gdl90 || out->nmea_out == out->d1090))
    out->nmea_out = 0;
  if (!M1Settings_runtime_valid(*out)) valid = false;
  if (!valid) out->txpower = 2; // RF_TX_POWER_OFF
  return valid;
}

#endif
