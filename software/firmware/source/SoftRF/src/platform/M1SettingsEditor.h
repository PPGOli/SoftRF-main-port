#ifndef SOFTRF_M1_SETTINGS_EDITOR_H
#define SOFTRF_M1_SETTINGS_EDITOR_H

#include "M1Settings.h"

enum M1EditorPage {
  M1_EDIT_DECISION, M1_EDIT_AIRCRAFT, M1_EDIT_PROTOCOL, M1_EDIT_ALTERNATE,
  M1_EDIT_BAND, M1_EDIT_ALARM, M1_EDIT_UNITS, M1_EDIT_ORIENTATION,
  M1_EDIT_ID_METHOD, M1_EDIT_ID_1, M1_EDIT_ID_2, M1_EDIT_ID_3,
  M1_EDIT_ID_4, M1_EDIT_ID_5, M1_EDIT_ID_6, M1_EDIT_PAGE_COUNT
};

enum M1EditorDecision { M1_EDIT_CANCEL, M1_EDIT_REVIEW, M1_EDIT_SAVE };

struct M1EditorOption {
  uint8_t value;
  const char *label;
};

struct M1SettingsEditor {
  M1SettingsEffective original;
  M1SettingsEffective edited;
  M1EditorPage page;
  M1EditorDecision decision;
};

static inline void M1Editor_begin(M1SettingsEditor *editor,
                                  const M1SettingsEffective &effective)
{
  editor->original = effective;
  editor->edited = effective;
  editor->page = M1_EDIT_AIRCRAFT;
  editor->decision = M1_EDIT_CANCEL;
}

static inline const M1EditorOption *M1Editor_options(M1EditorPage page, size_t *count)
{
  static const M1EditorOption decisions[] = {{0,"CANCEL"}, {1,"REVIEW"}, {2,"SAVE"}};
  static const M1EditorOption aircraft[] = {
    {1,"GLIDER"}, {2,"TOWPLANE"}, {3,"HELICOPTER"}, {8,"POWERED"},
    {6,"HANGGLIDER"}, {7,"PARAGLIDER"}, {5,"DROPPLANE"}, {4,"PARACHUTE"},
    {11,"BALLOON"}, {13,"UAV"}, {15,"STATIC"}
  };
  static const M1EditorOption protocols[] = {
    {RF_PROTOCOL_LEGACY,"FLRV7"}, {RF_PROTOCOL_ADSL_860,"ADSL"},
    {RF_PROTOCOL_OGNTP,"OGNTP"}, {RF_PROTOCOL_PAW,"PAW"},
    {RF_PROTOCOL_FANET,"FANET"}, {RF_MULTI_DISABLED,"NONE"}
  };
  static const M1EditorOption bands[] = {
    {1,"EU"}, {2,"US"}, {3,"AU"}, {4,"NZ"}, {5,"RU"},
    {6,"CN"}, {8,"IN"}, {9,"IL"}, {10,"KR"}
  };
  static const M1EditorOption alarms[] = {
    {3,"LATEST"}, {2,"VECTOR"}, {1,"DISTANCE"}, {4,"PG HILL"},
    {5,"NO PG"}, {0,"NONE"}
  };
  static const M1EditorOption units[] = {{0,"METRIC"}, {1,"IMPERIAL"}, {2,"MIXED"}};
  static const M1EditorOption directions[] = {{0,"TRACK UP"}, {1,"NORTH UP"}};
  static const M1EditorOption methods[] = {
    {5,"FANET"}, {2,"DEVICE"}, {1,"ICAO"}, {3,"ANONYMOUS"},
    {0,"RANDOM"}, {7,"OVERRIDE"}
  };
#define M1_EDITOR_OPTIONS(array) do { *count = sizeof(array) / sizeof(array[0]); return array; } while (0)
  switch (page) {
    case M1_EDIT_DECISION: M1_EDITOR_OPTIONS(decisions);
    case M1_EDIT_AIRCRAFT: M1_EDITOR_OPTIONS(aircraft);
    case M1_EDIT_PROTOCOL:
      *count = sizeof(protocols) / sizeof(protocols[0]) - 1;
      return protocols;
    case M1_EDIT_ALTERNATE: M1_EDITOR_OPTIONS(protocols);
    case M1_EDIT_BAND: M1_EDITOR_OPTIONS(bands);
    case M1_EDIT_ALARM: M1_EDITOR_OPTIONS(alarms);
    case M1_EDIT_UNITS: M1_EDITOR_OPTIONS(units);
    case M1_EDIT_ORIENTATION: M1_EDITOR_OPTIONS(directions);
    case M1_EDIT_ID_METHOD: M1_EDITOR_OPTIONS(methods);
    default: *count = 0; return NULL;
  }
#undef M1_EDITOR_OPTIONS
}

