/*
 * PilotAware ADS-L over P3I framing.
 * Adapted from SoftRF-MB.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */
#ifndef PROTOCOL_PAW_H
#define PROTOCOL_PAW_H

extern const rf_proto_desc_t paw_proto_desc;
bool paw_decode(void *, ufo_t *, ufo_t *);
size_t paw_encode(void *, ufo_t *);

#endif
