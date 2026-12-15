#ifndef SOFTRF_FNF_H
#define SOFTRF_FNF_H

#include <stddef.h>
#include <stdint.h>

#if defined(SOFTRF_ENABLE_FNF)
bool FNF_process_command(char *line, size_t length, uint8_t source);
bool FNF_process_byte(uint8_t value, uint8_t source);
bool FNF_process_frame(const uint8_t *frame, size_t length);
bool FNF_is_destination(uint8_t destination);
size_t FNF_load_pending(uint8_t *buffer, size_t capacity);
void FNF_tx_sent(void);
void FNF_tx_failed(void);
void FNF_loop(void);
#endif

#endif
