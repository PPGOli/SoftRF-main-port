#include "../../system/SoC.h"
#include "../../driver/EEPROM.h"
#include "../../driver/RF.h"
#include "../../TrafficHelper.h"
#include "../../Wind.h"
#include "FNF.h"
#include "NMEA.h"

#if defined(SOFTRF_ENABLE_FNF)

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define FNF_LINE_SIZE 320
#define FNF_ACK_TIMEOUT_MS 6000
#define FNF_ACK_RESENDS 2

static uint8_t fnf_dest = NMEA_OFF;
static uint8_t fnf_rfmode = 15;
static uint8_t fnf_airmode;
static uint8_t tx_frame[MAX_PKT_SIZE];
static size_t tx_frame_len;
static uint8_t ack_frame[8];
static bool ack_frame_pending;
static uint8_t current_tx_slot;
static uint8_t pending_ack_mfr;
static uint16_t pending_ack_id;
static uint32_t pending_ack_ms;
static bool waiting_for_ack;
static uint8_t pending_ack_resends;
static uint8_t pending_ack_frame[MAX_PKT_SIZE];
static size_t pending_ack_frame_len;

enum {
  FNF_TX_NONE,
  FNF_TX_ACK,
  FNF_TX_MESSAGE
};

static void FNF_reply(const char *text, size_t length)
{
  if (fnf_dest != NMEA_OFF) {
    NMEA_Out(fnf_dest, (byte *) text, length, true);
  }
}

static void FNF_reply_text(const char *text)
{
  FNF_reply(text, strlen(text));
}

static uint8_t FNF_hex_digit(char c)
{
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  return 0xFF;
}

static bool FNF_decode_hex(const char *text, uint8_t *output, size_t length)
{
  for (size_t i = 0; i < length; i++) {
    uint8_t hi = FNF_hex_digit(text[i * 2]);
    uint8_t lo = FNF_hex_digit(text[i * 2 + 1]);
    if (hi == 0xFF || lo == 0xFF) return false;
    output[i] = (hi << 4) | lo;
  }
  return text[length * 2] == '\0';
}

static bool FNF_parse_fnt_header(const char *args, unsigned long fields[6],
                                 const char **payload)
{
  const char *cursor = args;
  for (size_t i = 0; i < 6; i++) {
    if (!isxdigit((unsigned char) *cursor)) return false;
    errno = 0;
    char *end = NULL;
    fields[i] = strtoul(cursor, &end, 16);
    if (end == cursor || errno == ERANGE || *end != ',') return false;
    cursor = end + 1;
  }
  *payload = cursor;
  return true;
}

static void FNF_send_syc_reply(char *command)
{
  char reply[64];

  if (!strcmp(command, "VER?")) {
    FNF_reply_text("#SYC VER=v008.1");
  } else if (!strcmp(command, "FNTPWR?")) {
    FNF_reply_text("#SYC FNTPWR=14");
  } else if (!strcmp(command, "RFMODE?")) {
    int len = snprintf(reply, sizeof(reply), "#SYC RFMODE=%u", fnf_rfmode);
    FNF_reply(reply, len);
  } else if (!strcmp(command, "NAME?")) {
    int len = snprintf(reply, sizeof(reply), "#SYC NAME=%.*s",
                       (int) sizeof(ThisAircraft.callsign),
                       (const char *) ThisAircraft.callsign);
    FNF_reply(reply, len);
  } else if (!strcmp(command, "AIRMODE?")) {
    int len = snprintf(reply, sizeof(reply), "#SYC AIRMODE=%u",
                       fnf_airmode);
    FNF_reply(reply, len);
  } else if (!strcmp(command, "TYPE?")) {
    int len = snprintf(reply, sizeof(reply), "#SYC TYPE=%u",
                       fanet_aircraft_type_encode(ThisAircraft.aircraft_type));
    FNF_reply(reply, len);
  } else {
    char *equals = strchr(command, '=');
    if (equals) {
      *equals = '\0';
      const char *value = equals + 1;
      if (!strcmp(command, "NAME")) {
        memset(ThisAircraft.callsign, 0, sizeof(ThisAircraft.callsign));
        strncpy((char *) ThisAircraft.callsign, value,
                sizeof(ThisAircraft.callsign));
      } else if (!strcmp(command, "AIRMODE")) {
        char *end = NULL;
        errno = 0;
        unsigned long mode = strtoul(value, &end, 10);
        if (!isdigit((unsigned char)*value) || end == value || *end != '\0' ||
            errno == ERANGE || mode > 1) {
          FNF_reply_text("#FNR ERR,22,Bad airmode");
          *equals = '=';
          return;
        }
        fnf_airmode = mode;
        Wind_set_airmode(fnf_airmode);
      } else if (!strcmp(command, "TYPE")) {
        char *end = NULL;
        unsigned long type = strtoul(value, &end, 10);
        if (end != value && *end == '\0' && type <= 7) {
          ThisAircraft.aircraft_type = fanet_aircraft_type_decode(type);
        }
      } else if (!strcmp(command, "RFMODE")) {
        char *end = NULL;
        unsigned long mode = strtoul(value, &end, 10);
        if (end != value && *end == '\0') fnf_rfmode = mode & 0x0F;
      }
      FNF_reply_text("#SYC OK");
      *equals = '=';
    }
  }
}

