#include <cassert>
#include <cstdint>
#include <cstring>
#define SOCHELPER_H
#define EXCLUDE_EEPROM
#define ARDUINO_ARCH_NRF52
#define USE_BASICMAC
#define ENABLE_ADSL
#include "../src/driver/EEPROM.h"
#include "../src/driver/MultiRF.h"

static void test_settings_migration()
{
  eeprom_t settings = {};
  settings.field.version = SOFTRF_EEPROM_EARLIER_VERSION;
  settings.field.settings.rf_protocol = RF_PROTOCOL_FANET;
  settings.field.settings.alt_rf_protocol = RF_PROTOCOL_PAW;
  settings.field.settings.flr_adsl = 9;
  assert(EEPROM_migrate(&settings));
  assert(settings.field.version == SOFTRF_EEPROM_VERSION);
  assert(settings.field.settings.rf_protocol == RF_PROTOCOL_FANET);
  assert(settings.field.settings.alt_rf_protocol == RF_MULTI_DISABLED);
  assert(settings.field.settings.flr_adsl == 0);

  settings.field.version = SOFTRF_EEPROM_PREVIOUS_VERSION;
  settings.field.settings.alt_rf_protocol = RF_PROTOCOL_PAW;
  settings.field.settings.flr_adsl = 9;
  assert(EEPROM_migrate(&settings));
  assert(settings.field.settings.alt_rf_protocol == RF_PROTOCOL_PAW);
  assert(settings.field.settings.flr_adsl == 0);

  settings.field.version = 0x60;
  settings.field.settings.flr_adsl = 9;
  assert(!EEPROM_migrate(&settings));
  assert(settings.field.version == 0x60 && settings.field.settings.flr_adsl == 9);
}

static void test_combined_frame(uint8_t protocol)
{
  uint8_t expected[26];
  for (size_t i = 0; i < sizeof(expected); ++i) {
    expected[i] = static_cast<uint8_t>(i * 37 + 3);
  }
  size_t payload_size = protocol == RF_PROTOCOL_LEGACY ? 26 : 24;
  uint8_t frame[29] = {};
  frame[0] = protocol == RF_PROTOCOL_LEGACY ? 0x63 : 0xe4;
  frame[1] = protocol == RF_PROTOCOL_LEGACY ? 0xf5 : 0x96;
  frame[2] = expected[0] >> 7;
  for (size_t i = 0; i < payload_size; ++i) {
    frame[i + 3] = static_cast<uint8_t>((expected[i] << 1) |
        (i + 1 < payload_size ? expected[i + 1] >> 7 : 0));
  }
  size_t length = sizeof(frame);
  assert(MultiRF_decode_combined(frame, &length) == protocol);
  assert(length == payload_size);
  assert(std::memcmp(frame, expected, length) == 0);
}

static void test_combined_air_bits(uint8_t protocol)
{
  const uint8_t legacy_sync[] = {0x55, 0x99, 0xa5, 0xa9, 0x55, 0x66, 0x65, 0x96};
  const uint8_t adsl_sync[] = {0x55, 0x99, 0x95, 0xa6, 0x9a, 0x65, 0xa9, 0x6a};
  const uint8_t manchester[] = {
    0xaa, 0xa9, 0xa6, 0xa5, 0x9a, 0x99, 0x96, 0x95,
    0x6a, 0x69, 0x66, 0x65, 0x5a, 0x59, 0x56, 0x55
  };
  const uint8_t *sync = protocol == RF_PROTOCOL_LEGACY ? legacy_sync : adsl_sync;
  size_t payload_size = protocol == RF_PROTOCOL_LEGACY ? 26 : 24;
  uint8_t payload[26];
  uint8_t air[70] = {};
  std::memcpy(air, sync, sizeof(legacy_sync));
  for (size_t i = 0; i < payload_size; ++i) {
    payload[i] = static_cast<uint8_t>(i * 19 + 21);
    air[8 + 2 * i] = manchester[payload[i] >> 4];
    air[9 + 2 * i] = manchester[payload[i] & 15];
  }
  auto bit = [&](size_t index) {
    return (air[index / 8] >> (7 - index % 8)) & 1;
  };
  uint16_t common_sync = 0;
  for (size_t i = 2; i < 18; ++i) common_sync = (common_sync << 1) | bit(i);
  assert(common_sync == 0x5666);

  uint8_t decoded[29] = {};
  for (size_t i = 0; i < sizeof(decoded) * 8; ++i) {
    size_t index = 18 + i * 2;
    decoded[i / 8] |= static_cast<uint8_t>(bit(index + 1) << (7 - i % 8));
  }
  size_t length = sizeof(decoded);
  assert(MultiRF_decode_combined(decoded, &length) == protocol);
  assert(length == payload_size);
  assert(std::memcmp(decoded, payload, length) == 0);
}

