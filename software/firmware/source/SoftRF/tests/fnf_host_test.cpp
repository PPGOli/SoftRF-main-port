#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

#define SOFTRF_ENABLE_FNF
#define SOCHELPER_H
#define EEPROMHELPER_H
#define RFHELPER_H
#define TRAFFICHELPER_H
#define WIND_H
#define NMEAHELPER_H
#define MAX_PKT_SIZE 128
#define FANET_HEADER_SIZE 4
#define F(x) x

using byte = uint8_t;
enum { NMEA_OFF, NMEA_UART, NMEA_USB, NMEA_BLUETOOTH };
enum { RF_PROTOCOL_FANET = 5, RF_TX_POWER_OFF = 2 };

struct Aircraft {
  uint32_t addr = 0x123456;
  uint8_t aircraft_type = 0;
  char callsign[16] = {};
} ThisAircraft;

struct Settings {
  uint8_t rf_protocol = RF_PROTOCOL_FANET;
  uint8_t txpower = 0;
} test_settings, *settings = &test_settings;

static int radio;
static int *rf_chip = &radio;
static unsigned long clock_ms;
static std::vector<std::string> replies;
static uint8_t output_dest;
static uint8_t alternate_protocol = 0xff;
static uint8_t wind_airmode;

bool RF_protocol_enabled(uint8_t protocol)
{
  return settings->rf_protocol == protocol || alternate_protocol == protocol;
}
unsigned long millis() { return clock_ms; }
void NMEA_Out(uint8_t dest, byte *buf, size_t size, bool newline)
{
  output_dest = dest;
  replies.emplace_back(reinterpret_cast<char *>(buf), size);
  assert(newline);
}
void Wind_set_airmode(uint8_t mode) { wind_airmode = mode; }
uint8_t fanet_aircraft_type_encode(uint8_t type) { return type; }
uint8_t fanet_aircraft_type_decode(uint8_t type) { return type; }
struct SerialStub { void println(const char *) {} } Serial;

#include "../src/protocol/data/FNF.cpp"

static void reset_test()
{
  fnf_dest = NMEA_OFF;
  tx_frame_len = 0;
  ack_frame_pending = false;
  current_tx_slot = FNF_TX_NONE;
  pending_ack_frame_len = 0;
  waiting_for_ack = false;
  clock_ms = 100;
  fnf_airmode = 0;
  wind_airmode = 0;
  replies.clear();
  test_settings.rf_protocol = RF_PROTOCOL_FANET;
  test_settings.txpower = 0;
  alternate_protocol = 0xff;
  rf_chip = &radio;
}

static bool command(const char *text, uint8_t source = NMEA_BLUETOOTH)
{
  std::vector<char> line(text, text + std::strlen(text));
  return FNF_process_command(line.data(), line.size(), source);
}

static void test_commands_and_queue()
{
  reset_test();
  assert(command("#SYC VER?\r\n"));
  assert(replies.back() == "#SYC VER=v008.1");
  assert(output_dest == NMEA_BLUETOOTH);
  assert(FNF_is_destination(NMEA_BLUETOOTH));
  assert(!FNF_is_destination(NMEA_USB));

  assert(!command("#FNT 3,BB,2345,1,1,2,48"));
  assert(replies.back() == "#FNR ERR,23,Length mismatch");
  assert(!command("#FNT 3,BB,2345,1,1,2,48XZ"));
  assert(replies.back() == "#FNR ERR,22,Bad payload hex");
  assert(command("#FNT 3,BB,2345,1,1,2,4869"));
  assert(replies.back() == "#FNR OK");
  assert(!command("#FNT 3,0,0,0,0,0,"));
  assert(replies.back() == "#FNR ERR,24,TX busy");

  uint8_t frame[MAX_PKT_SIZE];
  const uint8_t expected[] = {0xC3, 0x12, 0x56, 0x34, 0x60,
                              0xBB, 0x45, 0x23, 0x48, 0x69};
  assert(FNF_load_pending(frame, sizeof(frame)) == sizeof(expected));
  assert(std::memcmp(frame, expected, sizeof(expected)) == 0);
  assert(!waiting_for_ack);
  FNF_tx_sent();
  assert(waiting_for_ack);

  const uint8_t ack[] = {0x80, 0xBB, 0x45, 0x23, 0x20, 0x12, 0x56, 0x34};
  assert(!FNF_process_frame(ack, sizeof(ack)));
  assert(replies.back() == "#FNR ACK,BB,2345");
  assert(!waiting_for_ack);

  test_settings.txpower = RF_TX_POWER_OFF;
  assert(!command("#FNT 3,0,0,0,0,0,"));
  assert(replies.back() == "#FNR ERR,25,FANET TX unavailable");
}

