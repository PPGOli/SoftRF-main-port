#ifndef SOFTRF_M1_SETTINGS_REWRITE_H
#define SOFTRF_M1_SETTINGS_REWRITE_H

#include "M1Settings.h"

typedef bool (*M1SettingsWriteBytes)(void *, const char *, size_t);

static inline bool M1Settings_rewrite(M1SettingsReadByte read, void *input,
                                      M1SettingsWriteBytes write, void *output,
                                      const M1SettingsValues &changes)
{
  if (!read || !write) return false;
  M1SettingsValues seen = {};
  char line[256], updated[256];
  size_t used = 0, total = 0;
  bool terminated = true;
  for (;;) {
    int c = read(input);
    if (c < -1 || c > 255 || c == 0) return false;
    if (c >= 0 && ++total > 65536) return false;
    if (c != -1 && c != '\n') {
      if (used + 1 >= sizeof(line)) return false;
      line[used++] = (char)c;
      terminated = false;
      continue;
    }
    if (used || c == '\n') {
      line[used] = '\0';
      M1SettingKey key;
      long value;
      const char *text = line;
      if (M1Settings_parse_line(line, &key, &value) == M1_SETTING_KNOWN &&
          M1Settings_has(&changes, key)) {
        if (M1Settings_has(&seen, key) ||
            !M1Settings_update_line(line, key, changes.values[key],
                                    updated, sizeof(updated))) return false;
        M1Settings_mark(&seen, key);
        text = updated;
      }
      if (!write(output, text, strlen(text))) return false;
      if (c == '\n' && !write(output, "\n", 1)) return false;
      terminated = c == '\n';
      used = 0;
    }
    if (c == -1) break;
  }
  for (unsigned i = 0; i < M1_KEY_COUNT; ++i) {
    M1SettingKey key = (M1SettingKey)i;
    if (!M1Settings_has(&changes, key) || M1Settings_has(&seen, key)) continue;
    const M1SettingDescriptor &desc = M1_SETTING_DESCRIPTORS[i];
    long value = changes.values[i];
    if (value < desc.minimum || value > desc.maximum) return false;
    if (!terminated && !write(output, "\n", 1)) return false;
    int n = desc.base == 16 ?
        snprintf(line, sizeof(line), "%s,%lX\n", desc.name, (unsigned long)value) :
        snprintf(line, sizeof(line), "%s,%ld\n", desc.name, value);
    if (n < 0 || (size_t)n >= sizeof(line) ||
        !write(output, line, (size_t)n)) return false;
    terminated = true;
  }
  return true;
}

#endif
