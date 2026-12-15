#include <cassert>
#include <cstring>
#include <string>
#include <vector>
#include "../src/protocol/data/M1Config.h"
#include "../src/platform/M1Backup.h"
#include "../src/platform/M1SettingsRewrite.h"

struct TextInput {
  std::string text;
  size_t position = 0;
  static int read(void *context) {
    TextInput *input = static_cast<TextInput *>(context);
    if (input->position == input->text.size()) return -1;
    return static_cast<unsigned char>(input->text[input->position++]);
  }
  static bool write(void *context, const char *bytes, size_t count) {
    static_cast<std::string *>(context)->append(bytes, count);
    return true;
  }
};

struct FakeEEPROM {
  std::vector<uint8_t> bytes = std::vector<uint8_t>(2048, 0xff);
  size_t writes = 0;
  size_t fail_at = static_cast<size_t>(-1);
  static uint8_t read(void *context, size_t index) {
    return static_cast<FakeEEPROM *>(context)->bytes.at(index);
  }
  static bool write(void *context, size_t index, uint8_t value) {
    FakeEEPROM *store = static_cast<FakeEEPROM *>(context);
    if (store->writes++ == store->fail_at) return false;
    store->bytes.at(index) = value;
    return true;
  }
  M1BackupIO io() { return {this, read, write, bytes.size()}; }
};

static void collect(const char *text, void *context)
{
  static_cast<std::string *>(context)->append(text);
}

static M1ConfigCommand parse(const char *body)
{
  char sentence[128];
  assert(M1Config_sentence(body, sentence, sizeof(sentence)));
  return M1Config_parse(sentence, strlen(sentence) - 2);
}

