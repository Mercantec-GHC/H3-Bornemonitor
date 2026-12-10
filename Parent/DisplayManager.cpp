#include "DisplayManager.h"
#include "Config.h"
#include "TimeUtils.h"
#include <stdio.h>
#include <string.h>

namespace {
constexpr uint32_t TELEMETRY_STALE_MS = 60000UL;
constexpr uint16_t SECONDARY = 0xBDF7;

void oneDecimal(float value, char* output, size_t size) {
  if (value < -999.9f || value > 999.9f) {
    snprintf(output, size, "--");
    return;
  }
  const long scaled = static_cast<long>(value * 10.0f + (value < 0 ? -0.5f : 0.5f));
  const unsigned long magnitude = scaled < 0 ? -scaled : scaled;
  snprintf(output, size, "%s%lu.%lu", scaled < 0 ? "-" : "", magnitude / 10UL, magnitude % 10UL);
}
}

DisplayManager::DisplayManager(MKRIoTCarrier& carrier) : carrier(carrier) {}

void DisplayManager::begin() {
  carrier.display.setRotation(0);
  carrier.display.setFont(nullptr);
  carrier.display.setTextWrap(false);
  carrier.display.enableDisplay(true);
  if (carrier.getBoardRevision() == BOARD_REVISION_2) digitalWrite(TFT_BACKLIGHT, HIGH);
  drawn = false;
}

void DisplayManager::centered(const char* text, int y, uint8_t size, uint16_t color) {
  while (size > 1 && strlen(text) * 6 * size > 192) --size;
  carrier.display.setTextSize(size);
  carrier.display.setTextColor(color);
  carrier.display.setCursor((240 - static_cast<int>(strlen(text) * 6 * size)) / 2, y);
  carrier.display.print(text);
}

void DisplayManager::drawDuration(const ParentState& state, bool clockReady, uint32_t epoch,
                                  bool hasReminder) {
  char duration[20];
  if (clockReady && epoch >= state.startedAt) {
    TimeUtils::formatDuration(epoch - state.startedAt, duration, sizeof(duration));
  } else {
    strcpy(duration, "--:--:--");
  }
  const int y = hasReminder ? 124 : 100;
  carrier.display.fillRect(18, y - 4, 204, 32, ST77XX_BLACK);
  centered(duration, y, 3);
}

void DisplayManager::drawTelemetry(const ParentState& state, bool stale,
   bool clockReady, uint32_t epoch) {
  char text[40];
  char value[16];
  centered("ROOM", 26, 2);
  if (state.telemetry.available) {
    oneDecimal(state.telemetry.temperatureC, value, sizeof(value));
    snprintf(text, sizeof(text), "Temp: %s C", value);
    centered(text, 67, 2);
    oneDecimal(state.telemetry.humidityPct, value, sizeof(value));
    snprintf(text, sizeof(text), "Humidity: %s%%", value);
    centered(text, 108, 2);
    snprintf(text, sizeof(text), "Light: %s", state.telemetry.lightLevel);
    centered(text, 149, 2);
    uint32_t age = static_cast<uint32_t>(millis() - state.telemetry.receivedAt) / 1000UL;
    if (clockReady && epoch >= state.telemetry.sampleEpoch && epoch - state.telemetry.sampleEpoch > age) {
      age = epoch - state.telemetry.sampleEpoch;
    }
    if (stale) strcpy(text, "STALE DATA");
    else snprintf(text, sizeof(text), "Updated: %lus ago", static_cast<unsigned long>(age));
  } else {
    centered("Temp: --", 67, 2);
    centered("Humidity: --", 108, 2);
    centered("Light: --", 149, 2);
    strcpy(text, "No measurements yet");
  }
  centered(text, 183, 1, stale ? ST77XX_YELLOW : SECONDARY);
  centered("RELEASE TO RETURN", 205, 1, SECONDARY);
}

void DisplayManager::drawInstant(const InstantNotification& notification) {
  centered("NEW EVENT", 28, 1, SECONDARY);
  if (notification.type == InstantType::Eat) {
    centered("FEEDING", 76, 3, ST77XX_GREEN);
  } else {
    centered("DIAPER", 62, 3, ST77XX_GREEN);
    centered("CHANGED", 98, 2, ST77XX_GREEN);
  }
  char time[6];
  char text[24];
  TimeUtils::formatUtcTime(notification.epoch, time, sizeof(time));
  snprintf(text, sizeof(text), "Time: %s UTC", time);
  centered(text, 136, 2);
  centered("COVER SENSOR", 173, 2);
  centered("1s OR HOLD TOUCH4", 199, 1, SECONDARY);
}