int main()
{
  test_settings_migration();
  test_combined_frame(RF_PROTOCOL_LEGACY);
  test_combined_frame(RF_PROTOCOL_ADSL_860);
  test_combined_air_bits(RF_PROTOCOL_LEGACY);
  test_combined_air_bits(RF_PROTOCOL_ADSL_860);
  uint8_t bad_frame[29] = {};
  size_t bad_length = sizeof(bad_frame);
  assert(MultiRF_decode_combined(bad_frame, &bad_length) == RF_MULTI_DISABLED);
  bad_frame[0] = 0x63;
  bad_frame[1] = 0xf5;
  bad_length = 28;
  assert(MultiRF_decode_combined(bad_frame, &bad_length) == RF_MULTI_DISABLED);

  MultiRFTime time = MultiRF_time(100, 0);
  assert(time.second == 99 && time.slot == 1 && time.start == 825 && time.end == 1405);
  time = MultiRF_time(100, 404);
  assert(time.second == 99 && time.slot == 1);
  time = MultiRF_time(100, 405);
  assert(time.second == 100 && time.slot == 0 && time.start == 405 && time.end == 825);
  assert(MultiRF_tx_start(time, RF_PROTOCOL_LEGACY) == 430);
  assert(MultiRF_tx_start(time, RF_PROTOCOL_ADSL_860) == 480);
  time = MultiRF_time(100, 824);
  assert(time.slot == 0);
  time = MultiRF_time(100, 825);
  assert(time.slot == 1 && time.second == 100 && time.start == 825);
  assert(MultiRF_tx_start(time, RF_PROTOCOL_FANET) == 830);
  time = MultiRF_time(100, 999);
  assert(time.slot == 1);
  for (uint16_t phase = 0; phase < 1000; ++phase)
    assert(MultiRF_flr_time(100, phase) == MultiRF_time(100, phase).second);
  assert(MultiRF_valid(RF_PROTOCOL_FANET, RF_MULTI_DISABLED));
  assert(MultiRF_valid(RF_PROTOCOL_FANET, RF_PROTOCOL_PAW));
  assert(!MultiRF_valid(RF_PROTOCOL_FANET, RF_PROTOCOL_FANET));
  assert(!MultiRF_valid(RF_PROTOCOL_P3I, RF_PROTOCOL_FANET));

  const uint8_t rx_fanet_primary[8] = {
    RF_PROTOCOL_PAW, RF_PROTOCOL_FANET, RF_PROTOCOL_FANET, RF_PROTOCOL_FANET,
    RF_PROTOCOL_FANET, RF_PROTOCOL_PAW, RF_PROTOCOL_FANET, RF_PROTOCOL_FANET
  };
  const uint8_t tx[8] = {
    RF_PROTOCOL_PAW, RF_PROTOCOL_PAW, RF_PROTOCOL_PAW, RF_PROTOCOL_FANET,
    RF_PROTOCOL_PAW, RF_PROTOCOL_PAW, RF_PROTOCOL_FANET, RF_PROTOCOL_PAW
  };
  for (uint32_t t = 0; t < 8; ++t) {
    MultiRFSlot slot1 = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_PAW, t, 1);
    assert(slot1.receive == rx_fanet_primary[t]);
    assert(slot1.transmit == tx[t]);
    MultiRFSlot slot0 = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_PAW, t, 0);
    assert(slot0.receive == rx_fanet_primary[(t + 7) & 7]);
    assert(slot0.transmit == RF_MULTI_DISABLED);
  }
  assert(MultiRF_select(RF_PROTOCOL_PAW, RF_PROTOCOL_FANET, 2, 1).receive ==
         RF_PROTOCOL_PAW);

  MultiRFSlot a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_FANET, 3, 0);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_FANET, 3, 1);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_FANET);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_FANET, 4, 1);
  assert(a.receive == RF_PROTOCOL_FANET && a.transmit == RF_PROTOCOL_FANET);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_LEGACY, 3, 0);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_LEGACY, 3, 1);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_FANET);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_OGNTP, 3, 0);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_OGNTP, 3, 1);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_OGNTP);
  a = MultiRF_select(RF_PROTOCOL_OGNTP, RF_PROTOCOL_ADSL_860, 3, 0);
  assert(a.receive == RF_PROTOCOL_OGNTP && a.transmit == RF_PROTOCOL_ADSL_860);
  a = MultiRF_select(RF_PROTOCOL_OGNTP, RF_PROTOCOL_ADSL_860, 4, 0);
  assert(a.receive == RF_PROTOCOL_OGNTP && a.transmit == RF_PROTOCOL_OGNTP);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_ADSL_860, 3, 0);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_ADSL_860);
  a = MultiRF_select(RF_PROTOCOL_ADSL_860, RF_PROTOCOL_LEGACY, 4, 0);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_ADSL_860);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_ADSL_860, 3, 1);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_LEGACY);

  a = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_PAW, 2, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_PAW, 3, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_ADSL_860);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_PAW, 3, 1, true);
  assert(a.receive == RF_PROTOCOL_FANET && a.transmit == RF_PROTOCOL_FANET);

  a = MultiRF_select(RF_PROTOCOL_FANET, RF_MULTI_DISABLED, 2, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_MULTI_DISABLED, 3, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_ADSL_860);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_MULTI_DISABLED, 3, 1, true);
  assert(a.receive == RF_PROTOCOL_FANET && a.transmit == RF_PROTOCOL_FANET);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_MULTI_DISABLED, 3, 0);
  assert(a.receive == RF_PROTOCOL_FANET && a.transmit == RF_PROTOCOL_FANET);

  a = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_OGNTP, 2, 0, true);
  assert(a.receive == RF_PROTOCOL_OGNTP && a.transmit == RF_PROTOCOL_OGNTP);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_OGNTP, 3, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_ADSL_860);
  a = MultiRF_select(RF_PROTOCOL_ADSL_860, RF_PROTOCOL_FANET, 3, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_FANET, RF_PROTOCOL_ADSL_860, 3, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_OGNTP, 3, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_ADSL_860);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_OGNTP, 3, 1, true);
  assert(a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_OGNTP, 7, 1, true);
  assert(a.transmit == RF_PROTOCOL_OGNTP);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_OGNTP, 7, 0, true);
  assert(a.receive == RF_PROTOCOL_FLR_ADSL && a.transmit == RF_PROTOCOL_LEGACY);
}
