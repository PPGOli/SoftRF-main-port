/*
 * Two-slot backup for M1 settings in internal EEPROM emulation.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_M1_BACKUP_H
#define SOFTRF_M1_BACKUP_H

#include <stddef.h>
#include <stdint.h>
#include <string.h>

struct M1BackupIO {
  void *context;
  uint8_t (*read)(void *, size_t);
  bool (*write)(void *, size_t, uint8_t);
  size_t size;
};

static inline uint32_t M1Backup_crc(const uint8_t *data, size_t size,
                                    uint32_t crc = 0xffffffffu)
{
  for (size_t i = 0; i < size; ++i) {
    crc ^= data[i];
    for (unsigned j = 0; j < 8; ++j)
      crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
  }
  return crc;
}

static inline uint32_t M1Backup_u32(const uint8_t *p)
{
  return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
         ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static inline void M1Backup_put_u32(uint8_t *p, uint32_t value)
{
  for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8 * i));
}

template <typename Payload>
static inline bool M1Backup_read_slot(const M1BackupIO &io, size_t base,
                                      unsigned slot, Payload *payload,
                                      uint32_t *sequence)
{
  const size_t slot_size = sizeof(Payload) + 12;
  if (!io.read || !payload || !sequence || slot > 1 || base > io.size ||
      2 * slot_size > io.size - base) return false;
  const size_t start = base + slot * slot_size;
  uint8_t header[8];
  for (size_t i = 0; i < sizeof(header); ++i) header[i] = io.read(io.context, start + i);
  if (M1Backup_u32(header) != 0x3142314d) return false;
  uint8_t *data = reinterpret_cast<uint8_t *>(payload);
  for (size_t i = 0; i < sizeof(Payload); ++i) data[i] = io.read(io.context, start + 8 + i);
  uint8_t stored_crc[4];
  for (size_t i = 0; i < 4; ++i) stored_crc[i] = io.read(io.context, start + 8 + sizeof(Payload) + i);
  uint32_t crc = M1Backup_crc(header + 4, 4);
  crc = M1Backup_crc(data, sizeof(Payload), crc) ^ 0xffffffffu;
  if (crc != M1Backup_u32(stored_crc)) return false;
  *sequence = M1Backup_u32(header + 4);
  return true;
}

template <typename Payload>
static inline bool M1Backup_load(const M1BackupIO &io, size_t base,
                                 Payload *payload, unsigned *slot,
                                 uint32_t *sequence)
{
  if (!payload || !slot || !sequence) return false;
  Payload first, second;
  uint32_t a = 0, b = 0;
  bool valid_a = M1Backup_read_slot(io, base, 0, &first, &a);
  bool valid_b = M1Backup_read_slot(io, base, 1, &second, &b);
  if (!valid_a && !valid_b) return false;
  bool use_b = valid_b && (!valid_a || (int32_t)(b - a) > 0);
  *payload = use_b ? second : first;
  *slot = use_b ? 1 : 0;
  *sequence = use_b ? b : a;
  return true;
}

template <typename Payload>
static inline bool M1Backup_save(const M1BackupIO &io, size_t base,
                                 const Payload &payload)
{
  if (!io.write) return false;
  Payload old;
  unsigned slot = 1;
  uint32_t sequence = 0;
  bool found = M1Backup_load(io, base, &old, &slot, &sequence);
  if (found && !memcmp(&old, &payload, sizeof(Payload))) return true;
  const size_t slot_size = sizeof(Payload) + 12;
  if (base > io.size || 2 * slot_size > io.size - base) return false;
  const size_t start = base + (found ? 1 - slot : 0) * slot_size;
  uint8_t header[8], crc_bytes[4];
  M1Backup_put_u32(header, 0x3142314d);
  M1Backup_put_u32(header + 4, sequence + 1);
  const uint8_t *data = reinterpret_cast<const uint8_t *>(&payload);
  uint32_t crc = M1Backup_crc(header + 4, 4);
  M1Backup_put_u32(crc_bytes, M1Backup_crc(data, sizeof(Payload), crc) ^ 0xffffffffu);
  for (size_t i = 0; i < 4; ++i)
    if (!io.write(io.context, start + i, 0)) return false;
  for (size_t i = 4; i < 8; ++i)
    if (!io.write(io.context, start + i, header[i])) return false;
  for (size_t i = 0; i < sizeof(Payload); ++i)
    if (!io.write(io.context, start + 8 + i, data[i])) return false;
  for (size_t i = 0; i < 4; ++i)
    if (!io.write(io.context, start + 8 + sizeof(Payload) + i, crc_bytes[i])) return false;
  for (size_t i = 0; i < 4; ++i)
    if (!io.write(io.context, start + i, header[i])) return false;
  Payload verified;
  uint32_t verified_sequence;
  return M1Backup_read_slot(io, base, found ? 1 - slot : 0, &verified,
                            &verified_sequence) &&
         verified_sequence == sequence + 1 &&
         !memcmp(&verified, &payload, sizeof(Payload));
}

#endif