void DisplayManager::drawEnvironment(const ParentState& state, EnvironmentWarning warning) {
  char value[16];
  char text[24];
  centered("WARNING", 28, 2, ST77XX_YELLOW);
  if (warning == EnvironmentWarning::Both) {
    centered(state.telemetry.temperatureC < Config::TEMPERATURE_LOW_C ? "LOW TEMP" : "HIGH TEMP",
             61, 2, ST77XX_YELLOW);
    oneDecimal(state.telemetry.temperatureC, value, sizeof(value));
    snprintf(text, sizeof(text), "%s C", value);
    centered(text, 88, 2);
    centered(state.telemetry.humidityPct < Config::HUMIDITY_LOW_PCT ? "LOW HUMIDITY" : "HIGH HUMIDITY",
             119, 2, ST77XX_YELLOW);
    oneDecimal(state.telemetry.humidityPct, value, sizeof(value));
    snprintf(text, sizeof(text), "%s %%", value);
    centered(text, 146, 2);
    centered("COVER SENSOR", 184, 2);
    centered("1s OR HOLD TOUCH4", 212, 1, SECONDARY);
  } else {
    const bool temperature = warning == EnvironmentWarning::HighTemperature ||
      warning == EnvironmentWarning::LowTemperature;
    const char* label = warning == EnvironmentWarning::LowTemperature ? "LOW TEMP"
      : warning == EnvironmentWarning::HighTemperature ? "HIGH TEMP"
      : warning == EnvironmentWarning::LowHumidity ? "LOW HUMIDITY" : "HIGH HUMIDITY";
    centered(label, 73, 2, ST77XX_YELLOW);
    oneDecimal(temperature ? state.telemetry.temperatureC : state.telemetry.humidityPct,
               value, sizeof(value));
    snprintf(text, sizeof(text), temperature ? "%s C" : "%s %%", value);
    centered(text, 111, 3);
    centered("COVER SENSOR", 170, 2);
    centered("1s OR HOLD TOUCH4", 199, 1, SECONDARY);
  }
}

void DisplayManager::drawEnvironmentReminder(const ParentState& state,
                                             EnvironmentWarning reminder, int y) {
  char value[16];
  char text[40];
  if (reminder == EnvironmentWarning::Both || reminder == EnvironmentWarning::HighTemperature ||
      reminder == EnvironmentWarning::LowTemperature) {
    oneDecimal(state.telemetry.temperatureC, value, sizeof(value));
    snprintf(text, sizeof(text), "%s TEMP: %s C",
             state.telemetry.temperatureC < Config::TEMPERATURE_LOW_C ? "LOW" : "HIGH", value);
    centered(text, y, 1, ST77XX_YELLOW);
    y += 12;
  }
  if (reminder == EnvironmentWarning::Both || reminder == EnvironmentWarning::HighHumidity ||
      reminder == EnvironmentWarning::LowHumidity) {
    oneDecimal(state.telemetry.humidityPct, value, sizeof(value));
    snprintf(text, sizeof(text), "%s HUMIDITY: %s%%",
             state.telemetry.humidityPct < Config::HUMIDITY_LOW_PCT ? "LOW" : "HIGH", value);
    centered(text, y, 1, ST77XX_YELLOW);
  }
}

void DisplayManager::draw(const ParentState& state, View view, bool stale, bool clockReady,
                          uint32_t epoch, bool offlineMuted,
                          const InstantNotification* notification, EnvironmentWarning environment,
                          EnvironmentWarning reminder) {
  carrier.display.fillScreen(ST77XX_BLACK);
  if (view == View::Connecting || view == View::Lost) {
    centered("PARENT UNIT", 28, 1, SECONDARY);
    if (view == View::Lost) {
      centered("CONNECTION", 76, 2);
      centered("LOST", 108, 3);
      centered("Reconnecting...", 155, 1, SECONDARY);
    } else {
      centered("CONNECTING", 90, 2);
      centered("Please wait", 140, 1, SECONDARY);
    }
    return;
  }
  if (view == View::Offline) {
    centered("CHILD", 40, 3, ST77XX_RED);
    centered("OFFLINE", 75, 3, ST77XX_RED);
    char text[40] = "Last seen: unknown";
    if (state.lastSeen) {
      char time[6];
      TimeUtils::formatUtcTime(state.lastSeen, time, sizeof(time));
      snprintf(text, sizeof(text), "Last seen: %s UTC", time);
    }
    centered(text, 116, 1, SECONDARY);
    if (offlineMuted) {
      centered("LIGHT ALARM", 147, 2, SECONDARY);
      centered("MUTED", 180, 3, ST77XX_GREEN);
    } else {
      centered("TURN LEDS OFF", 145, 2);
      centered("1 > 2 > 3", 176, 3);
      centered("TOUCH IN ORDER", 211, 1, SECONDARY);
    }
    return;
  }
  if (view == View::Environment) {
    drawEnvironment(state, environment);
    return;
  }
  if (view == View::Instant) {
    drawInstant(*notification);
    return;
  }
  if (view == View::Telemetry) {
    drawTelemetry(state, stale, clockReady, epoch);
    return;
  }
  centered(state.childStatus == ChildStatus::Online ? "CHILD ONLINE" : "CHILD UNKNOWN",
           27, 1, state.childStatus == ChildStatus::Online ? ST77XX_GREEN : SECONDARY);
  if (view == View::Waiting) {
    centered("WAITING", 90, 3);
    centered("Waiting for child status", 140, 1, SECONDARY);
  } else if (view == View::Active) {
    centered("ACTIVE", 90, 3);
    if (reminder != EnvironmentWarning::None) drawEnvironmentReminder(state, reminder, 140);
    else centered("No event recorded", 140, 1, SECONDARY);
  } else {
    const bool hasReminder = reminder != EnvironmentWarning::None;
    centered(state.activity == Activity::Sleep ? "SLEEP" : "WALK", 61, 3);
    if (hasReminder) drawEnvironmentReminder(state, reminder, 90);
    drawDuration(state, clockReady, epoch, hasReminder);
    char time[6];
    char text[32];
    TimeUtils::formatUtcTime(state.startedAt, time, sizeof(time));
    snprintf(text, sizeof(text), "Started: %s UTC", time);
    centered(text, hasReminder ? 164 : 148, 1, SECONDARY);
    if (state.activityMayBeStale) centered("Last known event", hasReminder ? 184 : 173, 1, ST77XX_YELLOW);
    else if (!clockReady || epoch < state.startedAt)
      centered("Waiting for UTC clock", hasReminder ? 184 : 173, 1, SECONDARY);
  }
  centered("HOLD 0: MEASUREMENTS", 205, 1, SECONDARY);
}

