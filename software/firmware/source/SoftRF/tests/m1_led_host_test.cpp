#include <cassert>
#include "../src/platform/M1LED.h"

int main()
{
  M1LEDLevels levels = M1LED_levels(true, true, true, 0);
  assert(levels.power && !levels.gps);
  levels = M1LED_levels(true, false, false, 0);
  assert(!levels.power && !levels.gps);
  levels = M1LED_levels(true, false, false, 0x80);
  assert(!levels.power && levels.gps);
  levels = M1LED_levels(false, true, true, 0);
  assert(!levels.power && !levels.gps);
  levels = M1LED_levels(false, false, true, 0x200);
  assert(levels.power && !levels.gps);
}