int main()
{
  assert(parse("PSRFS,?").type == M1_CONFIG_DUMP);
  assert(parse("PSRFS,0,?").type == M1_CONFIG_DUMP);
  M1ConfigCommand command = parse("PSRFS,0,tx_power,?");
  assert(command.type == M1_CONFIG_READ && !strcmp(command.key, "tx_power"));
  assert(parse("PSRFS,0,tx_power").type == M1_CONFIG_READ);
  assert(parse("PSRFS,0,tx_power,0").type == M1_CONFIG_WRITE);
  command = parse("PSRFS,0,aircraft_id,ABCDEF");
  assert(command.type == M1_CONFIG_WRITE && !strcmp(command.value, "ABCDEF"));
  assert(parse("PSRFS,0,tx_power,").type == M1_CONFIG_INVALID);
  assert(parse("PSRFS,0,tx_power,1,2").type == M1_CONFIG_INVALID);
  assert(parse("PSRFS,1,protocol,7").type == M1_CONFIG_WRITE);
  assert(parse("PSRFC,SAV").type == M1_CONFIG_SAVE);
  assert(parse("PSRFC,SAV,extra").type == M1_CONFIG_INVALID);
  assert(parse("PSRFS,0,,?").type == M1_CONFIG_INVALID);
  assert(parse("PSRFS,0,123456789012345678901234567890123,?").type == M1_CONFIG_INVALID);
  assert(parse("PSRFS,1,0123456789ABCDEF0123456789ABCDEF").type == M1_CONFIG_READ);
  assert(parse("PSRFC,?").type == M1_CONFIG_OTHER);
  const char bad_checksum[] = "$PSRFS,?*00";
  assert(M1Config_parse(bad_checksum, strlen(bad_checksum)).type == M1_CONFIG_INVALID);
  const char bad_hex[] = "$PSRFS,?*5Z";
  assert(M1Config_parse(bad_hex, strlen(bad_hex)).type == M1_CONFIG_INVALID);
  const char truncated[] = "$PSRFS,?";
  assert(M1Config_parse(truncated, strlen(truncated)).type == M1_CONFIG_INVALID);
  const char buffered[] = "noise$PSRFS,?*57";
  assert(M1Config_in_buffer((const uint8_t *)buffered, strlen(buffered)));
  const char unrelated[] = "$PSRFM,?*49";
  assert(!M1Config_in_buffer((const uint8_t *)unrelated, strlen(unrelated)));
  assert(!M1Config_in_buffer(NULL, 0));

  M1ConfigRuntime runtime = {RF_PROTOCOL_LEGACY, RF_MULTI_DISABLED, 1, 0, 2, 5, 1, 0, -30,
                             M1_SETTINGS_FILE, {1, 0xabcdef}, 1, 7, 2, 2, false,
                             2, 1, 3, 1, 3, 2, 4, 6, 0x00abcd, 0x123abc, 0x654321, 5, 4, 1, 1, 1, 0x0a,
                             4, 27, 20, 5, 1, {1, 1, 0x0a}};
  long value;
  assert(M1Config_read(&runtime, "protocol", &value) && value == 7);
  assert(M1Config_read(&runtime, "altprotocol", &value) && value == 0);
  assert(M1Config_read(&runtime, "tx_power", &value) && value == 2);
  assert(M1Config_read(&runtime, "volume", &value) && value == 0);
  assert(M1Config_read(&runtime, "rfc", &value) && value == -30);
  assert(M1Config_read(&runtime, "nmea_out", &value) && value == 5);
  assert(M1Config_read(&runtime, "nmea_out2", &value) && value == 4);
  assert(M1Config_read(&runtime, "nmea2_g", &value) && value == 1);
  assert(M1Config_read(&runtime, "nmea2_t", &value) && value == 1);
  assert(M1Config_read(&runtime, "nmea2_s", &value) && value == 0x0a);
  assert(M1Config_read(&runtime, "hrange", &value) && value == 27);
  assert(M1Config_read(&runtime, "vrange", &value) && value == 20);
  assert(M1Config_read(&runtime, "expire", &value) && value == 5);
  assert(M1Config_read(&runtime, "pflaa_cs", &value) && value == 1);
  assert(M1Config_read(&runtime, "gdl90", &value) && value == 5);
  assert(M1Config_read(&runtime, "d1090", &value) && value == 4);
  assert(M1Config_read(&runtime, "power_save", &value) && value == 1);
  assert(M1Config_read(&runtime, "stealth", &value) && value == 1);
  assert(M1Config_read(&runtime, "id_method", &value) && value == 1);
  assert(M1Config_read(&runtime, "aircraft_id", &value) && value == 0xabcdef);
  assert(M1Config_read(&runtime, "band", &value) && value == 1);
  assert(M1Config_read(&runtime, "acft_type", &value) && value == 7);
  assert(M1Config_read(&runtime, "alarm", &value) && value == 2);
  assert(M1Config_read(&runtime, "units", &value) && value == 2);
  assert(M1Config_read(&runtime, "zoom", &value) && value == 1);
  assert(M1Config_read(&runtime, "rotate", &value) && value == 3);
  assert(M1Config_read(&runtime, "orientation", &value) && value == 1);
  assert(M1Config_read(&runtime, "adb", &value) && value == 3);
  assert(M1Config_read(&runtime, "epdidpref", &value) && value == 2);
  assert(M1Config_read(&runtime, "antighost", &value) && value == 4);
  assert(M1Config_read(&runtime, "viewmode", &value) && value == 7);
  assert(M1Config_read(&runtime, "team", &value) && value == 0xabcd);
  assert(M1Config_read(&runtime, "ignore_id", &value) && value == 0x123abc);
  assert(M1Config_read(&runtime, "follow_id", &value) && value == 0x654321);
  assert(M1Config_read(&runtime, "nmea_t", &value) && value == 1);
  assert(M1Config_read(&runtime, "nmea_g", &value) && value == 1);
  assert(M1Config_read(&runtime, "nmea_s", &value) && value == 0x0a);
  assert(M1Config_read(&runtime, "gn_to_gp", &value) && value == 0);
  assert(!M1Config_read(&runtime, "unknown", &value));
  runtime.protocol = RF_PROTOCOL_P3I;
  runtime.volume = 3;
  runtime.nmea_out = 6;
  assert(!M1Config_read(&runtime, "protocol", &value));
  assert(!M1Config_read(&runtime, "volume", &value));
  assert(!M1Config_read(&runtime, "nmea_out", &value));
  runtime.nmea_out2 = 1;
  assert(!M1Config_read(&runtime, "nmea_out2", &value));

  char reply[96];
  assert(M1Config_value("nmea2_s", 0x0a, false, reply, sizeof(reply)));
  assert(!strcmp(reply, "nmea2_s,0A\r\n"));
  assert(M1Config_value("tx_power", 2, false, reply, sizeof(reply)));
  assert(!strcmp(reply, "tx_power,2\r\n"));
  assert(M1Config_value("tx_power", 2, true, reply, sizeof(reply)));
  assert(!strcmp(reply, "$PSRFS,0,tx_power,2*46\r\n"));
  assert(M1Config_value("aircraft_id", 0xabcdef, false, reply, sizeof(reply)));
  assert(!strcmp(reply, "aircraft_id,ABCDEF\r\n"));
  assert(M1Config_value("team", 0xabcd, false, reply, sizeof(reply)));
  assert(!strcmp(reply, "team,00ABCD\r\n"));
  assert(M1Config_value("ignore_id", 0x123abc, false, reply, sizeof(reply)));
  assert(!strcmp(reply, "ignore_id,123ABC\r\n"));
  assert(M1Config_value("follow_id", 0x654321, false, reply, sizeof(reply)));
  assert(!strcmp(reply, "follow_id,654321\r\n"));
  assert(M1Config_value("nmea_t", 1, false, reply, sizeof(reply)));
  assert(!strcmp(reply, "nmea_t,01\r\n"));
  assert(M1Config_value("nmea_s", 0x0a, false, reply, sizeof(reply)));
  assert(!strcmp(reply, "nmea_s,0A\r\n"));
  assert(M1Config_sentence("PSRFC,SAV", reply, sizeof(reply)));
  assert(!strcmp(reply, "$PSRFC,SAV*3C\r\n"));
  assert(!M1Config_value("tx_power", 2, true, reply, 5));

  runtime.protocol = RF_PROTOCOL_LEGACY;
  runtime.volume = 2;
  runtime.nmea_out = 5;
  const M1ConfigRuntime original = runtime;
  std::string output;
  M1Config_respond(parse("PSRFS,?"), runtime, collect, &output);
  assert(output.find("Settings loaded from: settings.txt\r\n") == 0);
  assert(output.find("protocol,7\r\n") != std::string::npos);
  assert(output.find("tx_power,2\r\n") != std::string::npos);
  assert(output.find("config_d1090,1\r\n") != std::string::npos);
  assert(output.find("gdl90,5\r\n") != std::string::npos);
  assert(output.find("d1090,4\r\n") != std::string::npos);
  assert(output.find("power_save,1\r\n") != std::string::npos);
  assert(output.find("viewmode,7\r\n") != std::string::npos);
  assert(output.find("team,00ABCD\r\n") != std::string::npos);
  assert(output.find("ignore_id,123ABC\r\n") != std::string::npos);
  assert(output.find("follow_id,654321\r\n") != std::string::npos);
  assert(output.find("config_m1_nmea_t,1\r\n") != std::string::npos);
  assert(output.find("nmea_t,01\r\n") != std::string::npos);
  assert(output.find("config_m1_nmea_g,1\r\n") != std::string::npos);
  assert(output.find("nmea_g,01\r\n") != std::string::npos);
  assert(output.find("nmea_s,0A\r\n") != std::string::npos);
  assert(output.find("$PSRFS,ERR,READ_ONLY*") != std::string::npos);
  assert(output.find("IGC") == std::string::npos);
  runtime.writable = true;
  output.clear();
  M1Config_respond(parse("PSRFS,?"), runtime, collect, &output);
  assert(output.find("READ_ONLY") == std::string::npos);
  assert(output.find("config_transaction,1\r\n") != std::string::npos);
  runtime.writable = false;
  output.clear();
  M1Config_respond(parse("PSRFS,0,tx_power,?"), runtime, collect, &output);
  assert(output == "$PSRFS,0,tx_power,2*46\r\n");
  output.clear();
  M1Config_respond(parse("PSRFS,0,nmea_p,?"), runtime, collect, &output);
  assert(output.find("$PSRFS,ERR,UNSUPPORTED*") == 0);
  output.clear();
  M1Config_respond(parse("PSRFS,1,0123456789ABCDEF0123456789ABCDEF"),
                   runtime, collect, &output);
  assert(output.find("$PSRFS,ERR,UNSUPPORTED*") == 0);
  assert(output.find("0123456789ABCDEF") == std::string::npos);
  output.clear();
  M1Config_respond(parse("PSRFS,0,tx_power,0"), runtime, collect, &output);
  assert(output.find("$PSRFS,ERR,READ_ONLY*") == 0);
  output.clear();
  M1Config_respond(parse("PSRFC,SAV"), runtime, collect, &output);
  assert(output.find("$PSRFC,ERR,READ_ONLY*") == 0);
  assert(!memcmp(&runtime, &original, sizeof(runtime)));

  M1SettingsEffective effective = {};
  effective.protocol = RF_PROTOCOL_LEGACY;
  effective.alternate = RF_PROTOCOL_FANET;
  effective.band = 1;
  effective.aircraft = 7;
  effective.expire = 5;
  effective.pflaa_cs = 1;
  effective.identity = {2, 0};
  M1SettingsEffective candidate;
  M1ConfigStage stage = {};
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,protocol,5"), 1, 100) ==
         M1_CONFIG_STAGE_INVALID);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,4"), 1, 100) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,protocol,5"), 1, 100) ==
         M1_CONFIG_STAGE_OK);
  assert(!M1Config_stage_apply(stage, 1, 100, effective, &candidate));
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,altprotocol,7"), 2, 101) ==
         M1_CONFIG_STAGE_BUSY);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,altprotocol,7"), 1, 102) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,aircraft_id,ABCDEF"), 1, 103) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,gn_to_gp,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 104, effective, &candidate));
  assert(candidate.protocol == RF_PROTOCOL_FANET && candidate.alternate == RF_PROTOCOL_LEGACY);
  assert(candidate.identity.aircraft_id == 0xabcdef);
  assert(candidate.gn_to_gp == 1 && effective.gn_to_gp == 0);
  assert(effective.protocol == RF_PROTOCOL_LEGACY && effective.alternate == RF_PROTOCOL_FANET);
  TextInput file = {"SoftRF,1\nprotocol,7 # preserve\naltprotocol,5\nband,1\n"
                    "acft_type,7\ntx_power,2\n# other settings\n"};
  std::string rewritten;
  assert(M1Settings_rewrite(TextInput::read, &file, TextInput::write, &rewritten,
                            stage.values));
  assert(rewritten.find("protocol,5 # preserve\n") != std::string::npos);
  assert(rewritten.find("# other settings\n") != std::string::npos);
  assert(rewritten.find("aircraft_id,ABCDEF\n") != std::string::npos);
  assert(rewritten.find("gn_to_gp,1\n") != std::string::npos);
  TextInput verify = {rewritten};
  M1SettingsDocument document;
  assert(M1Settings_read_document(&document, TextInput::read, &verify) ==
         M1_SETTINGS_READ_OK);
  M1SettingsEffective file_values = effective;
  bool unsupported = false;
  assert(M1Settings_apply(&document, &file_values, &unsupported));
  assert(file_values.protocol == candidate.protocol &&
         file_values.alternate == candidate.alternate &&
         file_values.identity.aircraft_id == candidate.identity.aircraft_id &&
         file_values.gn_to_gp == 1);
  FakeEEPROM storage;
  assert(M1Backup_save(storage.io(), 768, effective));
  unsigned slot;
  uint32_t sequence;
  M1SettingsEffective recovered;
  FakeEEPROM interrupted = storage;
  interrupted.fail_at = interrupted.writes + 5;
  assert(!M1Backup_save(interrupted.io(), 768, candidate));
  assert(M1Backup_load(interrupted.io(), 768, &recovered, &slot, &sequence));
  assert(recovered.protocol == RF_PROTOCOL_LEGACY && recovered.alternate == RF_PROTOCOL_FANET);
  assert(M1Backup_save(storage.io(), 768, candidate));
  assert(M1Backup_load(storage.io(), 768, &recovered, &slot, &sequence));
  assert(recovered.protocol == RF_PROTOCOL_FANET && recovered.alternate == RF_PROTOCOL_LEGACY);
  assert(recovered.identity.aircraft_id == 0xabcdef);
  assert(recovered.gn_to_gp == 1);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,3"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea_out,5"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,gdl90,5"), 1, 106) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,d1090,4"), 1, 107) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 107, effective, &candidate));
  assert(candidate.nmea_out == 0 && candidate.gdl90 == 5 && candidate.d1090 == 4);
  assert(M1Backup_save(storage.io(), 768, candidate));
  assert(M1Backup_load(storage.io(), 768, &recovered, &slot, &sequence));
  assert(recovered.gdl90 == 5 && recovered.d1090 == 4 && recovered.nmea_out == 0);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,power_save,1"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 105, effective, &candidate));
  assert(candidate.power_save == 1);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,ignore_id,123ABC"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 105, effective, &candidate));
  assert(candidate.ignore_id == 0x123abc && effective.ignore_id == 0);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,follow_id,654321"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 105, effective, &candidate));
  assert(candidate.follow_id == 0x654321 && effective.follow_id == 0);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea_t,01"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 105, effective, &candidate));
  assert(candidate.nmea_l == 1 && effective.nmea_l == 0);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea_g,01"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 105, effective, &candidate));
  assert(candidate.nmea_g == 1 && effective.nmea_g == 0);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea_s,0A"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 105, effective, &candidate));
  assert(candidate.nmea_s == 0x0a && effective.nmea_s == 0);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,3"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea2_g,01"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea2_t,01"), 1, 106) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea2_s,0A"), 1, 107) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 107, effective, &candidate));
  assert(candidate.nmea2.gnss == 1 && candidate.nmea2.traffic == 1 &&
         candidate.nmea2.sensor == 0x0a && effective.nmea2.sensor == 0);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea_s,40"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(!M1Config_stage_apply(stage, 1, 105, effective, &candidate));
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea_t,04"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(!M1Config_stage_apply(stage, 1, 105, effective, &candidate));
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,3"), 1, 104) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,viewmode,6"), 1, 105) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,rotate,3"), 1, 106) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,team,00ABCD"), 1, 107) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_apply(stage, 1, 107, effective, &candidate));
  assert(candidate.viewmode == 7 && candidate.rotate == 3 && candidate.team == 0xabcd);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 0) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,tx_power,0"), 1, 1) ==
         M1_CONFIG_STAGE_OK);
  assert(!M1Config_stage_apply(stage, 2, 103, effective, &candidate));
  assert(!M1Config_stage_apply(stage, 1, 30002, effective, &candidate));
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 30002) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,nmea_p,01"), 1, 30003) ==
         M1_CONFIG_STAGE_INVALID);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,tx_power,0"), 1, 30004) ==
         M1_CONFIG_STAGE_INVALID);
  assert(!M1Config_stage_apply(stage, 1, 30004, effective, &candidate));
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 0) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,1,tx_power,0"), 1, 0) ==
         M1_CONFIG_STAGE_INVALID);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,1"), 1, 0) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,tx_power,9"), 1, 0) ==
         M1_CONFIG_STAGE_INVALID);
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,2"), 1, 0) ==
         M1_CONFIG_STAGE_OK);
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,tx_power,0"), 1, 1) ==
         M1_CONFIG_STAGE_OK);
  assert(!M1Config_stage_apply(stage, 1, 2, effective, &candidate));
  assert(M1Config_stage_write(&stage, parse("PSRFS,0,tx_power,0"), 1, 3) ==
         M1_CONFIG_STAGE_INVALID);
  assert(!M1Config_stage_apply(stage, 1, 4, effective, &candidate));
  M1Config_stage_reset(&stage);
  assert(M1Config_stage_begin(&stage, parse("PSRFS,0,txn_count,255"), 1, 0) ==
         M1_CONFIG_STAGE_INVALID);
}
