/*
 * Wind estimation and paragliding alert state.
 * Copyright (C) 2026
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef WIND_H
#define WIND_H

#include <stdint.h>
#if defined(ARDUINO_ARCH_NRF52)
#include "WindMotion.h"
#endif

void Wind_update(bool valid_fix);
bool Wind_motion(float *rate, int8_t *circling);
#if defined(ARDUINO_ARCH_NRF52)
bool Wind_ownship_projection(WindOwnshipProjection *projection);
void Wind_components(float *north, float *east);
bool Wind_m1_airborne();
#endif
bool Wind_should_suppress_paraglider_alarm();
void Wind_set_airmode(uint8_t mode);

extern float wind_speed;
extern float wind_direction;
extern bool wind_estimate_valid;
extern uint32_t wind_estimate_time;

#endif
