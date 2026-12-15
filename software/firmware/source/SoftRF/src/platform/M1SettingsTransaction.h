#ifndef SOFTRF_M1_SETTINGS_TRANSACTION_H
#define SOFTRF_M1_SETTINGS_TRANSACTION_H

// Each operation must be durable before the next operation starts.
template <typename Storage>
static inline bool M1Settings_commit(Storage &storage)
{
  return storage.create_candidate() &&
         storage.verify_candidate() &&
         storage.backup_original() &&
         storage.install_candidate() &&
         storage.verify_installed() &&
         storage.remove_backup();
}

#endif
