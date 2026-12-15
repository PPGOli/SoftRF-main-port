#include <cassert>
#include <cmath>
#include <cstdint>
#include <limits>

#define SOCHELPER_H
#define EEPROMHELPER_H
#define GNSSHELPER_H
#define RFHELPER_H
#define TRAFFICHELPER_H
#define ARDUINO_ARCH_NRF52
#define F(value) value
#include "../src/platform/M1Identity.h"
#include "../src/platform/M1LatestTracker.h"
M1IdentitySettings m1_identity = {2, 0};
bool nRF52_is_m1() { return true; }

enum {
  AIRCRAFT_TYPE_PARAGLIDER = 1,
  AIRCRAFT_TYPE_HANGGLIDER = 2,
  AIRCRAFT_TYPE_BALLOON = 3,
  TRAFFIC_ALARM_PG_NONE = 1,
  TRAFFIC_ALARM_PG_HILL = 2,
  TRAFFIC_ALARM_LEGACY = 3,
  NMEA_EXP_TIME = 5000
};

struct {
  int errors = 0;
  void println(const char *) { ++errors; }
} Serial;

struct Aircraft {
  uint32_t addr = 0;
  float latitude = 0;
  float longitude = 0;
  float altitude = 0;
  float speed = 0;
  float course = 0;
  uint32_t timestamp = 0;
  uint8_t aircraft_type = AIRCRAFT_TYPE_PARAGLIDER;
} ThisAircraft;

struct TrafficTarget {
  uint32_t addr, timestamp;
  uint8_t protocol;
  float latitude, longitude, altitude, speed, course;
  bool m1_v7_motion;
  uint32_t m1_v7_sample_ms;
  float m1_v7_turnrate;
  int8_t m1_v7_circling;
  M1LatestTracker m1_latest_history;
  M1LatestAlertState m1_latest_alert;
};

struct Settings { uint8_t alarm = 0; } test_settings, *settings = &test_settings;
struct Sample {
  bool valid = true;
  unsigned long sample_age = 0;
  bool isValid() const { return valid; }
  unsigned long age() const { return sample_age; }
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
  wind_motion = {};
  wind_ownship_projection = {};
  wind_circle_average = {};
  wind_m1_airborne = {};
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
  M1AirborneState flight = {};
  for (uint32_t t = 1; t <= 6; ++t) {
    assert(M1Airborne_update(&flight, t * 1000, 0, 0, 100, 6,
                             t == 1 ? 350 : 5, true));
    assert(flight.confidence <= 0);
  }
  assert(M1Airborne_update(&flight, 7000, 0, 0, 100, 6, 5, true));
  assert(flight.confidence == 60);
  assert(!M1Airborne_update(&flight, 8000, 0, 0,
                            std::numeric_limits<float>::quiet_NaN(), 6, 5, true));
  assert(flight.confidence == 60);
  for (uint32_t t = 8; t < 37; ++t) {
    assert(M1Airborne_update(&flight, t * 1000, 0, 0, 100, 0, 5, true));
    assert(flight.confidence > 0);
  }
  assert(M1Airborne_update(&flight, 37000, 0, 0, 100, 0, 5, true));
  assert(flight.confidence <= 0);
  M1AirborneState fixed_wing = {};
  for (uint32_t t = 1; t <= 10; ++t)
    assert(M1Airborne_update(&fixed_wing, t * 1000, 1, 1, 100, 10, 0, false));
  assert(fixed_wing.confidence <= 0);
  for (uint32_t t = 11; t <= 17; ++t)
    assert(M1Airborne_update(&fixed_wing, t * 1000, 1, 1, 100, 25, 0, false));
  assert(fixed_wing.confidence > 0);
  M1AirborneState wrapped_flight = {};
  assert(M1Airborne_update(&wrapped_flight, 0xfffffc18u, 1, 1, 100, 6, 350, true));
  assert(M1Airborne_update(&wrapped_flight, 0, 1, 1, 100, 6, 5, true));
  assert(wrapped_flight.previous_ms == 0 && wrapped_flight.candidate_speed == 6);

  reset_test();
  settings->alarm = TRAFFIC_ALARM_LEGACY;
  for (uint32_t t = 1; t <= 7; ++t) sample(0, 6 * KNOTS_TO_MPS, t);
  assert(Wind_m1_airborne());
  Wind_set_airmode(2);
  assert(!Wind_m1_airborne());
  Wind_set_airmode(1);
  assert(Wind_m1_airborne());
  Wind_set_airmode(0);
  settings->alarm = 0;
  Wind_update(false);
  assert(!Wind_m1_airborne());
  reset_test();

