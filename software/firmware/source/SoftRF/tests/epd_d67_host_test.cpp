#include <cassert>
#include <cstdint>
#include <vector>
#include "../src/platform/M1PageRefresh.h"

#define _GxEPD2_EPD_H_
#define HIGH 1

namespace GxEPD2 {
enum Panel { GDEH0154D67 };
}

static std::vector<uint8_t> commands;
static std::vector<uint8_t> update_modes;
static uint8_t last_command;
static size_t transferred_bytes;
static bool transferred_only_white = true;

static void delay(unsigned long) {}

class GxEPD2_EPD {
public:
  GxEPD2_EPD(int8_t, int8_t, int8_t rst, int8_t, int8_t, uint32_t,
              uint16_t, uint16_t, GxEPD2::Panel, bool, bool, bool)
      : _rst(rst) {}

protected:
  int8_t _rst;
  bool _initial_write = true, _initial_refresh = true;
  bool _power_is_on = false, _using_partial_mode = false, _hibernating = false;
  bool _init_display_done = false, _timeout_expired = false;
  void _reset() { _hibernating = false; }
  void _waitWhileBusy(const char *, uint16_t) {}
  void _writeCommand(uint8_t command) {
    last_command = command;
    commands.push_back(command);
  }
  void _writeData(uint8_t value) {
    if (last_command == 0x22) update_modes.push_back(value);
  }
  void _startTransfer() {}
  void _transfer(uint8_t value) {
    ++transferred_bytes;
    transferred_only_white &= value == 0xff;
  }
  void _endTransfer() {}
};

#include "../../libraries/GxEPD2/src/epd/GxEPD2_154_D67.cpp"

static bool has_command(uint8_t command)
{
  for (uint8_t item : commands) if (item == command) return true;
  return false;
}

int main()
{
  M1PageRefresh page;
  assert(!page.waiting(100));
  page.cleared(100);
  assert(page.waiting(599));
  assert(!page.waiting(600));
  assert(!page.waiting(601));
  page.cleared(0xffffff00u);
  assert(page.waiting(243));
  assert(!page.waiting(244));
  page.cleared(100);
  page.cleared(243);
  assert(page.waiting(742));
  assert(!page.waiting(743));

  GxEPD2_154_D67 display(1, 2, 3, 4);
  display.clearScreen();
  assert(has_command(0x26) && has_command(0x24));
  assert(!update_modes.empty() && update_modes.back() == 0xf7);

  uint8_t pixel[] = {0x80};
  commands.clear();
  display.writeImageAgain(pixel, 0, 0, 8, 1);
  assert(has_command(0x26) && has_command(0x24));

  commands.clear();
  display.writeImagePartAgain(pixel, 0, 0, 8, 1, 0, 0, 8, 1);
  assert(has_command(0x26) && has_command(0x24));

  display.refresh(true);
  assert(update_modes.back() == 0xfc);

  uint8_t white[GxEPD2_154_D67::WIDTH * GxEPD2_154_D67::HEIGHT / 8];
  for (auto &byte : white) byte = 0xff;
  commands.clear();
  update_modes.clear();
  transferred_bytes = 0;
  transferred_only_white = true;
  display.writeImage(white, 0, 0, GxEPD2_154_D67::WIDTH, GxEPD2_154_D67::HEIGHT);
  display.refresh(true);
  display.writeImageAgain(white, 0, 0, GxEPD2_154_D67::WIDTH, GxEPD2_154_D67::HEIGHT);
  assert(update_modes.size() == 1 && update_modes[0] == 0xfc);
  assert(has_command(0x24) && has_command(0x26));
  assert(transferred_bytes == 3 * sizeof(white) && transferred_only_white);

  display.hibernate();
  commands.clear();
  display.writeImage(pixel, 0, 0, 8, 1);
  assert(has_command(0x12) && has_command(0x24));
}
