#include <cassert>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <protocol.h>

#define RFHELPER_H
#define SOFTRF_M1_RADIO_FRAME_H
#define BATTERYHELPER_H
#define EEPROMHELPER_H
#define PLATFORM_NRF52_H
#define SOFTRF_ENABLE_PAW
#define SOFTRF_M1_RADIOLIB
#define F(value) value

enum { RF_IC_SX1262, RF_TX_POWER_FULL = 0, POWER_SAVE_NORECEIVE = 4 };
enum { RADIOLIB_ERR_NONE = 0, RADIOLIB_ERR_CRC_MISMATCH = -1,
       RADIOLIB_SHAPING_0_5 = 5, SOC_GPIO_PIN_M1_DIO1 = 20 };

struct FakeSerial {
  template <typename T> void print(T) {}
  template <typename T> void println(T) {}
} Serial;
struct FakeSPI { void end() {} } SPI;
struct FakeSoC { void SPI_begin() {} } fake_soc, *SoC = &fake_soc;
struct { int nss, rst, busy; } lmic_pins;
struct { uint8_t band, rf_protocol, txpower, power_save; } fake_settings,
    *settings = &fake_settings;
struct FakeFreqPlan {
  uint8_t Bandwidth = RF_RX_BANDWIDTH_SS_125KHZ;
  int8_t MaxTxPower = 20;
  uint32_t getChanFrequency(uint8_t channel) { return 868200000UL + channel * 200000UL; }
  void setPlan(uint8_t, uint8_t) {}
} RF_FreqPlan;

unsigned long fake_time = 100;
unsigned long millis() { return fake_time; }
uint8_t TxBuffer[128], RxBuffer[128];
size_t RF_tx_size, RF_last_rx_len;
uint8_t RF_last_rx_protocol;
int16_t RF_last_rssi;
uint32_t rx_packets_counter;

struct Module {
  Module(int, int, int, int, FakeSPI &) {}
};

struct SX1262 {
  explicit SX1262(Module *) {}
  int fsk_begin = 0, lora_begin = 0, finished = 0, started = 0;
  int frequencies = 0, transmitted = 0;
  float frequency = 0, bitrate = 0, deviation = 0, rx_bandwidth = 0;
  size_t preamble = 0, packet_length = 0;
  int8_t power = 0;
  bool fail_frequency = false;
  int16_t read_result = RADIOLIB_ERR_NONE;

  int16_t beginFSK(float f, float br = 4.8f, float dev = 5.0f,
                   float bw = 156.2f, int8_t p = 10, uint16_t pre = 16,
                   float = 1.6f, bool = false) {
    ++fsk_begin; frequency = f; bitrate = br; deviation = dev;
    rx_bandwidth = bw; power = p; preamble = pre; return 0;
  }
  int16_t begin(float f, float, uint8_t, uint8_t, uint8_t,
                int8_t p, uint16_t, float, bool) {
    ++lora_begin; frequency = f; power = p; return 0;
  }
  void setPacketReceivedAction(void (*)()) {}
  int16_t finishReceive() { ++finished; return 0; }
  int16_t startReceive() { ++started; return 0; }
  int16_t setFrequency(float f) { ++frequencies; frequency = f; return fail_frequency ? -8 : 0; }
  int16_t setBandwidth(float) { return 0; }
  int16_t setOutputPower(int8_t p) { power = p; return 0; }
  int16_t setCRC(uint8_t) { return 0; }
  int16_t setBitRate(float br) { bitrate = br; return 0; }
  int16_t setFrequencyDeviation(float dev) { deviation = dev; return 0; }
  int16_t setRxBandwidth(float bw) { rx_bandwidth = bw; return 0; }
  int16_t setPreambleLength(size_t length) { preamble = length; return 0; }
  int16_t setSyncWord(uint8_t *, size_t) { return 0; }
  int16_t setWhitening(bool) { return 0; }
  int16_t setDataShaping(uint8_t) { return 0; }
  int16_t fixedPacketLengthMode(uint8_t len) { packet_length = len; return 0; }
  int16_t setRxBoostedGainMode(bool) { return 0; }
  unsigned long getTimeOnAir(size_t) { return 5000; }
  size_t getPacketLength() { return 4; }
  float getRSSI() { return -75; }
  int16_t readData(uint8_t *, size_t) { return read_result; }
  int16_t transmit(uint8_t *, size_t) { ++transmitted; return 0; }
  int16_t sleep() { return 0; }
};