  TrafficTarget tracked[2] = {}, incoming = {};
  incoming.addr = 42;
  incoming.timestamp = 10;
  incoming.protocol = 1;
  incoming.latitude = 1;
  incoming.longitude = 2;
  incoming.altitude = 100;
  incoming.speed = 20;
  incoming.course = 350;
  assert(M1LatestTracker_prepare(&incoming, tracked, 2, 10, 10, 1000, 0, 0));
  assert(incoming.m1_latest_history.sampled &&
         !incoming.m1_latest_history.previous_valid);
  incoming.m1_latest_alert.alerted_level = 3;
  tracked[0] = incoming;
  incoming.timestamp = 11;
  incoming.latitude = 1.01f;
  incoming.course = 0;
  assert(M1LatestTracker_prepare(&incoming, tracked, 2, 11, 10, 2000, 0, 0));
  assert(incoming.m1_latest_history.previous_valid &&
         incoming.m1_latest_history.previous_ms == 1000);
  assert(incoming.m1_latest_alert.alerted_level == 3);
  tracked[0] = incoming;
  incoming.addr = 43;
  incoming.latitude = 1.02f;
  assert(M1LatestTracker_prepare(&incoming, tracked, 2, 12, 10, 3000, 0, 0));
  assert(!incoming.m1_latest_history.previous_valid);
  assert(incoming.m1_latest_alert.alerted_level == 0);
  incoming.addr = 42;
  assert(M1LatestTracker_prepare(&incoming, tracked, 2, 22, 10, 13000, 0, 0));
  assert(!incoming.m1_latest_history.previous_valid);
  assert(incoming.m1_latest_alert.alerted_level == 0);
  incoming.timestamp = 22;
  tracked[0] = incoming;
  incoming.latitude = 1.03f;
  incoming.speed = -1;
  assert(!M1LatestTracker_prepare(&incoming, tracked, 2, 23, 10, 14000, 0, 0));
  assert(!incoming.m1_latest_history.sampled);
  incoming.speed = 20;
  incoming.m1_v7_motion = true;
  incoming.m1_v7_sample_ms = 15000;
  incoming.m1_v7_turnrate = 10;
  incoming.m1_v7_circling = 1;
  assert(M1LatestTracker_prepare(&incoming, tracked, 2, 24, 10, 16000, 0, 0));
  assert(incoming.m1_latest_history.v7 &&
         incoming.m1_latest_history.sample_ms == 15000 &&
         !incoming.m1_latest_history.previous_valid);
  incoming = {};
  incoming.addr = 99;
  incoming.timestamp = 0xfffffffeu;
  incoming.protocol = 1;
  incoming.latitude = 1;
  incoming.longitude = 2;
  incoming.altitude = 100;
  incoming.speed = 20;
  incoming.course = 350;
  assert(M1LatestTracker_prepare(&incoming, tracked, 2, 0xfffffffeu, 10,
                                 0xfffffc18u, 0, 0));
  tracked[1] = incoming;
  incoming.timestamp = 1;
  incoming.latitude = 1.01f;
  incoming.course = 0;
  assert(M1LatestTracker_prepare(&incoming, tracked, 2, 1, 10, 0, 0, 0));
  assert(incoming.m1_latest_history.previous_valid &&
         incoming.m1_latest_history.sample_ms == 0);
  tracked[1] = incoming;
  incoming.protocol = 2;
  incoming.latitude = 1.02f;
  assert(M1LatestTracker_prepare(&incoming, tracked, 2, 2, 10, 1000, 0, 0));
  assert(!incoming.m1_latest_history.previous_valid);