static bool FNF_process_fnt(const char *args)
{
  if (!rf_chip || !RF_protocol_enabled(RF_PROTOCOL_FANET) ||
      settings->txpower == RF_TX_POWER_OFF) {
    FNF_reply_text("#FNR ERR,25,FANET TX unavailable");
    return false;
  }

  unsigned long fields[6];
  const char *hex;
  if (!FNF_parse_fnt_header(args, fields, &hex) ||
      fields[0] > 0x3F || fields[1] > 0xFF || fields[2] > 0xFFFF ||
      fields[3] > 1 || fields[4] > 1 || fields[5] > MAX_PKT_SIZE) {
    FNF_reply_text("#FNR ERR,22,Parse error");
    return false;
  }

  unsigned long type = fields[0];
  unsigned long dest_mfr = fields[1];
  unsigned long dest_id = fields[2];
  unsigned long forward = fields[3];
  unsigned long ack = fields[4];
  unsigned long payload_len = fields[5];
  bool unicast = dest_mfr != 0 || dest_id != 0;
  bool extended = unicast || ack;
  size_t header_len = FANET_HEADER_SIZE + (extended ? 1 : 0) +
                      (unicast ? 3 : 0);
  if (header_len + payload_len > MAX_PKT_SIZE) {
    FNF_reply_text("#FNR ERR,21,Frame too long");
    return false;
  }

  if (strlen(hex) != payload_len * 2) {
    FNF_reply_text("#FNR ERR,23,Length mismatch");
    return false;
  }
  if (tx_frame_len != 0 ||
      (ack && unicast && pending_ack_frame_len != 0)) {
    FNF_reply_text("#FNR ERR,24,TX busy");
    return false;
  }

  tx_frame[0] = (type & 0x3F) | (forward ? 0x40 : 0) |
                (extended ? 0x80 : 0);
  tx_frame[1] = (ThisAircraft.addr >> 16) & 0xFF;
  tx_frame[2] = ThisAircraft.addr & 0xFF;
  tx_frame[3] = (ThisAircraft.addr >> 8) & 0xFF;
  size_t offset = FANET_HEADER_SIZE;

  if (extended) {
    tx_frame[offset++] = (ack ? 0x40 : 0) | (unicast ? 0x20 : 0);
  }
  if (unicast) {
    tx_frame[offset++] = dest_mfr;
    tx_frame[offset++] = dest_id & 0xFF;
    tx_frame[offset++] = (dest_id >> 8) & 0xFF;
  }
  if (!FNF_decode_hex(hex, tx_frame + offset, payload_len)) {
    FNF_reply_text("#FNR ERR,22,Bad payload hex");
    return false;
  }

  tx_frame_len = header_len + payload_len;
  if (ack && unicast) {
    pending_ack_mfr = dest_mfr;
    pending_ack_id = dest_id;
    waiting_for_ack = false;
    pending_ack_resends = FNF_ACK_RESENDS;
    pending_ack_frame_len = tx_frame_len;
    memcpy(pending_ack_frame, tx_frame, tx_frame_len);
  }

  FNF_reply_text("#FNR OK");
  return true;
}

