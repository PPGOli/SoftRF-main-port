/*
 * Experimental M1 SX1262 RadioLib driver, adapted from SoftRF-MB's
 * radio.cpp by Moshe Braner, based in part on radiolib.cpp by Linar Yusupov.
 * GPL-3.0-or-later
 */
#include "../RF.h"

#if defined(SOFTRF_ENABLE_PAW) && defined(SOFTRF_M1_RADIOLIB)
#include "../M1RadioFrame.h"
#include "../Battery.h"
#include "../EEPROM.h"
#include "../../platform/nRF52.h"

extern size_t RF_tx_size;

static Module *m1_module;
static SX1262 *m1_radio;
static const rf_proto_desc_t *m1_protocol;
static const rf_proto_desc_t *m1_configured;
static int8_t m1_channel = -1;
static bool m1_receiving;
static bool m1_configured_tx;
static bool m1_ready;
static volatile bool m1_received;
static int8_t m1_modulation = -1;

static bool m1_radio_error(const char *operation, int16_t result)
{
  if (result == RADIOLIB_ERR_NONE) return false;
  Serial.print(F("M1 RadioLib "));
  Serial.print(operation);
  Serial.print(F(" error: "));
  Serial.println(result);
  m1_ready = false;
  m1_configured = NULL;
  return true;
}

static void m1_radio_interrupt()
{
  m1_received = true;
}

static bool m1_radio_probe()
{
  SoC->SPI_begin();
  m1_module = new Module(lmic_pins.nss, SOC_GPIO_PIN_M1_DIO1,
                         lmic_pins.rst, lmic_pins.busy, SPI);
  m1_radio = new SX1262(m1_module);
  int16_t result = m1_radio->beginFSK(868.2);
  if (m1_radio_error("probe", result)) {
    delete m1_radio;
    delete m1_module;
    m1_radio = NULL;
    m1_module = NULL;
    return false;
  }
  m1_radio->setPacketReceivedAction(m1_radio_interrupt);
  m1_modulation = RF_MODULATION_TYPE_2FSK;
  m1_ready = true;
  return true;
}

static size_t m1_wire_length(const rf_proto_desc_t *protocol, size_t payload)
{
  if (protocol->type == RF_PROTOCOL_FANET) return payload;
  if (protocol->type == RF_PROTOCOL_PAW) return payload + 7;
  if (protocol->type == RF_PROTOCOL_LEGACY) return (payload + 2) * 2;
  if (protocol->type == RF_PROTOCOL_OGNTP ||
      protocol->type == RF_PROTOCOL_ADSL_860) return payload * 2;
  return 0;
}

static bool m1_radio_configure(bool tx)
{
  if (!m1_ready || !m1_protocol || m1_channel < 0) return false;
  if (m1_configured == m1_protocol && m1_configured_tx == tx) return true;
  if (m1_receiving) {
    if (m1_radio_error("finish receive", m1_radio->finishReceive())) return false;
    m1_receiving = false;
  }
  m1_received = false;
  uint32_t frequency = RF_FreqPlan.getChanFrequency((uint8_t)m1_channel);
  if (m1_protocol->type == RF_PROTOCOL_LEGACY ||
      m1_protocol->type == RF_PROTOCOL_FLR_ADSL) {
    uint32_t step = frequency >= 844800000UL ? 200000UL : 100000UL;
    frequency -= frequency % step;
  }
  float mhz = frequency / 1000000.0f;
  int8_t power = settings->txpower == RF_TX_POWER_FULL ? RF_FreqPlan.MaxTxPower : 2;
  if (power > 17) power = 17;
  if (m1_protocol->modulation_type == RF_MODULATION_TYPE_LORA) {
    float bandwidth = RF_FreqPlan.Bandwidth == RF_RX_BANDWIDTH_SS_62KHZ ? 125.0f :
                      RF_FreqPlan.Bandwidth == RF_RX_BANDWIDTH_SS_250KHZ ? 500.0f :
                      250.0f;
    if (m1_modulation != RF_MODULATION_TYPE_LORA) {
      if (m1_radio_error("LoRa setup",
          m1_radio->begin(mhz, bandwidth, 7, 5, m1_protocol->syncword[0],
                          power, 8, 1.6f, false))) return false;
      m1_modulation = RF_MODULATION_TYPE_LORA;
    } else if (m1_radio_error("frequency", m1_radio->setFrequency(mhz)) ||
               m1_radio_error("LoRa bandwidth", m1_radio->setBandwidth(bandwidth)) ||
               m1_radio_error("output power", m1_radio->setOutputPower(power))) {
      return false;
    }
    if (m1_radio_error("LoRa CRC", m1_radio->setCRC(2))) return false;
  } else {
    float bitrate = m1_protocol->bitrate == RF_BITRATE_38400 ? 38.4f : 100.0f;
    float deviation = m1_protocol->deviation == RF_FREQUENCY_DEVIATION_12_5KHZ ?
                      12.5f : 50.0f;
    float bandwidth = m1_protocol->bandwidth == RF_RX_BANDWIDTH_SS_50KHZ ?
                      117.3f : m1_protocol->bandwidth == RF_RX_BANDWIDTH_SS_62KHZ ?
                      156.2f : 234.3f;
    uint16_t preamble = tx ? (uint16_t)m1_protocol->preamble_size * 8 : 0;
    if (m1_modulation != RF_MODULATION_TYPE_2FSK) {
      if (m1_radio_error("FSK setup",
          m1_radio->beginFSK(mhz, bitrate, deviation, bandwidth, power,
                              preamble, 1.6f, false))) return false;
      m1_modulation = RF_MODULATION_TYPE_2FSK;
    } else if (m1_radio_error("frequency", m1_radio->setFrequency(mhz)) ||
               m1_radio_error("bit rate", m1_radio->setBitRate(bitrate)) ||
               m1_radio_error("deviation", m1_radio->setFrequencyDeviation(deviation)) ||
               m1_radio_error("FSK bandwidth", m1_radio->setRxBandwidth(bandwidth)) ||
               m1_radio_error("output power", m1_radio->setOutputPower(power)) ||
               m1_radio_error("preamble", m1_radio->setPreambleLength(preamble))) {
      return false;
    }
    uint8_t sync[sizeof(m1_protocol->syncword)];
    memcpy(sync, m1_protocol->syncword, m1_protocol->syncword_size);
    if (m1_radio_error("sync word", m1_radio->setSyncWord(sync, m1_protocol->syncword_size)) ||
        m1_radio_error("FSK CRC", m1_radio->setCRC(0)) ||
        m1_radio_error("whitening", m1_radio->setWhitening(false)) ||
        m1_radio_error("data shaping", m1_radio->setDataShaping(RADIOLIB_SHAPING_0_5)))
      return false;
    size_t packet_size = m1_protocol->type == RF_PROTOCOL_FLR_ADSL ? 58 :
                         m1_protocol->type == RF_PROTOCOL_PAW ? 31 :
                         (m1_protocol->payload_size + m1_protocol->crc_size) * 2;
    if (m1_radio_error("packet length", m1_radio->fixedPacketLengthMode(packet_size)))
      return false;
  }
  if (m1_radio_error("receiver gain", m1_radio->setRxBoostedGainMode(true)))
    return false;
  m1_radio->setPacketReceivedAction(m1_radio_interrupt);
  m1_configured = m1_protocol;
  m1_configured_tx = tx;
  return true;
}

