/*
 * Traffic geometry helpers.
 * GPL-3.0-or-later
 */
#ifndef SOFTRF_TRAFFIC_MATH_H
#define SOFTRF_TRAFFIC_MATH_H

#include <math.h>

static inline float Traffic_angle_difference(float first, float second)
{
  float difference = fabsf(first - second);
  return difference > 180.0f ? 360.0f - difference : difference;
}

#endif