enum M1RadioFrameResult { M1_RADIO_FRAME_OK };
M1RadioFrameResult M1RadioFrame_encode(uint8_t, const uint8_t *, size_t len,
                                      uint8_t *, size_t, size_t *wire_len) {
  *wire_len = len; return M1_RADIO_FRAME_OK;
}
M1RadioFrameResult M1RadioFrame_decode(uint8_t protocol, const uint8_t *, size_t len,
                                      uint8_t *, size_t, size_t *payload_len,
                                      uint8_t *received_protocol) {
  *payload_len = len; *received_protocol = protocol; return M1_RADIO_FRAME_OK;
}
struct rfchip_ops_t {
  uint8_t type;
  const char name[8];
  bool (*probe)();
  void (*setup)();
  void (*channel)(int8_t);
  bool (*receive)();
  bool (*transmit)();
  void (*shutdown)();
};

#include "../src/driver/radio/m1_radiolib.cpp"

int main()
{
  rf_proto_desc_t legacy = {};
  legacy.type = RF_PROTOCOL_LEGACY;
  legacy.modulation_type = RF_MODULATION_TYPE_2FSK;
  legacy.preamble_size = 1;
  legacy.syncword_size = 8;
  legacy.payload_size = 24;
  legacy.crc_size = 2;
  legacy.deviation = RF_FREQUENCY_DEVIATION_50KHZ;
  legacy.bandwidth = RF_RX_BANDWIDTH_SS_125KHZ;
  rf_proto_desc_t paw = {};
  paw.type = RF_PROTOCOL_PAW;
  paw.modulation_type = RF_MODULATION_TYPE_2FSK;
  paw.preamble_size = 10;
  paw.syncword_size = 2;
  paw.payload_size = 24;
  paw.bitrate = RF_BITRATE_38400;
  paw.deviation = RF_FREQUENCY_DEVIATION_12_5KHZ;
  paw.bandwidth = RF_RX_BANDWIDTH_SS_50KHZ;
  rf_proto_desc_t fanet = {};
  fanet.type = RF_PROTOCOL_FANET;
  fanet.modulation_type = RF_MODULATION_TYPE_LORA;
  fanet.syncword[0] = 0xf1;

  assert(m1_radio_probe());
  M1RadioLib_select_protocol(&legacy, 0);
  assert(!m1_radio_receive());
  assert(m1_radio->fsk_begin == 1 && m1_radio->started == 1);
  assert(m1_radio->preamble == 0 && m1_radio->packet_length == 52);
  assert(m1_radio->power == 17);
  m1_radio_channel(-1);
  assert(!m1_radio_receive() && m1_radio->finished == 0);

  M1RadioLib_select_protocol(&paw, 1);
  assert(!m1_radio_receive());
  assert(m1_radio->finished == 1 && m1_radio->fsk_begin == 1);
  assert(m1_radio->bitrate == 38.4f && m1_radio->deviation == 12.5f);
  assert(m1_radio->rx_bandwidth == 117.3f && m1_radio->packet_length == 31);

  assert(!M1RadioLib_transmit_fits(114, 24));
  assert(M1RadioLib_transmit_fits(115, 24));
  assert(m1_radio->preamble == 80 && m1_radio->fsk_begin == 1);
  RF_tx_size = 24;
  assert(m1_radio_transmit() && m1_radio->transmitted == 1);

  M1RadioLib_select_protocol(&fanet, 1);
  assert(!m1_radio_receive() && m1_radio->lora_begin == 1);
  m1_radio->read_result = RADIOLIB_ERR_CRC_MISMATCH;
  m1_radio_interrupt();
  assert(!m1_radio_receive() && m1_ready);
  assert(m1_radio_configure(true) && m1_radio->lora_begin == 1);
  assert(m1_radio_configure(false) && m1_radio->lora_begin == 1);

  M1RadioLib_select_protocol(&legacy, 0);
  assert(m1_radio_configure(false) && m1_radio->fsk_begin == 2);
  m1_radio->fail_frequency = true;
  M1RadioLib_select_protocol(&legacy, 1);
  assert(!m1_radio_configure(false) && !m1_ready);
  int calls = m1_radio->frequencies;
  assert(!m1_radio_configure(true) && m1_radio->frequencies == calls);
}
