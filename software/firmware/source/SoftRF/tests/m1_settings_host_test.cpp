#include <cassert>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include "../src/platform/M1Settings.h"
#include "../src/platform/M1SettingsRewrite.h"
#include "../src/platform/M1SettingsEditor.h"
#include "../src/platform/M1SettingsTransaction.h"
#include "../src/platform/M1Backup.h"
#include "../src/platform/M1Identity.h"
#include "../src/platform/M1BluetoothPower.h"
#include "../src/platform/M1Traffic.h"
#include "../src/platform/M1NMEA.h"

struct FakeEEPROM {
  std::vector<uint8_t> bytes = std::vector<uint8_t>(1024, 0xff);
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

struct BackupPayload {
  uint8_t protocol;
  uint8_t power;
  uint8_t display;
};

struct TrafficSample {
  uint32_t addr;
  float distance;
  int8_t alarm_level;
};

struct TrafficSource {
  uint8_t protocol;
  uint32_t timestamp;
  bool m1_target_relayed;
  bool m1_target_tisb_known;
  bool m1_target_tisb;
};

struct Input {
  std::string text;
  size_t position;
  size_t fail_at;
};

static int read_byte(void *context)
{
  Input *in = static_cast<Input *>(context);
  if (in->position == in->fail_at) return -2;
  if (in->position == in->text.size()) return -1;
  return static_cast<unsigned char>(in->text[in->position++]);
}

static bool append_bytes(void *context, const char *bytes, size_t count)
{
  static_cast<std::string *>(context)->append(bytes, count);
  return true;
}

static bool reject_bytes(void *, const char *, size_t)
{
  return false;
}

static std::string nmea_sentence(const std::string &body)
{
  unsigned checksum = 0;
  for (char c : body) checksum ^= (uint8_t)c;
  char suffix[8];
  snprintf(suffix, sizeof(suffix), "*%02X\r", checksum);
  return "$" + body + suffix;
}

static M1SettingsDocument document(const std::string &text)
{
  Input input = {text, 0, static_cast<size_t>(-1)};
  M1SettingsDocument result;
  assert(M1Settings_read_document(&result, read_byte, &input) == M1_SETTINGS_READ_OK);
  return result;
}

static M1SettingsEffective defaults()
{
  M1SettingsEffective values = {};
  values.protocol = RF_PROTOCOL_OGNTP;
  values.alternate = RF_MULTI_DISABLED;
  values.band = 1;
  values.aircraft = 1;
  values.expire = 5;
  values.pflaa_cs = 1;
  values.identity = {2, 0};
  return values;
}

struct FakeDirEntry {};
struct FakeFile {
  std::string name;
  bool present;
  bool regular;
  explicit operator bool() const { return present; }
  bool isFile() const { return regular; }
  size_t getName(char *out, size_t size) const {
    if (name.empty() || name.size() >= size) return 0;
    memcpy(out, name.c_str(), name.size() + 1);
    return name.size();
  }
  void close() {}
};
struct FakeRoot {
  std::vector<FakeFile> files;
  size_t next = 0, raw = 0;
  size_t stop_at = static_cast<size_t>(-1);
  bool read_error = false, seek_error = false;
  explicit operator bool() const { return true; }
  bool isDir() const { return true; }
  FakeFile openNextFile() {
    if (next == stop_at || next == files.size()) return {"", false, false};
    return files[next++];
  }
  int getError() const { return 0; }
  bool seekSet(int) { raw = 0; return !seek_error; }
  int readDir(FakeDirEntry *) {
    if (read_error) return -1;
    if (raw == files.size()) return 0;
    ++raw;
    return 32;
  }
};

struct FakeTransaction {
  int failure, step;
  bool fail_after;
  bool original, temporary, backup, installed;
  FakeTransaction(int fail, bool after)
      : failure(fail), step(0), fail_after(after), original(true),
        temporary(false), backup(false), installed(false) {}
  bool operation(bool &target, bool value) {
    bool fail = step++ == failure;
    if (fail && !fail_after) return false;
    target = value;
    return !fail;
  }
  bool create_candidate() { return operation(temporary, true); }
  bool verify_candidate() { bool dummy = false; return operation(dummy, true); }
  bool backup_original() {
    bool fail = step++ == failure;
    if (fail && !fail_after) return false;
    original = false;
    backup = true;
    return !fail;
  }
  bool install_candidate() {
    bool fail = step++ == failure;
    if (fail && !fail_after) return false;
    temporary = false;
    installed = true;
    return !fail;
  }
  bool verify_installed() { bool dummy = false; return operation(dummy, true); }
  bool remove_backup() { return operation(backup, false); }
};

int main(int argc, char **argv)
{
  for (const char *talker : {"GN", "GA", "GL", "GP"}) {
    for (const char *type : {"RMC", "GGA"}) {
      for (const char *ending : {"", "\n", "\r\n"}) {
        std::string sentence = nmea_sentence(std::string(talker) + type + ",123,A");
        sentence.pop_back();
        sentence += ending;
        std::string expected = nmea_sentence(std::string("GP") + type + ",123,A");
        expected.pop_back();
        expected += ending;
        assert(M1NMEA_to_gp(reinterpret_cast<uint8_t *>(&sentence[0]), sentence.size()));
        assert(sentence == expected);
      }
    }
  }
  std::string corrupt = nmea_sentence("GNRMC,123,A");
  corrupt[4] = 'X';
  const std::string unchanged = corrupt;
  assert(!M1NMEA_to_gp(reinterpret_cast<uint8_t *>(&corrupt[0]), corrupt.size()));
  assert(corrupt == unchanged);
  std::string proprietary = nmea_sentence("PGRMZ,123,f,3");
  assert(!M1NMEA_to_gp(reinterpret_cast<uint8_t *>(&proprietary[0]), proprietary.size()));
  std::string malformed_sentence = nmea_sentence("G?RMC,123,A");
  const std::string original_malformed = malformed_sentence;
  assert(!M1NMEA_to_gp(reinterpret_cast<uint8_t *>(&malformed_sentence[0]), malformed_sentence.size()));
  assert(malformed_sentence == original_malformed);
  std::string truncated = nmea_sentence("GNRMC,123,A");
  const std::string original_truncated = truncated;
  assert(!M1NMEA_to_gp(reinterpret_cast<uint8_t *>(&truncated[0]), 8));
  assert(truncated == original_truncated);
  assert(!M1NMEA_to_gp(NULL, 0));
  if (argc > 1) {
    std::ifstream file(argv[1], std::ios::binary);
    assert(file.good());
    std::string source((std::istreambuf_iterator<char>(file)),
                       std::istreambuf_iterator<char>());
    assert(!file.bad());
    M1SettingsDocument original_document = document(source);
    M1SettingsEffective original = defaults();
    bool unsupported = false;
    assert(M1Settings_apply(&original_document, &original, &unsupported));
    M1SettingsEditor device_editor;
    M1Editor_begin(&device_editor, original);
    M1Editor_change(&device_editor, true);
    M1SettingsValues device_changes;
    assert(M1Editor_changes(device_editor, &device_changes));
    Input input = {source, 0, static_cast<size_t>(-1)};
    std::string candidate;
    assert(M1Settings_rewrite(read_byte, &input, append_bytes, &candidate,
                              device_changes));
    M1SettingsDocument candidate_document = document(candidate);
    M1SettingsEffective candidate_values = defaults();
    assert(M1Settings_apply(&candidate_document, &candidate_values, &unsupported));
    assert(candidate_values.aircraft == device_editor.edited.aircraft);
    assert(candidate_values.txpower == original.txpower);
    assert(candidate_values.identity.aircraft_id == original.identity.aircraft_id);
  }

  for (int failure = 0; failure < 6; ++failure) {
    for (int after = 0; after <= 1; ++after) {
      FakeTransaction transaction(failure, after != 0);
      assert(!M1Settings_commit(transaction));
      assert(transaction.original || transaction.backup || transaction.installed);
      if (!transaction.original && !transaction.installed)
        assert(transaction.backup);
      if (!transaction.original && !transaction.backup)
        assert(transaction.installed);
      if (!transaction.original && !transaction.installed)
        assert(transaction.temporary || transaction.backup);
    }
  }
  FakeTransaction success(-1, false);
  assert(M1Settings_commit(success));
  assert(success.installed && !success.backup && !success.temporary);

  M1SettingsEffective initial = defaults();
  initial.identity.aircraft_id = 0x123456;
  M1SettingsEditor editor;
  M1Editor_begin(&editor, initial);
  assert(editor.page == M1_EDIT_AIRCRAFT);
  M1SettingsValues editor_changes;
  assert(M1Editor_changes(editor, &editor_changes));
  for (unsigned i = 0; i < M1_KEY_COUNT; ++i)
    assert(!M1Settings_has(&editor_changes, (M1SettingKey)i));
  const M1EditorPage protocol_pages[] = {M1_EDIT_PROTOCOL, M1_EDIT_ALTERNATE};
  for (M1EditorPage page : protocol_pages) {
    size_t count = 0;
    const M1EditorOption *options = M1Editor_options(page, &count);
    for (size_t i = 0; i < count; ++i) {
      long stored;
      uint8_t restored;
      assert(M1Settings_protocol_to_file(options[i].value, page == M1_EDIT_ALTERNATE, &stored));
      assert(M1Settings_protocol_from_file(stored, page == M1_EDIT_ALTERNATE, &restored));
      assert(restored == options[i].value);
    }
  }
  editor.page = M1_EDIT_AIRCRAFT;
  M1Editor_change(&editor, true);
  assert(editor.edited.aircraft == 2);
  editor.page = M1_EDIT_ID_1;
  M1Editor_change(&editor, false);
  assert(editor.edited.identity.aircraft_id == 0x023456);
  M1Editor_change(&editor, false);
  assert(editor.edited.identity.aircraft_id == 0xF23456);
  assert(M1Editor_changes(editor, &editor_changes));
  assert(M1Settings_has(&editor_changes, M1_AIRCRAFT));
  assert(editor_changes.values[M1_AIRCRAFT] == 2);
  assert(M1Settings_has(&editor_changes, M1_AIRCRAFT_ID));
  assert(editor_changes.values[M1_AIRCRAFT_ID] == 0xF23456);
  assert(!M1Settings_has(&editor_changes, M1_TXPOWER));
  editor.edited.alternate = editor.edited.protocol;
  assert(!M1Editor_changes(editor, &editor_changes));
  editor.page = M1_EDIT_ID_6;
  M1Editor_next_page(&editor);
  assert(editor.page == M1_EDIT_DECISION);
  M1Editor_next_page(&editor);
  assert(editor.page == M1_EDIT_AIRCRAFT);

  M1SettingsValues edits = {};
  M1Settings_mark(&edits, M1_PROTOCOL);
  edits.values[M1_PROTOCOL] = 5;
  M1Settings_mark(&edits, M1_AIRCRAFT_ID);
  edits.values[M1_AIRCRAFT_ID] = 0xabcdef;
  Input rewrite_input = {"# keep\r\nprotocol,7  # old\r\nunknown,text", 0,
                         static_cast<size_t>(-1)};
  std::string rewritten;
  assert(M1Settings_rewrite(read_byte, &rewrite_input, append_bytes, &rewritten,
                            edits));
  assert(rewritten == "# keep\r\nprotocol,5  # old\r\nunknown,text\n"
                      "aircraft_id,ABCDEF\n");
  rewrite_input = {"protocol,7\nprotocol,5\n", 0, static_cast<size_t>(-1)};
  rewritten.clear();
  assert(!M1Settings_rewrite(read_byte, &rewrite_input, append_bytes, &rewritten,
                             edits));
  rewrite_input = {"protocol,7\n", 0, 4};
  rewritten.clear();
  assert(!M1Settings_rewrite(read_byte, &rewrite_input, append_bytes, &rewritten,
                             edits));
  rewrite_input = {"protocol,7\n", 0, static_cast<size_t>(-1)};
  assert(!M1Settings_rewrite(read_byte, &rewrite_input, reject_bytes, NULL, edits));

  const std::string source = "SoftRF,1\r\nprotocol,7\r\nband,1\r\n"
                             "acft_type,7\r\ntx_power,2 # keep\r\n"
                             "aircraft_id,123456\r\n";
  M1SettingsDocument source_doc = document(source);
  M1SettingsEffective loaded = defaults();
  bool source_unsupported = false;
  assert(M1Settings_apply(&source_doc, &loaded, &source_unsupported));
  M1Editor_begin(&editor, loaded);
  M1Editor_change(&editor, true);
  editor.page = M1_EDIT_ID_6;
  M1Editor_change(&editor, true);
  assert(M1Editor_changes(editor, &editor_changes));
  rewrite_input = {source, 0, static_cast<size_t>(-1)};
  rewritten.clear();
  assert(M1Settings_rewrite(read_byte, &rewrite_input, append_bytes, &rewritten,
                            editor_changes));
  assert(rewritten.find("tx_power,2 # keep\r\n") != std::string::npos);
  M1SettingsDocument saved_doc = document(rewritten);
  M1SettingsEffective reloaded = defaults();
  assert(M1Settings_apply(&saved_doc, &reloaded, &source_unsupported));
  assert(reloaded.aircraft == editor.edited.aircraft);
  assert(reloaded.identity.aircraft_id == editor.edited.identity.aircraft_id);
  assert(reloaded.txpower == loaded.txpower);

  assert(!M1Traffic_ignored(0, 0, RF_PROTOCOL_LEGACY));
  assert(!M1Traffic_ignored(0, 0xabcdef, RF_PROTOCOL_LEGACY));
  assert(!M1Traffic_ignored(0xabcdef, 0x123456, RF_PROTOCOL_LEGACY));
  assert(M1Traffic_ignored(0xabcdef, 0xabcdef, RF_PROTOCOL_LEGACY));
  assert(!M1Traffic_ignored(0xabcdef, 0xabcdef, RF_PROTOCOL_FANET));
  TrafficSource direct = {RF_PROTOCOL_LEGACY, 100, false, false, false};
  TrafficSource adsb = {RF_PROTOCOL_ADSB_UAT, 105, false, true, false};
  TrafficSource tisb = {RF_PROTOCOL_ADSB_UAT, 105, false, true, true};
  TrafficSource unknown = {RF_PROTOCOL_ADSB_1090, 105, false, false, false};
  TrafficSource relay = {RF_PROTOCOL_LEGACY, 105, true, false, false};
  TrafficSource fanet = {RF_PROTOCOL_FANET, 105, false, false, false};
  assert(!M1Traffic_accept_update(direct, adsb, 105, 30));
  assert(!M1Traffic_accept_update(direct, unknown, 105, 30));
  assert(M1Traffic_accept_update(direct, adsb, 106, 30));
  direct.m1_target_relayed = true;
  assert(M1Traffic_accept_update(direct, adsb, 105, 30));
  assert(!M1Traffic_accept_update(adsb, relay, 110, 30));
  assert(M1Traffic_accept_update(adsb, relay, 136, 30));
  assert(!M1Traffic_accept_update(adsb, tisb, 110, 30));
  assert(M1Traffic_accept_update(tisb, adsb, 110, 30));
  assert(M1Traffic_accept_update(unknown, tisb, 110, 30));
  assert(M1Traffic_accept_update(adsb, unknown, 110, 30));
  assert(M1Traffic_accept_update(fanet, adsb, 105, 30));
  assert(M1Traffic_accept_update(adsb, fanet, 105, 30));
  direct.timestamp = 0xfffffffeu;
  direct.m1_target_relayed = false;
  assert(!M1Traffic_accept_update(direct, adsb, 2, 30));
  assert(M1Traffic_accept_update(direct, adsb, 4, 30));
  assert(M1NMEA_basic_gnss((const uint8_t *)"$GNGGA,1", 8));
  assert(M1NMEA_basic_gnss((const uint8_t *)"$GPRMC,1", 8));
  assert(!M1NMEA_basic_gnss((const uint8_t *)"$GPGSA,1", 8));
  assert(!M1NMEA_basic_gnss((const uint8_t *)"$GPGSV,1", 8));
  assert(!M1NMEA_basic_gnss((const uint8_t *)"$GPRMC", 6));
  assert(!M1NMEA_basic_gnss(NULL, 0));
  uint8_t sensor_mask = 0xff;
  assert(M1NMEA_sensor_restore(0, 0, true, &sensor_mask) && sensor_mask == 0x0b);
  assert(M1NMEA_sensor_restore(0, 0, false, &sensor_mask) && sensor_mask == 0);
  assert(M1NMEA_sensor_restore(M1_NMEA_SENSOR_MARKER, 0x08, true, &sensor_mask) &&
         sensor_mask == 0x08);
  assert(M1NMEA_sensor_restore(M1_NMEA_SENSOR_MARKER, 0, false, &sensor_mask) &&
         sensor_mask == 0);
  assert(!M1NMEA_sensor_restore(1, 0, false, &sensor_mask));
  assert(!M1NMEA_sensor_restore(0, 1, true, &sensor_mask));
  assert(!M1NMEA_sensor_restore(M1_NMEA_SENSOR_MARKER, 0x40, true, &sensor_mask));
  assert(!M1NMEA_sensor_restore(M1_NMEA_SENSOR_MARKER, 1, false, &sensor_mask));
  TrafficSample traffic[] = {{1, 200, 0}, {2, 500, 0}, {3, 300, 1}};
  TrafficSample target = {0x123abc, 1000, 0};
  assert(M1Traffic_follow_slot(traffic, 3, target, target.addr) == 1);
  traffic[1] = target;
  TrafficSample ordinary = {4, 100, 0};
  assert(M1Traffic_follow_slot(traffic, 3, ordinary, target.addr) == 0);
  traffic[0].alarm_level = 2;
  traffic[2].alarm_level = 2;
  TrafficSample alarm = {4, 1000, 1};
  assert(M1Traffic_follow_slot(traffic, 3, alarm, target.addr) == 1);
  traffic[1] = {2, 500, 1};
  assert(M1Traffic_follow_slot(traffic, 3, target, target.addr) == -1);
  assert(M1Traffic_export_followed(0x123abc, 0x123abc, 99000));
  assert(!M1Traffic_export_followed(0x123abc, 0x123abc, 99001));
  assert(!M1Traffic_export_followed(0, 0, 0));
  traffic[0] = {1, 200, 0};
  traffic[1] = target;
  traffic[2] = {3, 300, 1};
  int order[3];
  M1Traffic_export_order(traffic, 3, target.addr, order);
  assert(order[0] == 2 && order[1] == 1 && order[2] == 0);
  M1Traffic_export_order(traffic, 3, 0, order);
  assert(order[0] == 0 && order[1] == 1 && order[2] == 2);
  uint32_t last_active = 0;
  assert(!M1BluetoothPower_expired(600000, false, &last_active));
  assert(M1BluetoothPower_expired(600001, false, &last_active));
  assert(!M1BluetoothPower_expired(600001, true, &last_active));
  assert(last_active == 600001);
  assert(!M1BluetoothPower_expired(1200001, false, &last_active));
  assert(M1BluetoothPower_expired(1200002, false, &last_active));
  last_active = 0xfffffff0u;
  assert(!M1BluetoothPower_expired(0x10u, false, &last_active));

  assert(M1Identity_device_id(0x12345678) == 0x00845678);
  assert(M1Identity_device_id(0xffffffff) == 0x008fffff);
  assert(M1Identity_device_id(0) == 0x00800000);
  assert(M1Identity_fanet_vendor(0x00845678) == 0x84);
  M1IdentitySettings identity = {2, 0};
  assert(M1Identity_initial(identity, 0x00845678, false) == 0x00845678);
  identity = {5, 0};
  assert(M1Identity_initial(identity, 0x00845678, false) == 0x00875678);
  identity = {1, 0xabcdef};
  assert(M1Identity_initial(identity, 0x00845678, false) == 0xabcdef);
  assert(M1Identity_initial(identity, 0x00845678, true) == 0);
  identity = {7, 0};
  assert(M1Identity_initial(identity, 0x00845678, false) == 0x00845678);
  assert(M1Identity_radio_type(5, false) == 2);
  assert(M1Identity_radio_type(7, true) == 3);
  assert((M1Identity_random(0, 12345) & 0xff0000) == 0x8e0000);
  assert((M1Identity_random(3, 12345) & 0xff0000) == 0x8f0000);
  FakeEEPROM eeprom;
  BackupPayload original = {7, 2, 1}, changed = {5, 1, 2}, restored;
  unsigned slot;
  uint32_t sequence;
  assert(!M1Backup_load(eeprom.io(), 768, &restored, &slot, &sequence));
  assert(M1Backup_save(eeprom.io(), 768, original));
  assert(M1Backup_load(eeprom.io(), 768, &restored, &slot, &sequence));
  assert(!memcmp(&restored, &original, sizeof(original)) && sequence == 1);
  size_t written = eeprom.writes;
  assert(M1Backup_save(eeprom.io(), 768, original) && eeprom.writes == written);
  FakeEEPROM baseline = eeprom;
  for (size_t failure = 0; failure < sizeof(BackupPayload) + 16; ++failure) {
    FakeEEPROM interrupted = baseline;
    interrupted.fail_at = interrupted.writes + failure;
    assert(!M1Backup_save(interrupted.io(), 768, changed));
    assert(M1Backup_load(interrupted.io(), 768, &restored, &slot, &sequence));
    assert(!memcmp(&restored, &original, sizeof(original)) && sequence == 1);
  }
  assert(M1Backup_save(eeprom.io(), 768, changed));
  assert(M1Backup_load(eeprom.io(), 768, &restored, &slot, &sequence));
  assert(!memcmp(&restored, &changed, sizeof(changed)) && sequence == 2);
  eeprom.bytes[768 + slot * (sizeof(BackupPayload) + 12) + 8] ^= 1;
  assert(M1Backup_load(eeprom.io(), 768, &restored, &slot, &sequence));
  assert(!memcmp(&restored, &original, sizeof(original)) && sequence == 1);
  assert(!M1Backup_save(eeprom.io(), 1020, changed));

  FakeEEPROM fork;
  const uint8_t fork_magic[] = {0xbe, 0xca, 0xde, 0xfa};
  memcpy(fork.bytes.data(), fork_magic, sizeof(fork_magic));
  const char fork_settings[] = "md16\npc7\nap0\nbd1\nat7\ntx2\nim1\naiABCDEF\nvm7\nii123ABC\nfi654321\n";
  memcpy(fork.bytes.data() + 4, fork_settings, sizeof(fork_settings));
  M1SettingsDocument imported;
  assert(M1Settings_read_fork_eeprom(&imported, FakeEEPROM::read, &fork, fork.bytes.size()));
  M1SettingsEffective imported_values = defaults();
  bool imported_unsupported = false;
  assert(M1Settings_apply(&imported, &imported_values, &imported_unsupported));
  assert(!imported_unsupported && imported_values.mode == 0);
  assert(imported_values.protocol == RF_PROTOCOL_LEGACY);
  assert(imported_values.aircraft == 7 && imported_values.txpower == 0);
  assert(imported_values.identity.method == 1 && imported_values.identity.aircraft_id == 0xabcdef);
  assert(imported_values.viewmode == 6);
  assert(imported_values.ignore_id == 0x123abc);
  assert(imported_values.follow_id == 0x654321);
  auto fork_original = fork.bytes;
  assert(M1Backup_save(fork.io(), 768, original));
  assert(memcmp(fork.bytes.data(), fork_original.data(), 768) == 0);
  const char unsupported_settings[] = "pc7\nbd1\nat7\ntx2\nzz123\n";
  memcpy(fork.bytes.data() + 4, unsupported_settings, sizeof(unsupported_settings));
  assert(M1Settings_read_fork_eeprom(&imported, FakeEEPROM::read, &fork, fork.bytes.size()));
  imported_values = defaults();
  assert(!M1Settings_apply(&imported, &imported_values, &imported_unsupported));
  assert(imported_unsupported);
  const char duplicate_settings[] = "pc7\npc1\nbd1\nat7\ntx2\n";
  memcpy(fork.bytes.data() + 4, duplicate_settings, sizeof(duplicate_settings));
  assert(M1Settings_read_fork_eeprom(&imported, FakeEEPROM::read, &fork, fork.bytes.size()));
  assert(imported.invalid);
  const char invalid_mode[] = "md32\npc7\nbd1\nat7\ntx2\n";
  memcpy(fork.bytes.data() + 4, invalid_mode, sizeof(invalid_mode));
  assert(M1Settings_read_fork_eeprom(&imported, FakeEEPROM::read, &fork, fork.bytes.size()));
  assert(imported.invalid);
  const char incomplete[] = "pc7";
  memcpy(fork.bytes.data() + 4, incomplete, sizeof(incomplete));
  assert(!M1Settings_read_fork_eeprom(&imported, FakeEEPROM::read, &fork, fork.bytes.size()));
  memset(fork.bytes.data() + 4, 'x', 764);
  assert(!M1Settings_read_fork_eeprom(&imported, FakeEEPROM::read, &fork, fork.bytes.size()));
  fork.bytes[0] = 0;
  assert(!M1Settings_read_fork_eeprom(&imported, FakeEEPROM::read, &fork, fork.bytes.size()));
  assert(!M1Settings_read_fork_eeprom(&imported, FakeEEPROM::read, &fork, 767));

  M1SettingKey key = M1_VERSION;
  long value = -1;
  assert(M1Settings_parse_line("SoftRF,1 # version", &key, &value) == M1_SETTING_KNOWN);
  assert(key == M1_VERSION && value == 1);
  assert(M1Settings_parse_line("nmea_t,0D", &key, &value) == M1_SETTING_KNOWN);
  assert(key == M1_NMEA_T && value == 13);
  assert(M1Settings_parse_line("ignore_id,ABCDEF", &key, &value) == M1_SETTING_KNOWN);
  assert(key == M1_IGNORE_ID && value == 0xabcdef);
  assert(M1Settings_parse_line("ignore_id,1000000", &key, &value) == M1_SETTING_INVALID);
  assert(M1Settings_parse_line("follow_id,654321", &key, &value) == M1_SETTING_KNOWN);
  assert(key == M1_FOLLOW_ID && value == 0x654321);
  assert(M1Settings_parse_line("rfc,-30\r\n", &key, &value) == M1_SETTING_KNOWN);
  assert(key == M1_RFC && value == -30);
  assert(M1Settings_parse_line("rfc,-31", &key, &value) == M1_SETTING_INVALID);
  assert(M1Settings_parse_line("tx_power,2x", &key, &value) == M1_SETTING_INVALID);
  assert(M1Settings_parse_line("tx_power,2 junk", &key, &value) == M1_SETTING_INVALID);
  assert(M1Settings_parse_line("  tx_power,2 # full", &key, &value) == M1_SETTING_KNOWN);
  assert(key == M1_TXPOWER && value == 2);
  assert(M1Settings_parse_line("SoftRF,2", &key, &value) == M1_SETTING_INVALID);
  assert(M1Settings_parse_line("unknown,123", &key, &value) == M1_SETTING_UNKNOWN);
  assert(M1Settings_parse_line("# comment", &key, &value) == M1_SETTING_COMMENT);
  assert(M1Settings_parse_line("missing-comma", &key, &value) == M1_SETTING_INVALID);
  M1SettingsValues settings = {};
  assert(M1Settings_collect_line(&settings, "SoftRF,1") == M1_SETTING_KNOWN);
  assert(M1Settings_has(&settings, M1_VERSION));
  assert(M1Settings_collect_line(&settings, "SoftRF,1") == M1_SETTING_INVALID);
  assert(M1Settings_collect_line(&settings, "unsupported,3") == M1_SETTING_UNKNOWN);
  assert(!M1Settings_has(&settings, M1_PROTOCOL));
  char line[64];
  assert(M1Settings_update_line("tx_power,2 # full\r\n", M1_TXPOWER, 0,
                               line, sizeof(line)));
  assert(strcmp(line, "tx_power,0 # full\r\n") == 0);
  assert(M1Settings_update_line("nmea_t,01 # traffic\n", M1_NMEA_T, 13,
                               line, sizeof(line)));
  assert(strcmp(line, "nmea_t,D # traffic\n") == 0);
  assert(!M1Settings_update_line("tx_power,2", M1_PROTOCOL, 1, line, sizeof(line)));
  assert(!M1Settings_update_line("tx_power,2", M1_TXPOWER, 1, line, 4));

  const long file_values[] = {1, 2, 5, 7, 8};
  for (long original : file_values) {
    uint8_t protocol;
    long round_trip;
    assert(M1Settings_protocol_from_file(original, false, &protocol));
    assert(M1Settings_protocol_to_file(protocol, false, &round_trip));
    assert(round_trip == original);
  }
  uint8_t protocol;
  long file_value;
  assert(!M1Settings_protocol_from_file(6, false, &protocol));
  assert(M1Settings_protocol_from_file(7, false, &protocol));
  assert(protocol == RF_PROTOCOL_LEGACY);
  assert(!M1Settings_protocol_from_file(0, false, &protocol));
  assert(M1Settings_protocol_from_file(0, true, &protocol));
  assert(protocol == RF_MULTI_DISABLED);
  assert(M1Settings_protocol_to_file(protocol, true, &file_value) && file_value == 0);
  assert(!M1Settings_protocol_to_file(protocol, false, &file_value));

  for (long original = 0; original <= 2; ++original) {
    uint8_t power;
    long round_trip;
    assert(M1Settings_power_from_file(original, &power));
    assert(power == 2 - original);
    assert(M1Settings_power_to_file(power, &round_trip) && round_trip == original);
  }
  assert(!M1Settings_power_from_file(3, &protocol));

  const std::string base = "SoftRF,1\r\nprotocol,7\r\nband,1\r\n"
                           "acft_type,7\r\ntx_power,2\r\n";
  M1SettingsDocument doc = document(base +
      "altprotocol,8\nflr_adsl,1\nrfc,-30\nvolume,0\n"
      "units,2\nzoom,3\nrotate,2\norientation,1\nadb,3\n"
      "epdidpref,2\nantighost,4\nteam,AB12CD\nid_method,1\naircraft_id,ABCDEF\n"
      "viewmode,6\n");
  M1SettingsEffective effective = defaults();
  bool unsupported = true;
  doc = document(base + "alarm,3\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.alarm == 3);

  doc = document(base +
      "altprotocol,8\nflr_adsl,1\nrfc,-30\nvolume,0\n"
      "units,2\nzoom,3\nrotate,2\norientation,1\nadb,3\n"
      "epdidpref,2\nantighost,4\nteam,AB12CD\nid_method,1\naircraft_id,ABCDEF\n"
      "viewmode,6\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.protocol == RF_PROTOCOL_LEGACY &&
         effective.alternate == RF_PROTOCOL_ADSL_860 && effective.combined == 1);
  assert(effective.band == 1 && effective.aircraft == 7 &&
         effective.txpower == 0 && effective.volume == 2);
  assert(effective.frequency_correction == -30 && effective.units == 2 &&
         effective.zoom == 3 && effective.rotate == 2 && effective.orientation == 1);
  assert(effective.adb == 3 && effective.idpref == 2 &&
         effective.antighost == 4 && effective.team == 0xAB12CD);
  assert(effective.identity.method == 1 && effective.identity.aircraft_id == 0xabcdef);
  assert(effective.viewmode == 7);
  for (uint8_t mode = 0; mode <= 7; ++mode)
    assert(M1Settings_viewmode(M1Settings_viewmode(mode)) == mode);
  doc = document(base + "nmea_g,00\nnmea_p,00\nnmea_t,00\nnmea_s,00\n"
                        "nmea_out2,0\nnmea2_g,00\ngdl90,0\nd1090,0\n"
                        "power_save,0\nbluetooth,2\n");
  effective = defaults();
  effective.nmea_g = effective.nmea_p = effective.nmea_l = effective.nmea_s = 1;
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(!effective.nmea_g && !effective.nmea_p && !effective.nmea_l &&
         !effective.nmea_s);

  doc = document(base + "nmea_out,5\ngdl90,5\nd1090,4\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.nmea_out == 0 && effective.gdl90 == 5 && effective.d1090 == 4);
  doc = document(base + "nmea_out,4\ngdl90,5\nd1090,0\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.nmea_out == 4 && effective.gdl90 == 5 && effective.d1090 == 0);
  doc = document(base + "nmea_out,4\ngdl90,0\nd1090,4\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.nmea_out == 0 && effective.gdl90 == 0 && effective.d1090 == 4);
  doc = document(base + "gdl90,0\nd1090,0\n");
  effective = defaults();
  effective.gdl90 = 5;
  effective.d1090 = 4;
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.gdl90 == 0 && effective.d1090 == 0);
  doc = document(base + "power_save,1\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.power_save == 1);
  doc = document(base + "ignore_id,123ABC\nfollow_id,654321\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.ignore_id == 0x123abc);
  assert(effective.follow_id == 0x654321);
  doc = document(base + "nmea_g,01\nnmea_t,01\nnmea_s,0A\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.nmea_g == 1 && effective.nmea_l == 1 && effective.nmea_s == 0x0a);
  doc = document(base + "nmea_out,5\nnmea_out2,4\nnmea2_g,01\n"
                        "nmea2_t,01\nnmea2_s,0A\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.nmea2.gnss == 1 && effective.nmea2.traffic == 1 &&
         effective.nmea2.sensor == 0x0a);
  assert(M1NMEA_secondary_destination(4, 5, 0, 0));
  assert(!M1NMEA_secondary_destination(0, 5, 0, 0));
  assert(!M1NMEA_secondary_destination(4, 4, 0, 0));
  assert(!M1NMEA_secondary_destination(4, 5, 4, 0));
  assert(!M1NMEA_secondary_destination(4, 5, 0, 4));
  assert(M1NMEA_secondary_selected(0x0a, M1_NMEA_SENSOR_LK8, 4, 5, 0, 0));
  assert(M1NMEA_secondary_selected(0x0a, M1_NMEA_SENSOR_WIND, 4, 5, 0, 0));
  assert(!M1NMEA_secondary_selected(0x0a, M1_NMEA_SENSOR_PGRMZ, 4, 5, 0, 0));
  assert(!M1NMEA_secondary_selected(0x0a, M1_NMEA_SENSOR_WIND, 4, 4, 0, 0));
  M1NMEASecondary restored_secondary = {};
  assert(M1NMEA_secondary_restore(0, 0, 0, 0, &restored_secondary));
  assert(!restored_secondary.gnss && !restored_secondary.traffic && !restored_secondary.sensor);
  assert(M1NMEA_secondary_restore(0xa5, 1, 1, 0x0a, &restored_secondary));
  assert(restored_secondary.gnss == 1 && restored_secondary.traffic == 1 && restored_secondary.sensor == 0x0a);
  assert(!M1NMEA_secondary_restore(0xa5, 2, 1, 0x0a, &restored_secondary));
  assert(!M1NMEA_secondary_restore(0, 1, 0, 0, &restored_secondary));
  assert(!M1NMEA_secondary_restore(1, 1, 1, 0x0a, &restored_secondary));
  doc = document(base + "nmea2_g,02\n");
  effective = defaults();
  assert(!M1Settings_apply(&doc, &effective, &unsupported) && unsupported);
  doc = document(base + "nmea2_t,02\n");
  effective = defaults();
  assert(!M1Settings_apply(&doc, &effective, &unsupported) && unsupported);
  doc = document(base + "nmea2_s,04\n");
  effective = defaults();
  assert(!M1Settings_apply(&doc, &effective, &unsupported) && unsupported);
  doc = document(base + "nmea_g,03\nnmea_t,03\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.nmea_g == 1 && effective.nmea_l == 1);
  const std::string supplied =
      "SoftRF,1\nmode,0\nprotocol,5\naltprotocol,7\nflr_adsl,0\n"
      "band,1\nacft_type,7\nid_method,5\naircraft_id,ABCDEF\n"
      "ignore_id,000000\nfollow_id,000000\nalarm,3\nhrange,27\n"
      "vrange,20\ntx_power,2\nvolume,2\npointer,2\nbluetooth,2\n"
      "baud_rate,0\nnmea_out,5\nnmea_g,03\nnmea_s,0A\nnmea_t,03\n"
      "nmea_e,00\nnmea_d,00\nnmea_p,00\nnmea_out2,4\nnmea2_g,00\n"
      "nmea2_s,00\nnmea2_t,00\nnmea2_e,00\nnmea2_d,00\nnmea2_p,00\n"
      "gdl90,0\nd1090,0\nrelay,0\nexpire,5\npflaa_cs,1\nstealth,0\n"
      "no_track,0\npower_save,0\npower_ext,0\nrfc,0\nalarmlog,0\n"
      "logflight,0\nloginterval,1\ncompflash,0\nigc_pilot,TEST PILOT\n"
      "igc_type,paramotor\nigc_reg,\nigc_cs,TEST\ngn_to_gp,0\n"
      "geoid,0\nleapsecs,18\nunits,0\nzoom,3\nrotate,0\n"
      "orientation,0\nadb,3\nepdidpref,0\nviewmode,6\nantighost,2\n"
      "team,000000\nfanet_name,TEST PILOT\nauto_sos,0\ndebug_flags,0\n";
  doc = document(supplied);
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.protocol == RF_PROTOCOL_FANET &&
         effective.alternate == RF_PROTOCOL_LEGACY && effective.alarm == 3);
  assert(effective.nmea_out == 5 && effective.nmea_out2 == 4 &&
         effective.nmea_g && effective.nmea_l && effective.nmea_s == 0x0a);
  assert(effective.hrange == 27 && effective.vrange == 20 &&
         effective.expire == 5 && effective.pflaa_cs == 1);
  assert(!strcmp(effective.fanet_name, "TEST PILOT"));
  doc = document(base +
      "nmea_out,5\nnmea_out2,4\nhrange,27\nvrange,20\n"
      "fanet_name,TEST PILOT\n");
  effective = defaults();
  assert(M1Settings_apply(&doc, &effective, &unsupported) && !unsupported);
  assert(effective.nmea_out == 5 && effective.nmea_out2 == 4 &&
         effective.hrange == 27 && effective.vrange == 20);
  assert(!strcmp(effective.fanet_name, "TEST PILOT"));
  assert(!M1NMEA_basic_mask_valid(0x02, M1_NMEA_GNSS_SUPPORTED));
  assert(!M1NMEA_basic_mask_valid(0x02, M1_NMEA_TRAFFIC_SUPPORTED));
  assert(!M1NMEA_basic_mask_valid(0x04, M1_NMEA_GNSS_SUPPORTED));
  assert(!M1NMEA_basic_mask_valid(0x04, M1_NMEA_TRAFFIC_SUPPORTED));

  effective = defaults();
  assert(M1Settings_runtime_valid(effective));
  for (uint8_t alarm = 0; alarm <= 5; ++alarm) {
    effective.alarm = alarm;
    assert(M1Settings_runtime_valid(effective));
  }
  uint8_t imported_alarm;
  assert(M1Settings_alarm_from_file(3, &imported_alarm) && imported_alarm == 3);
  assert(!M1Settings_alarm_from_file(6, &imported_alarm));
  effective = defaults();
  effective.power_save = 1;
  assert(M1Settings_runtime_valid(effective));
  effective.power_save = 4;
  assert(!M1Settings_runtime_valid(effective));
  effective = defaults();
  effective.band = 0;
  assert(!M1Settings_runtime_valid(effective));
  effective = defaults();
  effective.protocol = RF_PROTOCOL_PAW;
  effective.band = 2;
  assert(!M1Settings_runtime_valid(effective));

  const char *bad[] = {
    "SoftRF,1\nband,1\nacft_type,7\ntx_power,2\n",
    "SoftRF,1\nprotocol,6\nband,1\nacft_type,7\ntx_power,2\n",
    "SoftRF,1\nprotocol,7\nband,0\nacft_type,7\ntx_power,2\n",
    "SoftRF,1\nprotocol,7\nband,7\nacft_type,7\ntx_power,2\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2 garbage\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\nprotocol,1\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\nunknown,anything\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\nnmea_t,04\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\nnmea_g,02\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\nnmea_s,40\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\nvolume,3\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\nbluetooth,0\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\ngdl90,2\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\nd1090,6\n",
    "SoftRF,1\nprotocol,7\nband,1\nacft_type,7\ntx_power,2\npower_save,4\n",
    "SoftRF,1\nprotocol,2\nband,2\nacft_type,7\ntx_power,2\n",
    "SoftRF,1\nprotocol,7\naltprotocol,7\nband,1\nacft_type,7\ntx_power,2\n"
  };
  FakeEEPROM valid_backup;
  BackupPayload old_settings = {7, 0, 1};
  assert(M1Backup_save(valid_backup.io(), 768, old_settings));
  auto restore_backup = [&]() {
    BackupPayload saved;
    unsigned saved_slot;
    uint32_t saved_sequence;
    if (!M1Backup_load(valid_backup.io(), 768, &saved, &saved_slot, &saved_sequence))
      return false;
    effective.txpower = saved.power;
    return true;
  };
  for (const char *text : bad) {
    doc = document(text);
    effective = defaults();
    assert(!M1Settings_apply(&doc, &effective, &unsupported));
    assert(!M1Settings_restore_unreadable_file(M1_SETTINGS_READ_OK, restore_backup));
    assert(effective.txpower == 2);
  }
  assert(M1Settings_restore_unreadable_file(M1_SETTINGS_READ_ERROR, restore_backup));
  assert(effective.txpower == old_settings.power);
  assert(!M1Settings_restore_unreadable_file(M1_SETTINGS_READ_ERROR, []() { return false; }));
  Input broken = {base, 0, 9};
  assert(M1Settings_read_document(&doc, read_byte, &broken) == M1_SETTINGS_READ_ERROR);
  Input nul = {std::string("SoftRF,1\0x", 10), 0, static_cast<size_t>(-1)};
  M1SettingsReadResult malformed = M1Settings_read_document(&doc, read_byte, &nul);
  assert(malformed == M1_SETTINGS_READ_MALFORMED);
  effective.txpower = 2;
  assert(!M1Settings_restore_unreadable_file(malformed, restore_backup));
  assert(effective.txpower == 2);
  Input long_line = {std::string(256, 'x'), 0, static_cast<size_t>(-1)};
  assert(M1Settings_read_document(&doc, read_byte, &long_line) == M1_SETTINGS_READ_MALFORMED);
  Input long_file = {std::string(65537, '\n'), 0, static_cast<size_t>(-1)};
  assert(M1Settings_read_document(&doc, read_byte, &long_file) == M1_SETTINGS_READ_MALFORMED);

  FakeRoot root;
  root.files.push_back({"unrelated.txt", true, true});
  assert(M1Settings_scan_root<FakeDirEntry>(root) == 0);
  root = FakeRoot();
  root.files.push_back({"SETTINGS.TXT", true, true});
  assert(M1Settings_scan_root<FakeDirEntry>(root) == 1);
  root = FakeRoot();
  root.files.push_back({"M1EDIT.BAK", true, true});
  assert(M1Settings_scan_root_name<FakeDirEntry>(root, "m1edit.bak") == 1);
  root = FakeRoot();
  root.files.push_back({"m1edit.tmp", true, false});
  assert(M1Settings_scan_root_name<FakeDirEntry>(root, "m1edit.tmp") == -1);
  root = FakeRoot();
  root.files.push_back({"settings.txt", true, false});
  assert(M1Settings_scan_root<FakeDirEntry>(root) == -1);
  root = FakeRoot();
  root.files.push_back({"settings.txt", true, true});
  root.files.push_back({"Settings.txt", true, true});
  assert(M1Settings_scan_root<FakeDirEntry>(root) == -1);
  root = FakeRoot();
  root.files.push_back({"other", true, true});
  root.stop_at = 0;
  assert(M1Settings_scan_root<FakeDirEntry>(root) == -1);
  root = FakeRoot();
  root.read_error = true;
  assert(M1Settings_scan_root<FakeDirEntry>(root) == -1);
  root = FakeRoot();
  root.seek_error = true;
  assert(M1Settings_scan_root<FakeDirEntry>(root) == -1);

  volatile M1SettingsStatus status = {
    M1_SETTINGS_FILE, false, false, M1_SETTINGS_ERROR_NONE
  };
  uint8_t txpower = 0;
  M1Settings_storage_changed(&status, &txpower);
  assert(status.source == M1_SETTINGS_UNAVAILABLE &&
         status.tx_inhibited && txpower == 2 &&
         status.error == M1_SETTINGS_ERROR_USB_WRITE);
}
