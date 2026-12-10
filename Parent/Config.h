#pragma once

namespace Config {
  constexpr float TEMPERATURE_LOW_C = 17.0f;
  constexpr float TEMPERATURE_HIGH_C = 28.0f;
  constexpr float HUMIDITY_LOW_PCT = 20.0f;
  constexpr float HUMIDITY_HIGH_PCT = 60.0f;
  constexpr unsigned int ENV_BEEP_FREQUENCY_HZ = 2000;
  constexpr unsigned long ENV_BEEP_DURATION_MS = 200;
  constexpr unsigned char ENV_LED_LEVEL = 64;
  constexpr unsigned long ENV_DATA_TIMEOUT_MS = 60000;
  constexpr char LIGHT_ALARM_LEVEL[] = "very_high";
  constexpr unsigned int OFFLINE_BEEP_FREQUENCY_HZ = 2000;
  constexpr unsigned long OFFLINE_BEEP_DURATION_MS = 1000;
  constexpr unsigned char OFFLINE_LED_RED = 64;
  constexpr unsigned long ALARM_TOUCH_DEBOUNCE_MS = 35;
  constexpr unsigned long DISMISS_TOUCH_HOLD_MS = 1000;
  constexpr unsigned long ALARM_MUTE_TIMEOUT_MS = 5000;
  constexpr unsigned char NOTIFICATION_LED_GREEN = 64;
  constexpr unsigned long NOTIFICATION_TIMEOUT_MS = 60000;
  constexpr unsigned long HAND_HOLD_MS = 1000;
  constexpr unsigned long HAND_POLL_MS = 100;
  constexpr unsigned long HAND_SAMPLE_TIMEOUT_MS = 500;
  // Software gain for changes from the uncovered room/case background.
  constexpr unsigned char HAND_SENSITIVITY_MULTIPLIER = 3;
  constexpr unsigned char HAND_BASELINE_SAMPLES = 3;
  constexpr float HAND_LIGHT_COVER_DROP_PCT = 60.0f;
  constexpr float HAND_LIGHT_RELEASE_DROP_PCT = 30.0f;
  constexpr float HAND_LIGHT_MIN_BASELINE = 20.0f;
  constexpr int HAND_NEAR_MAX = 50;
  constexpr int HAND_RELEASE_MIN = 80;
  constexpr bool HAND_DEBUG = true;
  constexpr unsigned long HAND_REPORT_MS = 1000;
}
