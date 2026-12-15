/*
 * Runtime subset of the Moshe-format configurator protocol.
 * PSRFS security-key access is disabled on M1 because the command name is shared.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_CONFIG_H
#define SOFTRF_M1_CONFIG_H

#include "../../platform/M1Settings.h"

enum M1ConfigCommandType {
  M1_CONFIG_OTHER, M1_CONFIG_INVALID, M1_CONFIG_DUMP,
  M1_CONFIG_READ, M1_CONFIG_WRITE, M1_CONFIG_SAVE
};

struct M1ConfigCommand {
  M1ConfigCommandType type;
  char key[33];
  char value[33];
  uint8_t version;
};

static inline int M1Config_hex(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

static inline bool M1Config_sentence(const char *body, char *out, size_t size)
{
  if (!body || !out || !size) return false;
  unsigned checksum = 0;
  for (const char *p = body; *p; ++p) checksum ^= (uint8_t)*p;
  int n = snprintf(out, size, "$%s*%02X\r\n", body, checksum);
  return n >= 0 && (size_t)n < size;
}

static inline bool M1Config_value(const char *key, long value, bool framed,
                                  char *out, size_t size)
{
  if (!key || !out || !size) return false;
  const bool hex_id = !strcmp(key, "aircraft_id") || !strcmp(key, "team") ||
                      !strcmp(key, "ignore_id") || !strcmp(key, "follow_id");
  const bool hex_mask = !strcmp(key, "nmea_g") || !strcmp(key, "nmea_t") ||
                        !strcmp(key, "nmea_s") || !strcmp(key, "nmea2_g") ||
                        !strcmp(key, "nmea2_t") || !strcmp(key, "nmea2_s");
  if (!framed) {
    int n = hex_id ? snprintf(out, size, "%s,%06lX\r\n", key, (unsigned long)value) :
            hex_mask ? snprintf(out, size, "%s,%02lX\r\n", key, (unsigned long)value) :
                     snprintf(out, size, "%s,%ld\r\n", key, value);
    return n >= 0 && (size_t)n < size;
  }
  char body[80];
  int n = hex_id ?
      snprintf(body, sizeof(body), "PSRFS,0,%s,%06lX", key, (unsigned long)value) :
      hex_mask ? snprintf(body, sizeof(body), "PSRFS,0,%s,%02lX", key, (unsigned long)value) :
      snprintf(body, sizeof(body), "PSRFS,0,%s,%ld", key, value);
  return n >= 0 && (size_t)n < sizeof(body) && M1Config_sentence(body, out, size);
}

// The input is one complete sentence, without its line terminator.
static inline M1ConfigCommand M1Config_parse(const char *text, size_t length)
{
  M1ConfigCommand result = {M1_CONFIG_OTHER, {0}, {0}, 0};
  if (!text || length < 7 || text[0] != '$') return result;
  const bool settings = length >= 7 && !strncmp(text, "$PSRFS,", 7);
  const bool save = length >= 10 && !strncmp(text, "$PSRFC,SAV", 10);
  if (!settings && !save) return result;
  result.type = M1_CONFIG_INVALID;
  if (length < 11 || text[length - 3] != '*') return result;
  int hi = M1Config_hex(text[length - 2]), lo = M1Config_hex(text[length - 1]);
  if (hi < 0 || lo < 0) return result;
  unsigned checksum = 0;
  for (size_t i = 1; i < length - 3; ++i) checksum ^= (uint8_t)text[i];
  if (checksum != (unsigned)(hi * 16 + lo)) return result;
  const size_t body_length = length - 3;
  if (save) {
    if (body_length == 10) result.type = M1_CONFIG_SAVE;
    return result;
  }
  if (body_length == 8 && text[7] == '?') {
    result.type = M1_CONFIG_DUMP;
    return result;
  }
  if (body_length < 10 || (text[7] != '0' && text[7] != '1') ||
      text[8] != ',') return result;
  result.version = (uint8_t)(text[7] - '0');
  const char *key = text + 9;
  const char *end = text + body_length;
  const char *comma = (const char *)memchr(key, ',', end - key);
  const size_t key_length = (size_t)((comma ? comma : end) - key);
  if (!key_length || key_length >= sizeof(result.key)) return result;
  memcpy(result.key, key, key_length);
  result.key[key_length] = '\0';
  if (!strcmp(result.key, "?") && !comma) {
    result.type = M1_CONFIG_DUMP;
  } else if (!comma || (end - comma == 2 && comma[1] == '?')) {
    result.type = M1_CONFIG_READ;
  } else {
    size_t value_length = (size_t)(end - comma - 1);
    if (!value_length || value_length >= sizeof(result.value) ||
        memchr(comma + 1, ',', value_length)) return result;
    memcpy(result.value, comma + 1, value_length);
    result.value[value_length] = '\0';
    result.type = M1_CONFIG_WRITE;
  }
  return result;
}

struct M1ConfigStage {
  M1SettingsValues values;
  uint32_t last_update;
  uint8_t owner;
  uint8_t expected;
  uint8_t received;
  bool active;
  bool invalid;
};

enum M1ConfigStageResult {
  M1_CONFIG_STAGE_OK, M1_CONFIG_STAGE_INVALID, M1_CONFIG_STAGE_BUSY
};

static inline void M1Config_stage_reset(M1ConfigStage *stage)
{
  memset(stage, 0, sizeof(*stage));
}

static inline bool M1Config_stage_expired(const M1ConfigStage &stage, uint32_t now)
{
  return stage.active && (uint32_t)(now - stage.last_update) > 30000;
}

static inline bool M1Config_writable_key(M1SettingKey key)
{
  switch (key) {
    case M1_PROTOCOL: case M1_ALTPROTOCOL: case M1_FLR_ADSL: case M1_BAND:
    case M1_AIRCRAFT: case M1_ALARM: case M1_TXPOWER: case M1_VOLUME:
    case M1_POINTER: case M1_NMEA_OUT: case M1_NMEA_G: case M1_NMEA_T: case M1_NMEA_S:
    case M1_GDL90: case M1_D1090:
    case M1_NMEA_OUT2: case M1_NMEA2_G: case M1_NMEA2_T: case M1_NMEA2_S:
    case M1_HRANGE: case M1_VRANGE:
    case M1_EXPIRE: case M1_PFLAA_CS:
    case M1_STEALTH: case M1_NO_TRACK: case M1_POWER_SAVE:
    case M1_RFC: case M1_UNITS: case M1_ZOOM: case M1_ROTATE:
    case M1_ORIENTATION: case M1_ADB: case M1_IDPREF: case M1_ANTIGHOST:
    case M1_TEAM: case M1_ID_METHOD: case M1_AIRCRAFT_ID: case M1_VIEWMODE:
    case M1_IGNORE_ID: case M1_FOLLOW_ID: case M1_GN_TO_GP:
      return true;
    default:
      return false;
  }
}

static inline M1ConfigStageResult M1Config_stage_begin(
    M1ConfigStage *stage, const M1ConfigCommand &command, uint8_t owner,
    uint32_t now)
{
  if (!stage || command.type != M1_CONFIG_WRITE || command.version != 0 ||
      strcmp(command.key, "txn_count")) return M1_CONFIG_STAGE_INVALID;
  if (M1Config_stage_expired(*stage, now)) M1Config_stage_reset(stage);
  if (stage->active && stage->owner != owner) return M1_CONFIG_STAGE_BUSY;
  char *end;
  errno = 0;
  long count = strtol(command.value, &end, 10);
  if (!*command.value || *end || errno == ERANGE || count < 1 || count > M1_KEY_COUNT) {
    if (stage->active) stage->invalid = true;
    return M1_CONFIG_STAGE_INVALID;
  }
  M1Config_stage_reset(stage);
  stage->active = true;
  stage->owner = owner;
  stage->last_update = now;
  stage->expected = (uint8_t)count;
  return M1_CONFIG_STAGE_OK;
}

static inline M1ConfigStageResult M1Config_stage_write(
    M1ConfigStage *stage, const M1ConfigCommand &command, uint8_t owner,
    uint32_t now)
{
  if (!stage || command.type != M1_CONFIG_WRITE) return M1_CONFIG_STAGE_INVALID;
  if (M1Config_stage_expired(*stage, now)) M1Config_stage_reset(stage);
  if (!stage->active) return M1_CONFIG_STAGE_INVALID;
  if (stage->active && stage->owner != owner) return M1_CONFIG_STAGE_BUSY;
  stage->last_update = now;
  char line[70];
  int n = snprintf(line, sizeof(line), "%s,%s", command.key, command.value);
  M1SettingKey key;
  long value;
  if (stage->invalid || command.version != 0 || n < 0 ||
      (size_t)n >= sizeof(line) ||
      M1Settings_parse_line(line, &key, &value) != M1_SETTING_KNOWN ||
      !M1Config_writable_key(key) ||
      M1Settings_has(&stage->values, key) ||
      stage->received >= stage->expected) {
    stage->invalid = true;
    return M1_CONFIG_STAGE_INVALID;
  }
  M1Settings_mark(&stage->values, key);
  stage->values.values[key] = value;
  ++stage->received;
  return M1_CONFIG_STAGE_OK;
}

static inline bool M1Config_stage_apply(const M1ConfigStage &stage,
                                       uint8_t owner, uint32_t now,
                                       const M1SettingsEffective &current,
                                       M1SettingsEffective *candidate)
{
  if (!candidate || !stage.active || stage.invalid ||
      stage.received != stage.expected || stage.owner != owner ||
      M1Config_stage_expired(stage, now) || !M1Settings_runtime_valid(current))
    return false;
  M1SettingsDocument doc = {};
  doc.values = stage.values;
  long protocol, power;
  if (!M1Settings_protocol_to_file(current.protocol, false, &protocol) ||
      !M1Settings_power_to_file(current.txpower, &power)) return false;
  const M1SettingKey required[] = {M1_VERSION, M1_PROTOCOL, M1_BAND,
                                   M1_AIRCRAFT, M1_TXPOWER};
  const long defaults[] = {1, protocol, current.band, current.aircraft, power};
  for (size_t i = 0; i < sizeof(required) / sizeof(required[0]); ++i) {
    M1SettingKey key = required[i];
    if (!M1Settings_has(&doc.values, key)) {
      M1Settings_mark(&doc.values, key);
      doc.values.values[key] = defaults[i];
    }
  }
  *candidate = current;
  bool unsupported;
  return M1Settings_apply(&doc, candidate, &unsupported);
}

static inline bool M1Config_in_buffer(const uint8_t *buffer, size_t length)
{
  if (!buffer) return false;
  for (size_t i = length; i > 0; --i) {
    if (buffer[i - 1] == '$') {
      return M1Config_parse((const char *)&buffer[i - 1], length - i + 1).type !=
             M1_CONFIG_OTHER;
    }
  }
  return false;
}

struct M1ConfigRuntime {
  uint8_t protocol, alternate, combined, txpower, volume, nmea_out;
  uint8_t stealth, no_track;
  int8_t frequency_correction;
  M1SettingsSource source;
  M1IdentitySettings identity;
  uint8_t band, aircraft, alarm, pointer;
  bool writable;
  uint8_t units, zoom, rotate, orientation, adb, idpref, antighost, viewmode;
  uint32_t team, ignore_id, follow_id;
  uint8_t gdl90, d1090, power_save, nmea_g, nmea_t, nmea_s;
  uint8_t nmea_out2, hrange, vrange, expire, pflaa_cs;
  M1NMEASecondary nmea2;
  uint8_t gn_to_gp;
};

// Only report values with a known equivalent in the configurator's schema.
static inline bool M1Config_read(const M1ConfigRuntime *s, const char *key,
                                 long *value)
{
  if (!s || !key || !value) return false;
  if (!strcmp(key, "protocol"))
    return M1Settings_protocol_to_file(s->protocol, false, value);
  if (!strcmp(key, "altprotocol"))
    return M1Settings_protocol_to_file(s->alternate, true, value);
  if (!strcmp(key, "tx_power")) return M1Settings_power_to_file(s->txpower, value);
  if (!strcmp(key, "volume")) return M1Settings_power_to_file(s->volume, value);
  if (!strcmp(key, "flr_adsl") && s->combined <= 1) *value = s->combined;
  else if (!strcmp(key, "rfc") && s->frequency_correction >= -30 &&
           s->frequency_correction <= 30) *value = s->frequency_correction;
  else if (!strcmp(key, "nmea_out") && M1Settings_output_destination(s->nmea_out)) *value = s->nmea_out;
  else if (!strcmp(key, "nmea_out2") && M1Settings_output_destination(s->nmea_out2)) *value = s->nmea_out2;
  else if (!strcmp(key, "nmea2_g") && M1NMEA_secondary_valid(s->nmea2)) *value = s->nmea2.gnss;
  else if (!strcmp(key, "nmea2_t") && M1NMEA_secondary_valid(s->nmea2)) *value = s->nmea2.traffic;
  else if (!strcmp(key, "nmea2_s") && M1NMEA_secondary_valid(s->nmea2)) *value = s->nmea2.sensor;
  else if (!strcmp(key, "nmea_g") && s->nmea_g <= 1) *value = s->nmea_g;
  else if (!strcmp(key, "nmea_t") && s->nmea_t <= 1) *value = s->nmea_t;
  else if (!strcmp(key, "nmea_s") && M1NMEA_sensor_valid(s->nmea_s)) *value = s->nmea_s;
  else if (!strcmp(key, "gn_to_gp") && s->gn_to_gp <= 1) *value = s->gn_to_gp;
  else if (!strcmp(key, "gdl90") && M1Settings_output_destination(s->gdl90)) *value = s->gdl90;
  else if (!strcmp(key, "d1090") && M1Settings_output_destination(s->d1090)) *value = s->d1090;
  else if (!strcmp(key, "power_save") && s->power_save <= 1) *value = s->power_save;
  else if (!strcmp(key, "hrange")) *value = s->hrange;
  else if (!strcmp(key, "vrange")) *value = s->vrange;
  else if (!strcmp(key, "expire") && s->expire >= 1 && s->expire <= 30) *value = s->expire;
  else if (!strcmp(key, "pflaa_cs") && s->pflaa_cs <= 1) *value = s->pflaa_cs;
  else if (!strcmp(key, "stealth") && s->stealth <= 1) *value = s->stealth;
  else if (!strcmp(key, "no_track") && s->no_track <= 1) *value = s->no_track;
  else if (!strcmp(key, "id_method") && M1Identity_valid(s->identity)) *value = s->identity.method;
  else if (!strcmp(key, "aircraft_id") && M1Identity_valid(s->identity)) *value = s->identity.aircraft_id;
  else if (!strcmp(key, "ignore_id") && s->ignore_id <= 0xffffff) *value = s->ignore_id;
  else if (!strcmp(key, "follow_id") && s->follow_id <= 0xffffff) *value = s->follow_id;
  else if (!strcmp(key, "band") && s->band <= 10) *value = s->band;
  else if (!strcmp(key, "acft_type") && s->aircraft <= 15) *value = s->aircraft;
  else if (!strcmp(key, "alarm") && s->alarm <= 5) *value = s->alarm;
  else if (!strcmp(key, "pointer") && s->pointer <= 2) *value = s->pointer;
  else if (!strcmp(key, "units") && s->units <= 2) *value = s->units;
  else if (!strcmp(key, "zoom") && s->zoom <= 3) *value = s->zoom;
  else if (!strcmp(key, "rotate") && s->rotate <= 3) *value = s->rotate;
  else if (!strcmp(key, "orientation") && s->orientation <= 1) *value = s->orientation;
  else if (!strcmp(key, "adb") && s->adb <= 4) *value = s->adb;
  else if (!strcmp(key, "epdidpref") && s->idpref <= 3) *value = s->idpref;
  else if (!strcmp(key, "antighost") && s->antighost <= 4) *value = s->antighost;
  else if (!strcmp(key, "viewmode") && s->viewmode <= 7) *value = M1Settings_viewmode(s->viewmode);
  else if (!strcmp(key, "team") && s->team <= 0xffffff) *value = s->team;
  else return false;
  return true;
}

typedef void (*M1ConfigEmit)(const char *text, void *context);

static inline void M1Config_respond(const M1ConfigCommand &command,
                                    const M1ConfigRuntime &current,
                                    M1ConfigEmit emit, void *context)
{
  if (!emit || command.type == M1_CONFIG_OTHER) return;
  char reply[96];
  if (command.type == M1_CONFIG_INVALID || command.type == M1_CONFIG_WRITE ||
      command.type == M1_CONFIG_SAVE) {
    const char *body = command.type == M1_CONFIG_INVALID ? "PSRFS,ERR,INVALID" :
                       command.type == M1_CONFIG_WRITE ? "PSRFS,ERR,READ_ONLY" :
                                                       "PSRFC,ERR,READ_ONLY";
    if (M1Config_sentence(body, reply, sizeof(reply))) emit(reply, context);
    return;
  }
  if (command.type == M1_CONFIG_READ) {
    long value;
    if (M1Config_read(&current, command.key, &value)) {
      if (M1Config_value(command.key, value, true, reply, sizeof(reply)))
        emit(reply, context);
    } else if (M1Config_sentence("PSRFS,ERR,UNSUPPORTED", reply, sizeof(reply))) {
      emit(reply, context);
    }
    return;
  }
  if (command.type != M1_CONFIG_DUMP) return;
  const char *source = current.source == M1_SETTINGS_FILE ? "settings.txt" :
                       current.source == M1_SETTINGS_EEPROM ? "EEPROM" :
                       current.source == M1_SETTINGS_DEFAULTS ? "defaults" :
                       "unavailable";
  snprintf(reply, sizeof(reply), "Settings loaded from: %s\r\n", source);
  emit(reply, context);
  emit("config_d1090,1\r\n", context);
  if (current.writable) emit("config_transaction,1\r\n", context);
  emit("config_m1_nmea_g,1\r\n", context);
  emit("config_m1_nmea_t,1\r\n", context);
  static const char *const keys[] = {
    "protocol", "altprotocol", "flr_adsl", "tx_power", "volume", "rfc",
    "nmea_out", "nmea_out2", "nmea_g", "nmea_t", "nmea_s", "nmea2_g", "nmea2_t", "nmea2_s", "gn_to_gp", "gdl90", "d1090", "power_save", "hrange", "vrange", "expire", "pflaa_cs", "stealth", "no_track", "id_method", "aircraft_id", "ignore_id", "follow_id",
    "band", "acft_type", "alarm", "pointer", "units", "zoom", "rotate",
    "orientation", "adb", "epdidpref", "antighost", "viewmode", "team"
  };
  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
    long value;
    if (M1Config_read(&current, keys[i], &value) &&
        M1Config_value(keys[i], value, false, reply, sizeof(reply)))
      emit(reply, context);
  }
  if (!current.writable &&
      M1Config_sentence("PSRFS,ERR,READ_ONLY", reply, sizeof(reply)))
    emit(reply, context);
}

#endif