void M1RadioLib_select_protocol(const rf_proto_desc_t *protocol, int8_t channel)
{
  if (m1_protocol != protocol || m1_channel != channel) {
    m1_protocol = protocol;
    m1_channel = channel;
    m1_configured = NULL;
  }
}

bool M1RadioLib_transmit_fits(unsigned long deadline, size_t size)
{
  if (!m1_radio_configure(true)) return false;
  size_t wire_length = m1_wire_length(m1_protocol, size);
  if (!wire_length) return false;
  unsigned long airtime = (m1_radio->getTimeOnAir(wire_length) + 999) / 1000;
  return (int32_t)(deadline - millis()) >= (int32_t)(airtime + 10);
}

static void m1_radio_setup()
{
  RF_FreqPlan.setPlan(settings->band, settings->rf_protocol);
}

static void m1_radio_channel(int8_t channel)
{
  if (channel >= 0) M1RadioLib_select_protocol(m1_protocol, channel);
}

static bool m1_radio_receive()
{
  if (settings->power_save & POWER_SAVE_NORECEIVE) return false;
  if (!m1_radio_configure(false)) return false;
  if (!m1_receiving) {
    m1_received = false;
    if (m1_radio_error("start receive", m1_radio->startReceive())) return false;
    m1_receiving = true;
  }
  if (!m1_received) return false;
  m1_received = false;
  m1_receiving = false;
  uint8_t wire[128];
  size_t length = m1_protocol->modulation_type == RF_MODULATION_TYPE_LORA ?
                  m1_radio->getPacketLength() :
                  m1_protocol->type == RF_PROTOCOL_FLR_ADSL ? 58 :
                  m1_protocol->type == RF_PROTOCOL_PAW ? 31 :
                  (m1_protocol->payload_size + m1_protocol->crc_size) * 2;
  if (length > sizeof(wire)) {
    Serial.println(F("M1 RadioLib: received packet too long"));
    return false;
  }
  int16_t rssi = (int16_t)m1_radio->getRSSI();
  int16_t state = m1_radio->readData(wire, length);
  if (state == RADIOLIB_ERR_CRC_MISMATCH) return false;
  if (m1_radio_error("read packet", state)) return false;
  size_t received = 0;
  uint8_t protocol;
  M1RadioFrameResult result = M1RadioFrame_decode(m1_protocol->type, wire, length,
      RxBuffer, sizeof(RxBuffer), &received, &protocol);
  if (result != M1_RADIO_FRAME_OK) return false;
  RF_last_rx_len = received;
  RF_last_rx_protocol = protocol;
  RF_last_rssi = rssi;
  ++rx_packets_counter;
  return true;
}

static bool m1_radio_transmit()
{
  if (!m1_radio_configure(true)) return false;
  uint8_t wire[256];
  size_t length;
  M1RadioFrameResult result = M1RadioFrame_encode(m1_protocol->type, TxBuffer,
      RF_tx_size, wire, sizeof(wire), &length);
  if (result != M1_RADIO_FRAME_OK) {
    Serial.print(F("M1 RadioLib: invalid TX frame: "));
    Serial.println((int)result);
    return false;
  }
  return !m1_radio_error("transmit", m1_radio->transmit(wire, length));
}

static void m1_radio_shutdown()
{
  if (m1_radio && m1_radio_error("sleep", m1_radio->sleep())) return;
  SPI.end();
}

const rfchip_ops_t m1_sx1262_radiolib_ops = {
  RF_IC_SX1262, "SX126RL", m1_radio_probe, m1_radio_setup,
  m1_radio_channel, m1_radio_receive, m1_radio_transmit, m1_radio_shutdown
};
#endif