bool FNF_process_command(char *line, size_t length, uint8_t source)
{
  char command[FNF_LINE_SIZE];
  if (!line || length == 0 || length >= sizeof(command) || line[0] != '#') {
    return false;
  }

  memcpy(command, line, length);
  while (length > 0 &&
         (command[length - 1] == '\r' || command[length - 1] == '\n')) {
    length--;
  }
  command[length] = '\0';

  bool is_syc = strncmp(command, "#SYC ", 5) == 0;
  bool is_fng = strncmp(command, "#FNG", 4) == 0;
  bool is_fnt = strncmp(command, "#FNT ", 5) == 0;
  if (!is_syc && !is_fng && !is_fnt) return false;
  if (source == NMEA_OFF) return false;

  if (fnf_dest == NMEA_OFF) {
    fnf_dest = source;
  }

  if (is_syc) {
    FNF_send_syc_reply(command + 5);
    return true;
  }
  if (is_fng) {
    char *args = command + 4;
    while (*args == ' ') args++;
    char *end = NULL;
    unsigned long ground_type = strtoul(args, &end, 16);
    bool valid_ground_type = ground_type == 0 ||
      (ground_type >= 8 && ground_type <= 14 &&
       ground_type != 10 && ground_type != 11);
    if (end == args || *end != '\0' || !valid_ground_type) {
      FNF_reply_text("#FNR ERR,22,Bad ground type");
    } else {
      Wind_set_airmode(ground_type == 0 ? 0 : 2);
      FNF_reply_text("#FNR OK");
    }
    return true;
  }
  return FNF_process_fnt(command + 5);
}

bool FNF_process_byte(uint8_t value, uint8_t source)
{
  struct Input {
    char line[FNF_LINE_SIZE];
    size_t length;
    bool active;
    bool overflow;
  };
  static Input inputs[3];
  Input *input;
  switch (source) {
    case NMEA_UART:      input = &inputs[0]; break;
    case NMEA_USB:       input = &inputs[1]; break;
    case NMEA_BLUETOOTH: input = &inputs[2]; break;
    default:             return false;
  }

  if (!input->active) {
    if (value != '#') return false;
    input->active = true;
    input->overflow = false;
    input->length = 0;
  }

  if (!input->overflow) {
    if (input->length < sizeof(input->line) - 1) {
      input->line[input->length++] = value;
    } else {
      input->overflow = true;
    }
  }

  if (value == '\n') {
    if (input->overflow) {
      const char error[] = "#FNR ERR,21,Command too long";
      NMEA_Out(source, (byte *) error, sizeof(error) - 1, true);
    } else {
      FNF_process_command(input->line, input->length, source);
    }
    input->active = false;
    input->length = 0;
  }
  return true;
}

static void FNF_ack_received(uint8_t manufacturer, uint16_t address,
                             uint8_t type)
{
  if (!waiting_for_ack || manufacturer != pending_ack_mfr ||
      address != pending_ack_id) {
    return;
  }
  if (type == 0) {
    char reply[32];
    int len = snprintf(reply, sizeof(reply), "#FNR ACK,%X,%X",
                       manufacturer, address);
    FNF_reply(reply, len);
  }
  if (tx_frame_len == pending_ack_frame_len &&
      memcmp(tx_frame, pending_ack_frame, tx_frame_len) == 0) {
    tx_frame_len = 0;
  }
  waiting_for_ack = false;
  pending_ack_frame_len = 0;
}

