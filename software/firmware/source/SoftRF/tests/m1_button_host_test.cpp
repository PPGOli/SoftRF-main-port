#include <cassert>
#include <cstdint>
#include "../src/platform/M1Button.h"

int main()
{
  uint32_t events = 0;
  assert(M1Button_queue_append(events, 1, &events));
  assert(M1Button_queue_append(events, 2, &events));
  assert(M1Button_queue_append(events, 3, &events));
  assert(events == 0x321);
  for (int i = 0; i < 5; ++i)
    assert(M1Button_queue_append(events, 1, &events));
  assert(!M1Button_queue_append(events, 1, &events));
  assert(!M1Button_queue_append(0, 0, &events));

  assert(M1Button_secondary_action(false, true, false) == M1_BUTTON_SECONDARY_BACK);
  assert(M1Button_secondary_action(false, true, true) == M1_BUTTON_SECONDARY_NONE);
  assert(M1Button_secondary_action(true, false, false) == M1_BUTTON_SECONDARY_BACK);
  assert(M1Button_secondary_action(true, false, true) == M1_BUTTON_SECONDARY_UNZOOM);
  assert(M1Button_secondary_action(false, false, false) == M1_BUTTON_SECONDARY_BACK);
  assert(M1Button_secondary_action(false, false, true) == M1_BUTTON_SECONDARY_BACKLIGHT);
  M1Button b;
  assert(b.update(false, 10) == M1_BUTTON_NONE);
  assert(b.update(false, 30) == M1_BUTTON_NONE);
  assert(b.update(true, 100) == M1_BUTTON_NONE);
  assert(b.update(true, 120) == M1_BUTTON_NONE);
  assert(b.update(true, 720) == M1_BUTTON_NONE);
  assert(b.update(true, 721) == M1_BUTTON_CLICK);

  assert(b.update(false, 1000) == M1_BUTTON_NONE);
  assert(b.update(false, 1020) == M1_BUTTON_NONE);
  assert(b.update(true, 1100) == M1_BUTTON_NONE);
  assert(b.update(true, 1120) == M1_BUTTON_NONE);
  assert(b.update(false, 1200) == M1_BUTTON_NONE);
  assert(b.update(false, 1220) == M1_BUTTON_NONE);
  assert(b.update(true, 1300) == M1_BUTTON_NONE);
  assert(b.update(true, 1320) == M1_BUTTON_DOUBLE_CLICK);

  assert(b.update(false, 2000) == M1_BUTTON_NONE);
  assert(b.update(false, 2020) == M1_BUTTON_NONE);
  assert(b.update(true, 4020) == M1_BUTTON_NONE);
  assert(b.update(true, 4040) == M1_BUTTON_LONG_PRESS);
  assert(b.update(true, 4700) == M1_BUTTON_NONE);

  assert(b.update(false, 5000) == M1_BUTTON_NONE);
  assert(b.update(true, 5010) == M1_BUTTON_NONE);
  assert(b.update(true, 5700) == M1_BUTTON_NONE);

  M1Button held_second;
  assert(held_second.update(false, 10) == M1_BUTTON_NONE);
  assert(held_second.update(false, 30) == M1_BUTTON_NONE);
  assert(held_second.update(true, 100) == M1_BUTTON_NONE);
  assert(held_second.update(true, 120) == M1_BUTTON_NONE);
  assert(held_second.update(false, 600) == M1_BUTTON_NONE);
  assert(held_second.update(false, 620) == M1_BUTTON_NONE);
  assert(held_second.update(false, 721) == M1_BUTTON_CLICK);
  assert(held_second.update(true, 1000) == M1_BUTTON_NONE);
  assert(held_second.update(true, 1020) == M1_BUTTON_NONE);
  assert(held_second.update(true, 1621) == M1_BUTTON_CLICK);
}
