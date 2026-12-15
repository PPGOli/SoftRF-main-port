/*
 * Migration between disjoint M1 EEPROM backup formats.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_BACKUP_MIGRATION_H
#define SOFTRF_M1_BACKUP_MIGRATION_H

#include "M1Backup.h"

enum M1BackupMigrationResult {
  M1_BACKUP_MISSING,
  M1_BACKUP_LEGACY,
  M1_BACKUP_CURRENT,
  M1_BACKUP_UNSAFE
};

template <typename Legacy, typename Current>
static inline bool M1BackupMigration_layout(const M1BackupIO &io,
                                            size_t legacy_base, size_t marker,
                                            size_t current_base)
{
  return io.read && legacy_base <= marker &&
         2 * (sizeof(Legacy) + 12) <= marker - legacy_base &&
         marker < current_base && current_base <= io.size &&
         2 * (sizeof(Current) + 12) <= io.size - current_base;
}

template <typename Legacy, typename Current>
static inline M1BackupMigrationResult M1BackupMigration_load(
    const M1BackupIO &io, size_t legacy_base, size_t marker, size_t current_base,
    Legacy *legacy, Current *current)
{
  if (!legacy || !current ||
      !M1BackupMigration_layout<Legacy, Current>(io, legacy_base, marker, current_base))
    return M1_BACKUP_UNSAFE;
  uint8_t marker_value = io.read(io.context, marker);
  if (marker_value != 0xff && marker_value != 0xa5) return M1_BACKUP_UNSAFE;
  unsigned slot;
  uint32_t sequence;
  if (M1Backup_load(io, current_base, current, &slot, &sequence))
    return M1_BACKUP_CURRENT;
  if (marker_value == 0xa5) return M1_BACKUP_UNSAFE;
  if (M1Backup_load(io, legacy_base, legacy, &slot, &sequence))
    return M1_BACKUP_LEGACY;
  return M1_BACKUP_MISSING;
}

template <typename Legacy, typename Current>
static inline bool M1BackupMigration_save(const M1BackupIO &io,
                                           size_t legacy_base, size_t marker,
                                           size_t current_base,
                                           const Current &current)
{
  if (!io.write ||
      !M1BackupMigration_layout<Legacy, Current>(io, legacy_base, marker, current_base))
    return false;
  uint8_t marker_value = io.read(io.context, marker);
  if (marker_value != 0xff && marker_value != 0xa5) return false;
  if (!M1Backup_save(io, current_base, current)) return false;
  return marker_value == 0xa5 ||
         (io.write(io.context, marker, 0xa5) && io.read(io.context, marker) == 0xa5);
}

template <typename Legacy, typename Current>
static inline M1BackupMigrationResult M1BackupMigration_load_versioned(
    const M1BackupIO &io, size_t legacy_base, size_t marker, size_t current_base,
    uint32_t version, Legacy *legacy, Current *current)
{
  M1BackupMigrationResult status = M1BackupMigration_load(
      io, legacy_base, marker, current_base, legacy, current);
  return status == M1_BACKUP_CURRENT && current->version != version ?
         M1_BACKUP_UNSAFE : status;
}

template <typename Legacy, typename Current>
static inline bool M1BackupMigration_save_versioned(
    const M1BackupIO &io, size_t legacy_base, size_t marker, size_t current_base,
    uint32_t version, const Current &current)
{
  Legacy legacy;
  Current previous;
  if (current.version != version ||
      M1BackupMigration_load_versioned(io, legacy_base, marker, current_base,
                                      version, &legacy, &previous) == M1_BACKUP_UNSAFE)
    return false;
  return M1BackupMigration_save<Legacy>(io, legacy_base, marker, current_base, current);
}

#endif
