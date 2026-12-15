#ifndef SOFTRF_M1_BUTTON_H
#define SOFTRF_M1_BUTTON_H

#include <stdint.h>

enum M1ButtonEvent {
  M1_BUTTON_NONE,
  M1_BUTTON_CLICK,
  M1_BUTTON_DOUBLE_CLICK,
  M1_BUTTON_LONG_PRESS
};

enum M1ButtonSecondaryAction {
  M1_BUTTON_SECONDARY_NONE,
  M1_BUTTON_SECONDARY_BACK,
  M1_BUTTON_SECONDARY_UNZOOM,
  M1_BUTTON_SECONDARY_BACKLIGHT
};

static inline bool M1Button_queue_append(uint32_t queue, uint8_t event,
                                         uint32_t *updated)
{
  if (!event || event > 15 || !updated) return false;
  unsigned shift = 0;
  while (shift < 32 && ((queue >> shift) & 0xfu)) shift += 4;
  if (shift == 32) return false;
  *updated = queue | ((uint32_t)event << shift);
  return true;
}

static inline M1ButtonSecondaryAction M1Button_secondary_action(
    bool radar, bool config, bool double_click)
{
  if (double_click)
    return radar ? M1_BUTTON_SECONDARY_UNZOOM :
           config ? M1_BUTTON_SECONDARY_NONE : M1_BUTTON_SECONDARY_BACKLIGHT;
  return M1_BUTTON_SECONDARY_BACK;
}

struct M1Button {
  bool sample = true;
  bool stable = true;
  bool pressed = false;
  bool click_pending = false;
  uint32_t changed_at = 0;
  uint32_t pressed_at = 0;
  uint32_t clicked_at = 0;

  M1ButtonEvent update(bool high, uint32_t now)
  {
    if (click_pending && now - clicked_at > 600) {
      click_pending = false;
      return M1_BUTTON_CLICK;
    }

    if (high != sample) {
      sample = high;
      changed_at = now;
    }

    if (sample != stable && now - changed_at >= 20) {
      stable = sample;
      if (!stable) {
        pressed = true;
        pressed_at = now;
      } else if (pressed) {
        pressed = false;
        if (now - pressed_at >= 2000) {
          click_pending = false;
          return M1_BUTTON_LONG_PRESS;
        }
        if (click_pending && now - clicked_at <= 600) {
          click_pending = false;
          return M1_BUTTON_DOUBLE_CLICK;
        }
        click_pending = true;
        clicked_at = now;
      }
    }

    return M1_BUTTON_NONE;
  }
};

#endif
