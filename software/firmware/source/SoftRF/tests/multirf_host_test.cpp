#include <cassert>
#include "../src/driver/MultiRF.h"

int main()
{
  MultiRFTime time = MultiRF_time(100, 0);
  assert(time.second == 99 && time.slot == 1 && time.end == 1380);
  time = MultiRF_time(100, 379);
  assert(time.second == 99 && time.slot == 1);
  time = MultiRF_time(100, 380);
  assert(time.second == 100 && time.slot == 0 && time.start == 380);
  time = MultiRF_time(100, 799);
  assert(time.slot == 0);
  time = MultiRF_time(100, 800);
  assert(time.slot == 1 && time.second == 100);
  time = MultiRF_time(100, 999);
  assert(time.slot == 1);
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
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_OGNTP, 3, 0);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_LEGACY);
  a = MultiRF_select(RF_PROTOCOL_LEGACY, RF_PROTOCOL_OGNTP, 3, 1);
  assert(a.receive == RF_PROTOCOL_LEGACY && a.transmit == RF_PROTOCOL_OGNTP);
  a = MultiRF_select(RF_PROTOCOL_OGNTP, RF_PROTOCOL_ADSL_860, 3, 0);
  assert(a.receive == RF_PROTOCOL_OGNTP && a.transmit == RF_PROTOCOL_ADSL_860);
  a = MultiRF_select(RF_PROTOCOL_OGNTP, RF_PROTOCOL_ADSL_860, 4, 0);
  assert(a.receive == RF_PROTOCOL_OGNTP && a.transmit == RF_PROTOCOL_OGNTP);
}
