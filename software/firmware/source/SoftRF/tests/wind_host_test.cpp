#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

#define SOCHELPER_H
#define EEPROMHELPER_H
#define GNSSHELPER_H
#define RFHELPER_H
#define TRAFFICHELPER_H

enum {
  AIRCRAFT_TYPE_PARAGLIDER = 1,
  AIRCRAFT_TYPE_HANGGLIDER = 2,
  TRAFFIC_ALARM_PG_NONE = 1,
  TRAFFIC_ALARM_PG_HILL = 2,
  NMEA_EXP_TIME = 5000
};

struct Aircraft {
  float latitude = 0;
  float longitude = 0;
  float altitude = 0;
  float speed = 0;
  float course = 0;
  uint32_t timestamp = 0;
  uint8_t aircraft_type = AIRCRAFT_TYPE_PARAGLIDER;
} ThisAircraft;

struct Settings { uint8_t alarm = 0; } test_settings, *settings = &test_settings;
struct Sample {
  bool valid = true;
  bool isValid() const { return valid; }
  unsigned long age() const { return 0; }
};
struct GNSS { Sample course, speed; } gnss;
static unsigned long clock_ms;
unsigned long millis() { return clock_ms; }

#include "../src/Wind.cpp"

static void reset_test()
{
  ThisAircraft = Aircraft{};
  gnss = GNSS{};
  clock_ms = 0;
  has_previous_sample = false;
  previous_sample_time = 0;
  flight_state_timestamp = 0;
  launch_reference_valid = false;
  flight_active = false;
  flight_mode_override = 0;
  takeoff_samples = 0;
  slow_since = 0;
  wind_estimate_valid = false;
  wind_estimate_time = 0;
  reset_circle();
}

static void sample(float course, float speed_mps, uint32_t time)
{
  ThisAircraft.course = course;
  ThisAircraft.speed = speed_mps / KNOTS_TO_MPS;
  ThisAircraft.timestamp = time;
  clock_ms = time * 1000;
  Wind_update(true);
}

int main()
{
  reset_test();
  for (uint32_t i = 0; i <= 30; ++i) {
    sample(i * 10.0f, 12.0f, i + 1);
  }
  assert(!wind_estimate_valid);
  for (uint32_t i = 31; i <= 36; ++i) {
    sample((i * 10) % 360, 12.0f, i + 1);
  }
  assert(wind_estimate_valid);
  assert(wind_speed < 0.01f);
  clock_ms += WIND_ESTIMATE_TIMEOUT_MS - 1;
  Wind_update(false);
  assert(wind_estimate_valid);
  ++clock_ms;
  Wind_update(false);
  assert(!wind_estimate_valid);

  reset_test();
  for (uint32_t i = 0; i <= 37 && !wind_estimate_valid; ++i) {
    float angle = (i * 10.0f) * DEGREES_TO_RADIANS;
    float north = 12.0f * cosf(angle) + 3.0f;
    float east = 12.0f * sinf(angle) - 4.0f;
    float course = atan2f(east, north) * RADIANS_TO_DEGREES;
    if (course < 0) course += 360.0f;
    sample(course, hypotf(north, east), i + 1);
  }
  assert(wind_estimate_valid);
  assert(fabsf(wind_speed - 5.0f) < 0.5f);

  reset_test();
  sample(0, 10, 1);
  sample(std::numeric_limits<float>::quiet_NaN(), 10, 2);
  assert(!has_previous_sample && !wind_estimate_valid);
}