bool FNF_process_frame(const uint8_t *frame, size_t length)
{
  if (!frame || length < FANET_HEADER_SIZE || length > MAX_PKT_SIZE) {
    return false;
  }

  uint8_t type = frame[0] & 0x3F;
  uint8_t manufacturer = frame[1];
  uint16_t address = frame[2] | ((uint16_t) frame[3] << 8);
  if ((((uint32_t) manufacturer << 16) | address) == ThisAircraft.addr) {
    return false;
  }
  bool extended = (frame[0] & 0x80) != 0;
  bool unicast = false;
  bool ack_requested = false;
  size_t offset = FANET_HEADER_SIZE;

  if (extended) {
    if (length <= offset) return false;
    ack_requested = (frame[offset] & 0x40) != 0;
    unicast = (frame[offset] & 0x20) != 0;
    offset++;
    if (unicast) {
      if (length < offset + 3) return false;
      uint32_t destination = ((uint32_t) frame[offset] << 16) |
                             ((uint16_t) frame[offset + 1]) |
                             ((uint16_t) frame[offset + 2] << 8);
      if (destination != ThisAircraft.addr) return false;
      offset += 3;
    }
  }

  if (type == 0) {
    if (unicast) FNF_ack_received(manufacturer, address, type);
    return false;
  }
  if (unicast && type == 3) FNF_ack_received(manufacturer, address, type);

  if (ack_requested && unicast && !ack_frame_pending) {
    uint32_t local_addr = ThisAircraft.addr;
    ack_frame[0] = 0x80;
    ack_frame[1] = (local_addr >> 16) & 0xFF;
    ack_frame[2] = local_addr & 0xFF;
    ack_frame[3] = (local_addr >> 8) & 0xFF;
    ack_frame[4] = 0x20;
    ack_frame[5] = manufacturer;
    ack_frame[6] = address & 0xFF;
    ack_frame[7] = address >> 8;
    ack_frame_pending = true;
  }

  if (fnf_dest == NMEA_OFF) return false;

  size_t payload_len = length - offset;
  char output[FNF_LINE_SIZE];
  int used = snprintf(output, sizeof(output), "#FNF %X,%X,%X,0,%X,%X,",
                      manufacturer, address, unicast ? 0 : 1, type,
                      (unsigned) payload_len);
  if (used < 0 || (size_t) used >= sizeof(output) ||
      payload_len > (sizeof(output) - (size_t) used - 1) / 2) {
    return false;
  }
  for (size_t i = 0; i < payload_len; i++) {
    snprintf(output + used + i * 2, sizeof(output) - used - i * 2,
             "%02X", frame[offset + i]);
  }
  used += payload_len * 2;
  FNF_reply(output, used);
  return true;
}

bool FNF_is_destination(uint8_t destination)
{
  return fnf_dest != NMEA_OFF && fnf_dest == destination;
}

size_t FNF_load_pending(uint8_t *buffer, size_t capacity)
{
  if (!buffer || settings->txpower == RF_TX_POWER_OFF) return 0;

  const uint8_t *frame = NULL;
  size_t length = 0;
  current_tx_slot = FNF_TX_NONE;

  if (ack_frame_pending) {
    frame = ack_frame;
    length = sizeof(ack_frame);
    current_tx_slot = FNF_TX_ACK;
  } else if (tx_frame_len > 0) {
    frame = tx_frame;
    length = tx_frame_len;
    current_tx_slot = FNF_TX_MESSAGE;
  }

  if (!frame || length > capacity) {
    current_tx_slot = FNF_TX_NONE;
    return 0;
  }
  memcpy(buffer, frame, length);
  return length;
}

void FNF_tx_sent(void)
{
  if (current_tx_slot == FNF_TX_ACK) {
    ack_frame_pending = false;
  } else if (current_tx_slot == FNF_TX_MESSAGE) {
    if (pending_ack_frame_len == tx_frame_len &&
        memcmp(tx_frame, pending_ack_frame, tx_frame_len) == 0) {
      waiting_for_ack = true;
      pending_ack_ms = millis();
    }
    tx_frame_len = 0;
  }
  current_tx_slot = FNF_TX_NONE;
}

void FNF_tx_failed(void)
{
  Serial.println(F("FNF: radio transmission failed"));
  if (current_tx_slot == FNF_TX_ACK) {
    ack_frame_pending = false;
  } else if (current_tx_slot == FNF_TX_MESSAGE) {
    if (pending_ack_frame_len == tx_frame_len &&
        memcmp(tx_frame, pending_ack_frame, tx_frame_len) == 0) {
      waiting_for_ack = false;
      pending_ack_frame_len = 0;
    }
    tx_frame_len = 0;
    FNF_reply_text("#FNR ERR,26,Radio TX failed");
  }
  current_tx_slot = FNF_TX_NONE;
}

void FNF_loop(void)
{
  if (fnf_dest == NMEA_OFF || !waiting_for_ack ||
      millis() - pending_ack_ms < FNF_ACK_TIMEOUT_MS) {
    return;
  }

  if (pending_ack_resends > 0 && pending_ack_frame_len > 0 &&
      tx_frame_len == 0) {
    memcpy(tx_frame, pending_ack_frame, pending_ack_frame_len);
    tx_frame_len = pending_ack_frame_len;
    pending_ack_resends--;
    return;
  }

  if (pending_ack_resends == 0 && tx_frame_len == 0) {
    char reply[32];
    int len = snprintf(reply, sizeof(reply), "#FNR NACK,%X,%X",
                       pending_ack_mfr, pending_ack_id);
    FNF_reply(reply, len);
    waiting_for_ack = false;
    pending_ack_frame_len = 0;
  }
}

#endif