static void test_retry_timeout()
{
  reset_test();
  assert(command("#FNT 3,BB,2345,0,1,1,AB"));
  uint8_t frame[MAX_PKT_SIZE];
  assert(FNF_load_pending(frame, sizeof(frame)) == 9);
  FNF_tx_sent();
  clock_ms += 5999;
  FNF_loop();
  assert(FNF_load_pending(frame, sizeof(frame)) == 0);
  clock_ms++;
  FNF_loop();
  assert(FNF_load_pending(frame, sizeof(frame)) == 9);
  FNF_tx_sent();
  clock_ms += 6000;
  FNF_loop();
  assert(FNF_load_pending(frame, sizeof(frame)) == 9);
  FNF_tx_sent();
  clock_ms += 6000;
  FNF_loop();
  assert(replies.back() == "#FNR NACK,BB,2345");
  assert(!waiting_for_ack);
}

static void test_airmode_validation()
{
  reset_test();
  assert(command("#SYC AIRMODE=1"));
  assert(replies.back() == "#SYC OK");
  assert(fnf_airmode == 1 && wind_airmode == 1);
  assert(command("#SYC AIRMODE=2"));
  assert(replies.back() == "#FNR ERR,22,Bad airmode");
  assert(fnf_airmode == 1 && wind_airmode == 1);
  assert(command("#SYC AIRMODE=garbage"));
  assert(replies.back() == "#FNR ERR,22,Bad airmode");
  assert(fnf_airmode == 1 && wind_airmode == 1);
  assert(command("#SYC AIRMODE=999999999999999999999999999999999999999"));
  assert(replies.back() == "#FNR ERR,22,Bad airmode");
  assert(fnf_airmode == 1 && wind_airmode == 1);
  assert(command("#SYC AIRMODE=0"));
  assert(replies.back() == "#SYC OK");
  assert(fnf_airmode == 0 && wind_airmode == 0);
}

static void test_alternate_fanet()
{
  reset_test();
  test_settings.rf_protocol = 0;
  assert(!command("#FNT 3,0,0,0,0,1,AB"));
  assert(replies.back() == "#FNR ERR,25,FANET TX unavailable");
  alternate_protocol = RF_PROTOCOL_FANET;
  assert(command("#FNT 3,0,0,0,0,1,AB"));
  assert(replies.back() == "#FNR OK");
}

static void test_forwarding()
{
  reset_test();
  assert(command("#SYC VER?"));
  const uint8_t tracking[] = {1, 0xAB, 0x34, 0x12, 0x01, 0x02};
  assert(FNF_process_frame(tracking, sizeof(tracking)));
  assert(replies.back() == "#FNF AB,1234,1,0,1,2,0102");

  const uint8_t own[] = {1, 0x12, 0x56, 0x34, 0x00};
  assert(!FNF_process_frame(own, sizeof(own)));
  const uint8_t short_ext[] = {0x83, 0xAB, 0x34, 0x12, 0x20, 0x12};
  assert(!FNF_process_frame(short_ext, sizeof(short_ext)));
  const uint8_t other_dest[] = {0x83, 0xAB, 0x34, 0x12, 0x20,
                                0x12, 0x56, 0x35, 0xAB};
  assert(!FNF_process_frame(other_dest, sizeof(other_dest)));
  const uint8_t addressed[] = {0x83, 0xAB, 0x34, 0x12, 0x60,
                               0x12, 0x56, 0x34, 0xAB};
  assert(FNF_process_frame(addressed, sizeof(addressed)));
  assert(replies.back() == "#FNF AB,1234,0,0,3,1,AB");
  uint8_t ack[8];
  const uint8_t expected[] = {0x80, 0x12, 0x56, 0x34,
                              0x20, 0xAB, 0x34, 0x12};
  assert(FNF_load_pending(ack, sizeof(ack)) == sizeof(expected));
  assert(std::memcmp(ack, expected, sizeof(expected)) == 0);
}

static void test_input_streams()
{
  reset_test();
  const char *bt = "#SYC VER?\r\n";
  const char *usb = "#SYC RFMODE?\n";
  size_t bt_len = std::strlen(bt);
  size_t usb_len = std::strlen(usb);
  for (size_t i = 0; i < bt_len || i < usb_len; ++i) {
    if (i < bt_len) assert(FNF_process_byte(bt[i], NMEA_BLUETOOTH));
    if (i < usb_len) assert(FNF_process_byte(usb[i], NMEA_USB));
  }
  assert(replies.size() == 2);
  assert(replies[0] == "#SYC VER=v008.1");
  assert(replies[1] == "#SYC RFMODE=15");
  assert(output_dest == NMEA_BLUETOOTH);
  assert(!FNF_process_byte('$', NMEA_BLUETOOTH));
  assert(!FNF_process_byte('#', NMEA_OFF));

  std::string long_command = "#" + std::string(FNF_LINE_SIZE, 'A') + "\n";
  for (char c : long_command) assert(FNF_process_byte(c, NMEA_USB));
  assert(replies.back() == "#FNR ERR,21,Command too long");
  assert(output_dest == NMEA_USB);
}

int main()
{
  test_commands_and_queue();
  test_alternate_fanet();
  test_retry_timeout();
  test_airmode_validation();
  test_forwarding();
  test_input_streams();
}