void DisplayManager::update(const ParentState& state, bool connected, bool touch0Held,
                            bool clockReady, uint32_t epoch, bool offlineMuted,
                            const InstantNotification* notification, EnvironmentWarning environment,
                            EnvironmentWarning reminder) {
  if (connected) everConnected = true;
  const View view = !connected ? (everConnected ? View::Lost : View::Connecting)
    : state.childStatus == ChildStatus::Offline ? View::Offline
    : environment != EnvironmentWarning::None ? View::Environment
    : notification ? View::Instant
    : touch0Held ? View::Telemetry
    : state.childStatus == ChildStatus::Unknown ? View::Waiting
    : state.activity == Activity::None ? View::Active : View::Duration;
  bool stale = state.telemetry.available &&
    static_cast<uint32_t>(millis() - state.telemetry.receivedAt) >= TELEMETRY_STALE_MS;
  if (state.telemetry.available && clockReady && epoch >= state.telemetry.sampleEpoch &&
      epoch - state.telemetry.sampleEpoch >= TELEMETRY_STALE_MS / 1000UL) stale = true;
  const uint32_t second = clockReady ? epoch : static_cast<uint32_t>(millis()) / 1000UL;
  const bool usableClock = clockReady && epoch >= state.startedAt;
  const bool changedContent = view == View::Telemetry ? state.revision != lastRevision
    : view == View::Environment ? environment != lastEnvironment ||
      state.telemetry.sampleEpoch != lastEnvironmentSample
    : view == View::Instant ? notification->eventId != lastNotificationId
    : view == View::Duration ? state.eventId != lastEventId || state.activity != lastActivity ||
      state.startedAt != lastStartedAt || state.activityMayBeStale != lastActivityStale ||
      usableClock != lastUsableClock
    : view == View::Offline ? state.lastSeen != lastSeen || offlineMuted != lastOfflineMuted : false;
  const bool redraw = !drawn || view != lastView || changedContent ||
    ((view == View::Active || view == View::Duration) &&
      (reminder != lastReminder || (reminder != EnvironmentWarning::None &&
        state.telemetry.sampleEpoch != lastEnvironmentSample))) ||
    (view == View::Telemetry && stale != lastStale) || clockReady != lastClockReady;
  if (redraw || (view == View::Telemetry && second != lastSecond)) {
    draw(state, view, stale, clockReady, epoch, offlineMuted, notification, environment, reminder);
  } else if (view == View::Duration && second != lastSecond) {
    drawDuration(state, clockReady, epoch, reminder != EnvironmentWarning::None);
  }
  drawn = true;
  lastView = view;
  lastRevision = state.revision;
  lastSecond = second;
  lastStale = stale;
  lastClockReady = clockReady;
  lastEventId = state.eventId;
  lastActivity = state.activity;
  lastStartedAt = state.startedAt;
  lastActivityStale = state.activityMayBeStale;
  lastUsableClock = usableClock;
  lastSeen = state.lastSeen;
  lastOfflineMuted = offlineMuted;
  lastNotificationId = notification ? notification->eventId : 0;
  lastEnvironment = environment;
  lastReminder = reminder;
  lastEnvironmentSample = state.telemetry.sampleEpoch;
}