  M1LatestTracker target = {};
  assert(M1LatestTracker_update(&target, 1, 1000, 1, 2, 100, 10, 350, 0, 0,
                                false, 0, 0));
  assert(target.sampled && !target.previous_valid && target.sample_ms == 1000);
  assert(M1LatestTracker_update(&target, 1, 2000, 1, 2, 100, 10, 0, 0, 0,
                                false, 0, 0));
  assert(target.sample_ms == 1000);
  assert(M1LatestTracker_update(&target, 1, 2000, 1.01f, 2, 100, 10, 0, 0, 0,
                                false, 0, 0));
  assert(target.previous_valid && target.previous_ms == 1000 &&
         target.projection.turnrate == 10);
  assert(M1LatestTracker_update(&target, 1, 2500, 1.02f, 2, 100, 10, 5, 0, 0,
                                false, 0, 0));
  assert(target.previous_ms == 1000);
  assert(M1LatestTracker_update(&target, 1, 3601, 1.03f, 2, 100, 10, 10, 0, 0,
                                false, 0, 0));
  assert(target.previous_ms == 2500);
  assert(!M1LatestTracker_update(&target, 1, 3600, 1.04f, 2, 100, 10, 10, 0, 0,
                                 false, 0, 0));
  assert(target.sample_ms == 3601);
  assert(M1LatestTracker_update(&target, 2, 4000, 1.04f, 2, 100, 10, 0, 0, 0,
                                true, 10, 1));
  assert(!target.previous_valid && target.v7 && target.circling == 1 &&
         target.projection.turnrate == 10);
  assert(!M1LatestTracker_update(&target, 2, 5000, 1.05f, 2, 100, -1, 0, 0, 0,
                                 true, 10, 1));
  assert(target.sample_ms == 4000);
  assert(!M1LatestTracker_update(&target, 2, 5000,
                                 std::numeric_limits<float>::quiet_NaN(), 2,
                                 100, 10, 0, 0, 0, true, 10, 1));
  assert(target.sample_ms == 4000);
  assert(M1LatestTracker_update(&target, 2, 5000, 1.05f, 2, 100, 10, 0, 0, 0,
                                false, 0, 0));
  assert(!target.v7 && !target.previous_valid);
  assert(M1LatestTracker_update(&target, 2, 6000, 1.06f, 2, 100, 10, 0, 0, 0,
                                false, 0, 0));
  assert(target.previous_valid);
  assert(M1LatestTracker_update(&target, 2, 16001, 1.07f, 2, 100, 10, 0, 0, 0,
                                false, 0, 0));
  assert(!target.previous_valid);
  target = {};
  assert(M1LatestTracker_update(&target, 1, 0xfffffc18u, 1, 2, 100, 10, 350,
                                0, 0, false, 0, 0));
  assert(M1LatestTracker_update(&target, 1, 0, 1.01f, 2, 100, 10, 0, 0, 0,
                                false, 0, 0));
  assert(target.previous_valid && target.projection.turnrate == 10);

  WindTrafficProjection traffic = {};
  assert(WindMotion_project_traffic(&traffic, 1000, 10, 0, 2, 0,
                                    false, 0, 0, 0));
  assert(traffic.projection_ms == 1000 && traffic.heading == 0 &&
         traffic.turnrate == 0);
  for (int i = 0; i < 6; ++i)
    assert(traffic.north[i] == 32 && traffic.east[i] == 0);
  assert(WindMotion_project_traffic(&traffic, 2000, 10, 0, 0, 0,
                                    true, 1000, 350, 20));
  assert(traffic.projection_ms == 1500 && traffic.turnrate == 15);
  assert(traffic.north[0] == 39 && traffic.east[0] == 7);
  assert(traffic.north[2] == 14 && traffic.east[2] == 38);
  assert(traffic.north[5] == traffic.north[2] &&
         traffic.east[5] == traffic.east[2]);
  assert(!WindMotion_project_traffic(&traffic, 2000, 10, 0, 0, 0,
                                     true, 2000, 0, 0));
  assert(traffic.projection_ms == 1500);
  assert(WindMotion_project_traffic(&traffic, 5000, 10, 90, 0, 0,
                                    true, 1000, 0, 0));
  assert(traffic.projection_ms == 5000 && traffic.turnrate == 0);
  assert(traffic.north[0] == 0 && traffic.east[0] == 40);

  int16_t projected_north[6], projected_east[6];
  assert(WindMotion_project_v7(10, 0, 0, 0, 2, 0,
                               projected_north, projected_east));
  for (int i = 0; i < 6; ++i)
    assert(projected_north[i] == 32 && projected_east[i] == 0);
  assert(WindMotion_project_v7(10, 0, 10, 0, 0, 0,
                               projected_north, projected_east));
  assert(projected_north[0] == 38 && projected_east[0] == 10);
  assert(projected_north[1] == 28 && projected_east[1] == 28);
  assert(projected_north[2] == 10 && projected_east[2] == 38);
  assert(projected_north[5] == projected_north[2] &&
         projected_east[5] == projected_east[2]);
  assert(WindMotion_project_v7(15, 0, 10, 0, 3, 0,
                               projected_north, projected_east));
  assert(projected_north[0] == 45 && projected_east[0] == 15);
  assert(projected_north[1] == 26 && projected_east[1] == 39);
  assert(projected_north[5] == 26 && projected_east[5] == 39);
  assert(WindMotion_project_v7(10, 0, -10, -1, 0, 0,
                               projected_north, projected_east));
  assert(projected_north[0] == 38 && projected_east[0] == -10);
  assert(projected_north[3] == -10 && projected_east[3] == -38);
  assert(!WindMotion_project_v7(-1, 0, 0, 0, 0, 0,
                                projected_north, projected_east));
  assert(projected_north[3] == -10 && projected_east[3] == -38);
  assert(!WindMotion_project_v7(10, 0, std::numeric_limits<float>::infinity(),
                                0, 0, 0, projected_north, projected_east));
  WindMotion wrapped = {};
  WindMotion_update(&wrapped, true, 0xfffffc18u, 0xfffffc18u, 350, 10);
  WindMotion_update(&wrapped, true, 0, 0, 0, 10);
  float wrapped_rate;
  int8_t wrapped_circling;
  assert(WindMotion_read(wrapped, 0, &wrapped_rate, &wrapped_circling));
  assert(wrapped_rate == 10.0f);
  WindOwnshipProjection ownship = {};
  assert(WindMotion_project_ownship(&ownship, 1000, 10, 350, 0, 0, 0, 0, 0));
  assert(ownship.projection_ms == 1000 && ownship.ground_turnrate == 0);
  assert(!WindMotion_project_ownship(&ownship, 1500, 10, 355, 0, 0, 0, 0, 0));
  assert(ownship.timestamp == 1000);
  assert(WindMotion_project_ownship(&ownship, 2000, 10, 0, 0, 0, 0, 0, 0));
  assert(ownship.projection_ms == 1500 && ownship.ground_turnrate == 10);
  assert(ownship.north[0] == 39 && ownship.east[0] == 7);
  assert(WindMotion_project_ownship(&ownship, 3000, 10, 10, 0, 0, 1, 10, 12));
  assert(ownship.projection_ms == 3000 && ownship.circling == 1);
  assert(ownship.north[0] == 43 && ownship.east[0] == 20);
  assert(WindMotion_project_ownship(&ownship, 9000, 10, 20, 0, 0, 0, 0, 0));
  assert(ownship.projection_ms == 9000 && ownship.ground_turnrate == 0);
  assert(ownship.north[0] == 38 && ownship.east[0] == 14);

