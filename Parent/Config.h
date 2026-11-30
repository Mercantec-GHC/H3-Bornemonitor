#pragma once

namespace Config {
  constexpr float TEMPERATURE_HIGH_C = 26.0f;
  constexpr float HUMIDITY_HIGH_PCT = 45.0f;
  constexpr char LIGHT_ALARM_LEVEL[] = "very_high";
  constexpr unsigned int OFFLINE_BEEP_FREQUENCY_HZ = 2000;
  constexpr unsigned long OFFLINE_BEEP_DURATION_MS = 1000;
  constexpr unsigned char OFFLINE_LED_RED = 64;
  constexpr unsigned long ALARM_TOUCH_DEBOUNCE_MS = 35;
  constexpr unsigned long ALARM_MUTE_TIMEOUT_MS = 5000;
}