static inline uint8_t M1Editor_value(const M1SettingsEditor &editor)
{
  switch (editor.page) {
    case M1_EDIT_DECISION: return editor.decision;
    case M1_EDIT_AIRCRAFT: return editor.edited.aircraft;
    case M1_EDIT_PROTOCOL: return editor.edited.protocol;
    case M1_EDIT_ALTERNATE: return editor.edited.alternate;
    case M1_EDIT_BAND: return editor.edited.band;
    case M1_EDIT_ALARM: return editor.edited.alarm;
    case M1_EDIT_UNITS: return editor.edited.units;
    case M1_EDIT_ORIENTATION: return editor.edited.orientation;
    case M1_EDIT_ID_METHOD: return editor.edited.identity.method;
    default:
      if (editor.page >= M1_EDIT_ID_1 && editor.page <= M1_EDIT_ID_6)
        return (editor.edited.identity.aircraft_id >>
                (4 * (M1_EDIT_ID_6 - editor.page))) & 0x0f;
      return 0;
  }
}

static inline void M1Editor_set(M1SettingsEditor *editor, uint8_t value)
{
  switch (editor->page) {
    case M1_EDIT_DECISION: editor->decision = (M1EditorDecision)value; break;
    case M1_EDIT_AIRCRAFT: editor->edited.aircraft = value; break;
    case M1_EDIT_PROTOCOL: editor->edited.protocol = value; break;
    case M1_EDIT_ALTERNATE: editor->edited.alternate = value; break;
    case M1_EDIT_BAND: editor->edited.band = value; break;
    case M1_EDIT_ALARM: editor->edited.alarm = value; break;
    case M1_EDIT_UNITS: editor->edited.units = value; break;
    case M1_EDIT_ORIENTATION: editor->edited.orientation = value; break;
    case M1_EDIT_ID_METHOD: editor->edited.identity.method = value; break;
    default:
      if (editor->page >= M1_EDIT_ID_1 && editor->page <= M1_EDIT_ID_6) {
        unsigned shift = 4 * (M1_EDIT_ID_6 - editor->page);
        editor->edited.identity.aircraft_id =
            (editor->edited.identity.aircraft_id & ~(0x0fu << shift)) |
            ((uint32_t)(value & 0x0f) << shift);
      }
      break;
  }
}

static inline void M1Editor_change(M1SettingsEditor *editor, bool forward)
{
  uint8_t current = M1Editor_value(*editor);
  size_t count;
  const M1EditorOption *options = M1Editor_options(editor->page, &count);
  if (!options) {
    M1Editor_set(editor, (current + (forward ? 1 : 15)) & 0x0f);
    return;
  }
  size_t i = 0;
  while (i < count && options[i].value != current) ++i;
  i = i == count ? 0 : (i + (forward ? 1 : count - 1)) % count;
  M1Editor_set(editor, options[i].value);
}

static inline const char *M1Editor_label(const M1SettingsEditor &editor)
{
  size_t count;
  const M1EditorOption *options = M1Editor_options(editor.page, &count);
  for (size_t i = 0; i < count; ++i)
    if (options[i].value == M1Editor_value(editor)) return options[i].label;
  return "?";
}

static inline void M1Editor_next_page(M1SettingsEditor *editor)
{
  editor->page = (M1EditorPage)((editor->page + 1) % M1_EDIT_PAGE_COUNT);
}

static inline bool M1Editor_changes(const M1SettingsEditor &editor,
                                    M1SettingsValues *changes)
{
  if (!changes || !M1Settings_runtime_valid(editor.edited)) return false;
  memset(changes, 0, sizeof(*changes));
  const M1SettingKey keys[] = {
    M1_AIRCRAFT, M1_PROTOCOL, M1_ALTPROTOCOL, M1_BAND, M1_ALARM,
    M1_UNITS, M1_ORIENTATION, M1_ID_METHOD, M1_AIRCRAFT_ID
  };
  long before_protocol, before_alternate, after_protocol, after_alternate;
  if (!M1Settings_protocol_to_file(editor.original.protocol, false, &before_protocol) ||
      !M1Settings_protocol_to_file(editor.original.alternate, true, &before_alternate) ||
      !M1Settings_protocol_to_file(editor.edited.protocol, false, &after_protocol) ||
      !M1Settings_protocol_to_file(editor.edited.alternate, true, &after_alternate))
    return false;
  const long before[] = {
    editor.original.aircraft, before_protocol, before_alternate, editor.original.band,
    editor.original.alarm, editor.original.units, editor.original.orientation,
    editor.original.identity.method, (long)editor.original.identity.aircraft_id
  };
  const long after[] = {
    editor.edited.aircraft, after_protocol, after_alternate, editor.edited.band,
    editor.edited.alarm, editor.edited.units, editor.edited.orientation,
    editor.edited.identity.method, (long)editor.edited.identity.aircraft_id
  };
  for (size_t i = 0; i < sizeof(keys) / sizeof(keys[0]); ++i) {
    if (before[i] != after[i]) {
      M1Settings_mark(changes, keys[i]);
      changes->values[keys[i]] = after[i];
    }
  }
  return true;
}

#endif
