#include <cassert>
#include <cstdint>
#include "../src/platform/M1LatestRuntime.h"

struct Aircraft {
  uint32_t timestamp;
  uint8_t protocol;
  uint8_t aircraft_type;
  float speed, course, altitude, vs, distance, bearing;
  bool m1_target_airborne_known, m1_target_airborne;
  bool m1_target_relayed, m1_target_tisb_known, m1_target_tisb;
  bool m1_v7_motion;
  M1LatestTracker m1_latest_history;
};

int main()
{
  Aircraft own = {};
  Aircraft target = {};
  WindOwnshipProjection projection = {};
  M1LatestFallbackResult result = {4, true};
  own.timestamp = target.timestamp = 100;
  own.speed = 20;
  own.course = 0;
  own.altitude = target.altitude = 100;
  target.protocol = RF_PROTOCOL_FANET;
  target.m1_target_airborne_known = true;
  target.m1_target_airborne = true;
  target.distance = 100;
  target.bearing = 0;
  target.m1_latest_history.sampled = true;
  target.m1_latest_history.sample_ms = 1000;
  target.m1_latest_history.projection.projection_ms = 1000;
  projection.sampled = true;
  projection.timestamp = 1000;
  projection.projection_ms = 1000;

  assert(M1Latest_evaluate(own, target, &projection, true, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_OK);
  assert(result.level == 4 && M1Latest_alarm_level(result.level) == 3);
  assert(M1Latest_alarm_level(1) == 0 && M1Latest_alarm_level(2) == 1);
  assert(M1Latest_alarm_level(3) == 2 && M1Latest_alarm_level(0) == 0);

  M1LatestAlertState alert = {};
  assert(M1Latest_track_alarm(&alert, M1_LATEST_OK, {2, false}) == 1);
  assert(alert.notification_pending && alert.alerted_level == 2);
  alert.notification_pending = false;
  assert(M1Latest_track_alarm(&alert, M1_LATEST_OK, {2, false}) == 1);
  assert(!alert.notification_pending);
  assert(M1Latest_track_alarm(&alert, M1_LATEST_OK, {1, false}) == 0);
  assert(!alert.notification_pending);
  assert(M1Latest_track_alarm(&alert, M1_LATEST_OK, {2, false}) == 1);
  assert(!alert.notification_pending);
  assert(M1Latest_track_alarm(&alert, M1_LATEST_OK, {0, false}) == 0);
  assert(M1Latest_track_alarm(&alert, M1_LATEST_OK, {2, false}) == 1);
  assert(alert.notification_pending);
  alert.notification_pending = false;
  assert(M1Latest_track_alarm(&alert, M1_LATEST_STALE, {4, true}) == 0);
  assert(!alert.notification_pending);
  assert(M1Latest_track_alarm(&alert, M1_LATEST_OK, {4, false}) == 3);
  assert(alert.notification_pending && alert.alerted_level == 4);
  alert.notification_pending = false;
  assert(M1Latest_track_alarm(&alert, M1_LATEST_OK, {4, true}) == 3);
  assert(alert.notification_pending);
  assert(M1Latest_take_notification(&alert));
  assert(!M1Latest_take_notification(&alert));
  assert(!alert.notification_pending);

  result = {4, true};
  assert(M1Latest_evaluate(own, target, nullptr, true, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_STALE);
  assert(result.level == 0 && !result.retrigger);
  target.timestamp = 97;
  assert(M1Latest_evaluate(own, target, &projection, true, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_STALE);
  target.timestamp = 100;

  target.protocol = RF_PROTOCOL_ADSB_1090;
  assert(M1Latest_evaluate(own, target, &projection, true, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_UNKNOWN_SOURCE);
  target.protocol = RF_PROTOCOL_ADSB_UAT;
  assert(M1Latest_evaluate(own, target, &projection, true, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_UNKNOWN_SOURCE);
  target.m1_target_tisb_known = true;
  target.m1_target_tisb = true;
  assert(M1Latest_evaluate(own, target, &projection, true, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_OK);
  assert(result.level == 0);
  target.m1_target_tisb = false;
  target.m1_target_airborne_known = true;
  target.m1_target_airborne = false;
  assert(M1Latest_evaluate(own, target, &projection, true, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_OK);
  assert(result.level == 0);

  target.protocol = RF_PROTOCOL_OGNTP;
  target.m1_target_airborne_known = false;
  target.speed = 29;
  assert(M1Latest_evaluate(own, target, &projection, true, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_OK);
  assert(result.level == 0);
  target.speed = 20;
  assert(M1Latest_evaluate(own, target, &projection, false, false, 100, 1000,
                           1, 2, 3, &result) == M1_LATEST_OK);
  assert(result.level == 0);
}