  WindCircleAverage circle = {};
  for (uint32_t i = 0; i <= 36; ++i) {
    float course = (i * 30.0f) - floorf(i * 30.0f / 360.0f) * 360.0f;
    float speed = course == 0 ? 8.0f : course == 180 ? 12.0f : 10.0f;
    assert(WindMotion_circle_sample(&circle, 1000 + i * 1000, course, speed));
  }
  assert(circle.completed_circles == 3 && circle.average_valid);
  assert(fabsf(circle.average_turnrate - 30.0f) < 0.01f);
  assert(fabsf(circle.average_airspeed - 10.0f) < 0.01f);
  assert(WindMotion_circle_sample(&circle, 38000, 350, 10));
  assert(!circle.average_valid);
  WindCircleAverage straight = {};
  assert(WindMotion_circle_sample(&straight, 1000, 0, 10));
  assert(!WindMotion_circle_sample(&straight, 2000, 1, 10));
  assert(straight.accumulated_turn == 0 && !straight.average_valid);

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
  float north_wind, east_wind;
  Wind_components(&north_wind, &east_wind);
  assert(fabsf(north_wind - 3.0f) < 0.5f &&
         fabsf(east_wind + 4.0f) < 0.5f);
  clock_ms = wind_estimate_marker + WIND_ESTIMATE_TIMEOUT_MS;
  Wind_components(&north_wind, &east_wind);
  assert(north_wind == 0 && east_wind == 0);
  reset_test();
  sample(0, 10, 1);
  sample(std::numeric_limits<float>::quiet_NaN(), 10, 2);
  assert(!has_previous_sample && !wind_estimate_valid);

  reset_test();
  float rate;
  int8_t circling;
  sample(350, 10, 1);
  assert(!Wind_motion(&rate, &circling));
  sample(5, 10, 2);
  assert(Wind_motion(&rate, &circling) && fabsf(rate - 15.0f) < 0.01f);
  assert(circling == 0);
  WindOwnshipProjection projected;
  assert(Wind_ownship_projection(&projected));
  assert(projected.timestamp == 2000 && projected.projection_ms == 1500);
  clock_ms = 3000;
  ThisAircraft.timestamp = 3;
  gnss.course.sample_age = 1000;
  Wind_update(true);
  assert(Wind_motion(&rate, &circling) && fabsf(rate - 15.0f) < 0.01f);
  assert(Wind_ownship_projection(&projected) && projected.timestamp == 2000);
  gnss.course.valid = false;
  Wind_update(true);
  assert(!Wind_motion(&rate, &circling));
  assert(!Wind_ownship_projection(&projected));

  reset_test();
  for (uint32_t i = 0; i <= 23; ++i) sample((i * 10) % 360, 12, i + 1);
  assert(Wind_motion(&rate, &circling) && circling == 1 && fabsf(rate - 10) < 0.01f);
  sample(220, 12, 25);
  assert(Wind_motion(&rate, &circling) && circling == 0);
  clock_ms += 5501;
  assert(!Wind_motion(&rate, &circling));
  gnss.course.sample_age = 5501;
  Wind_update(true);
  assert(!Wind_motion(&rate, &circling));
}
