#include <cassert>
#include <cstdint>
#include <cstring>
#include <vector>
#include "../src/platform/M1BackupMigration.h"
#include "../src/platform/M1NMEA.h"

struct FakeEEPROM {
  std::vector<uint8_t> bytes = std::vector<uint8_t>(3072, 0xff);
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

struct Legacy { uint32_t setting; };
struct Current { uint32_t version, setting, extra; };
struct PreviousV2 { uint32_t version, setting, ignore_id; uint8_t reserved[64]; };
struct ExtendedV2 {
  uint32_t version, setting, ignore_id, follow_id;
  uint8_t sensor_mask, sensor_marker, reserved[58];
};
static_assert(sizeof(PreviousV2) == sizeof(ExtendedV2), "V2 backup size changed");

int main()
{
  const size_t old_base = 768, marker = 1023, new_base = 1024;
  Legacy old_payload = {42}, old_read = {};
  Current new_payload = {2, 42, 0xabcdef}, new_read = {};
  FakeEEPROM baseline;
  for (size_t i = 0; i < old_base; ++i) baseline.bytes[i] = (uint8_t)i;
  assert(M1BackupMigration_load_versioned(baseline.io(), old_base, marker, new_base,
                                         2, &old_read, &new_read) == M1_BACKUP_MISSING);
  assert(M1Backup_save(baseline.io(), old_base, old_payload));
  assert(M1BackupMigration_load_versioned(baseline.io(), old_base, marker, new_base,
                                         2, &old_read, &new_read) == M1_BACKUP_LEGACY);
  FakeEEPROM versioned = baseline;
  assert((M1BackupMigration_save_versioned<Legacy>(versioned.io(), old_base, marker,
                                                  new_base, 2, new_payload)));
  assert(M1BackupMigration_load_versioned(versioned.io(), old_base, marker, new_base,
                                         2, &old_read, &new_read) == M1_BACKUP_CURRENT);
  assert(new_read.extra == 0xabcdef);
  assert(!memcmp(versioned.bytes.data(), baseline.bytes.data(), old_base));

  FakeEEPROM completed = baseline;
  assert((M1BackupMigration_save<Legacy>(completed.io(), old_base, marker,
                                        new_base, new_payload)));
  size_t migration_writes = completed.writes - baseline.writes;
  for (size_t failure = 0; failure < migration_writes; ++failure) {
    FakeEEPROM interrupted = baseline;
    interrupted.fail_at = interrupted.writes + failure;
    assert(!(M1BackupMigration_save<Legacy>(interrupted.io(), old_base, marker,
                                           new_base, new_payload)));
    M1BackupMigrationResult result = M1BackupMigration_load(
        interrupted.io(), old_base, marker, new_base, &old_read, &new_read);
    assert(result == M1_BACKUP_LEGACY || result == M1_BACKUP_CURRENT);
    if (result == M1_BACKUP_LEGACY) assert(old_read.setting == 42);
    if (result == M1_BACKUP_CURRENT)
      assert(new_read.setting == 42 && new_read.extra == 0xabcdef);
    assert(!memcmp(interrupted.bytes.data(), baseline.bytes.data(), old_base));
  }

  assert(M1BackupMigration_load(completed.io(), old_base, marker, new_base,
                               &old_read, &new_read) == M1_BACKUP_CURRENT);
  assert(new_read.setting == 42 && new_read.extra == 0xabcdef);
  Current changed = {2, 43, 0x123456};
  FakeEEPROM updated = completed;
  assert((M1BackupMigration_save<Legacy>(updated.io(), old_base, marker,
                                        new_base, changed)));
  size_t update_writes = updated.writes - completed.writes;
  for (size_t failure = 0; failure < update_writes; ++failure) {
    FakeEEPROM interrupted = completed;
    interrupted.fail_at = interrupted.writes + failure;
    assert(!(M1BackupMigration_save<Legacy>(interrupted.io(), old_base, marker,
                                           new_base, changed)));
    assert(M1BackupMigration_load(interrupted.io(), old_base, marker, new_base,
                                  &old_read, &new_read) == M1_BACKUP_CURRENT);
    assert(new_read.setting == 42 && new_read.extra == 0xabcdef);
  }
  completed.bytes[new_base] ^= 1;
  assert(M1BackupMigration_load(completed.io(), old_base, marker, new_base,
                               &old_read, &new_read) == M1_BACKUP_UNSAFE);
  assert(!(M1BackupMigration_save_versioned<Legacy>(completed.io(), old_base, marker,
                                                   new_base, 2, new_payload)));
  unsigned slot;
  uint32_t sequence;
  assert(M1Backup_load(completed.io(), old_base, &old_read, &slot, &sequence));
  assert(old_read.setting == 42);
  completed.bytes[marker] = 0x55;
  assert(M1BackupMigration_load(completed.io(), old_base, marker, new_base,
                               &old_read, &new_read) == M1_BACKUP_UNSAFE);
  assert((!M1BackupMigration_layout<Legacy, Current>(baseline.io(), old_base,
                                                      770, new_base)));
  FakeEEPROM unknown = baseline;
  Current future = {3, 99, 0};
  assert((M1BackupMigration_save<Legacy>(unknown.io(), old_base, marker,
                                        new_base, future)));
  auto untouched = unknown.bytes;
  assert(M1BackupMigration_load_versioned(unknown.io(), old_base, marker, new_base,
                                         2, &old_read, &new_read) == M1_BACKUP_UNSAFE);
  assert(!(M1BackupMigration_save_versioned<Legacy>(unknown.io(), old_base, marker,
                                                   new_base, 2, new_payload)));
  assert(unknown.bytes == untouched);
  assert(!(M1BackupMigration_save_versioned<Legacy>(baseline.io(), old_base, marker,
                                                   new_base, 2, future)));
  assert(!(M1BackupMigration_save_versioned<Legacy>(completed.io(), old_base, marker,
                                                   new_base, 2, new_payload)));
  FakeEEPROM old_v2;
  PreviousV2 previous_v2 = {};
  previous_v2.version = 2;
  previous_v2.setting = 42;
  previous_v2.ignore_id = 0xabcdef;
  assert(M1Backup_save(old_v2.io(), new_base, previous_v2));
  old_v2.bytes[marker] = 0xa5;
  ExtendedV2 extended_v2 = {};
  assert(M1BackupMigration_load_versioned(old_v2.io(), old_base, marker, new_base,
                                         2, &old_read, &extended_v2) == M1_BACKUP_CURRENT);
  assert(extended_v2.setting == 42 && extended_v2.ignore_id == 0xabcdef &&
         extended_v2.follow_id == 0);
  uint8_t sensor_mask;
  assert(M1NMEA_sensor_restore(extended_v2.sensor_marker, extended_v2.sensor_mask,
                               true, &sensor_mask) && sensor_mask == 0x0b);
  uint8_t talker = 9;
  assert(M1NMEA_talker_restore(extended_v2.reserved[43], extended_v2.reserved[44],
                              &talker) && talker == 0);
  assert(!M1NMEA_talker_restore(0, 1, &talker));
  assert(!M1NMEA_talker_restore(0xa5, 2, &talker));
  assert(!M1NMEA_talker_restore(0x55, 0, &talker));
  extended_v2.sensor_mask = 0x08;
  extended_v2.sensor_marker = M1_NMEA_SENSOR_MARKER;
  extended_v2.reserved[43] = 0xa5;
  extended_v2.reserved[44] = 1;
  FakeEEPROM updated_v2 = old_v2;
  assert((M1BackupMigration_save_versioned<Legacy>(updated_v2.io(), old_base, marker,
                                                   new_base, 2, extended_v2)));
  size_t v2_writes = updated_v2.writes - old_v2.writes;
  for (size_t failure = 0; failure < v2_writes; ++failure) {
    FakeEEPROM interrupted = old_v2;
    interrupted.fail_at = interrupted.writes + failure;
    assert(!(M1BackupMigration_save_versioned<Legacy>(interrupted.io(), old_base,
                                                       marker, new_base, 2, extended_v2)));
    ExtendedV2 recovered = {};
    assert(M1BackupMigration_load_versioned(interrupted.io(), old_base, marker,
                                           new_base, 2, &old_read, &recovered) ==
           M1_BACKUP_CURRENT);
    assert(M1NMEA_talker_restore(recovered.reserved[43], recovered.reserved[44],
                                &talker) && talker == 0);
  }
  assert((M1BackupMigration_save_versioned<Legacy>(old_v2.io(), old_base, marker,
                                                   new_base, 2, extended_v2)));
  extended_v2 = {};
  assert(M1BackupMigration_load_versioned(old_v2.io(), old_base, marker, new_base,
                                         2, &old_read, &extended_v2) == M1_BACKUP_CURRENT);
  assert(M1NMEA_sensor_restore(extended_v2.sensor_marker, extended_v2.sensor_mask,
                               true, &sensor_mask) && sensor_mask == 0x08);
  assert(M1NMEA_talker_restore(extended_v2.reserved[43], extended_v2.reserved[44],
                              &talker) && talker == 1);
}
