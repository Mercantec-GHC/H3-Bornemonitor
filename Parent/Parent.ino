#include <Arduino_MKRIoTCarrier.h>
#include "NetworkManager.h"
#include "ParentState.h"
#include "MessageHandler.h"
#include "DisplayManager.h"
#include "AlarmManager.h"
#include "NotificationManager.h"
#include "CoverDetector.h"
#include "Config.h"
#include <RTCZero.h>

MKRIoTCarrier carrier;
NetworkManager network;
RTCZero rtc;
ParentState state;
MessageHandler messages(state);
DisplayManager display(carrier);
AlarmManager alarms(carrier);
NotificationManager notifications;
CoverDetector coverDetector;

bool timeReady = false;
bool clockAttempted = false;
unsigned long lastClockAttempt = 0;
bool rawTouch0 = false;
bool touch0Held = false;
unsigned long touchChangedAt = 0;
uint8_t currentTouches = 0;
bool handCovered = false;
bool handReady = false;
unsigned long lastHandPoll = 0;
unsigned long lastHandReport = 0;

void serviceLocalTasks() {
  // This callback also runs during network waits; use only local hardware here.
  carrier.Buttons.update();
  const bool current = carrier.Buttons.getTouch(TOUCH0);
  const unsigned long now = millis();
  if (current != rawTouch0) {
    rawTouch0 = current;
    touchChangedAt = now;
  }
  if (now - touchChangedAt >= 35UL) touch0Held = rawTouch0;
  uint8_t touches = current ? 1 : 0;
  if (carrier.Buttons.getTouch(TOUCH1)) touches |= (1 << 1);
  if (carrier.Buttons.getTouch(TOUCH2)) touches |= (1 << 2);
  if (carrier.Buttons.getTouch(TOUCH3)) touches |= (1 << 3);
  if (carrier.Buttons.getTouch(TOUCH4)) touches |= (1 << 4);
  currentTouches = touches;
  alarms.updateInputs(touches);
}

void handleMessage(const char* topic, const char* payload, size_t size) {
  const bool hadInstant = state.instantAvailable;
  const uint32_t previousInstantId = state.instantId;
  const MessageHandler::Result result = messages.handle(topic, payload, size,
      static_cast<uint32_t>(millis()));
  if (result == MessageHandler::Result::Updated) {
    alarms.setChildStatus(state.childStatus);
    if (state.instantAvailable && (!hadInstant || state.instantId != previousInstantId)) {
      if (notifications.enqueue(state.instantType, state.instantId, state.instantEpoch)) {
        Serial.println("[NOTICE] Instant event queued");
      } else {
        Serial.println("[NOTICE] Queue full or duplicate; notification not added");
      }
    }
    Serial.println("[DATA] State updated");
  }
  else if (result == MessageHandler::Result::Invalid) Serial.println("[DATA] Invalid message ignored");
}

void handleConnectionChange(bool connected) {
  if (!connected) messages.connectionLost();
}

void pollHandSensor() {
  const unsigned long now = millis();
  const bool learnBackground = notifications.pendingCount() == 0 && !notifications.needsUncover() &&
      alarms.ledsAreOff();
  // Learn the room/case background before a notification, then detect changes.
  if (now - lastHandPoll >= Config::HAND_POLL_MS) {
    lastHandPoll = now;
    if (carrier.Light.proximityAvailable()) {
      coverDetector.sampleProximity(carrier.Light.readProximity(), now, learnBackground);
    }
    if (carrier.Light.colorAvailable()) {
      int red, green, blue, clear;
      if (carrier.Light.readColor(red, green, blue, clear)) {
        coverDetector.sampleLight(clear, now, learnBackground);
      } else {
        coverDetector.sampleLight(-1, now, learnBackground);
      }
    }
  }
  coverDetector.update(now);
  handReady = coverDetector.ready();
  handCovered = coverDetector.covered();
}

void reportHandSensor() {
  const unsigned long now = millis();
  const bool environmentActive = alarms.environmentWarning() != EnvironmentWarning::None;
  if (!Config::HAND_DEBUG || (!notifications.visible() && !environmentActive) ||
      now - lastHandReport < Config::HAND_REPORT_MS) return;
  lastHandReport = now;
  Serial.print("[HAND] proximity=");
  Serial.print(coverDetector.proximity());
  Serial.print(" | light_drop_pct=");
  Serial.print(coverDetector.lightDropPercent(), 1);
  Serial.print(" | proximity_cover=");
  Serial.print(coverDetector.proximityCovered() ? "yes" : "no");
  Serial.print(" | light_cover=");
  Serial.print(coverDetector.lightCovered() ? "yes" : "no");
  Serial.print(" | ready=");
  Serial.print(handReady ? "yes" : "no");
  Serial.print(" | covered=");
  Serial.print(handCovered ? "yes" : "no");
  Serial.print(" | hold_ms=");
  Serial.print(environmentActive ? alarms.handHoldProgressMs(static_cast<uint32_t>(now))
                                : notifications.coverProgressMs(static_cast<uint32_t>(now)));
  Serial.print(" | needs_uncover=");
  Serial.println((environmentActive ? alarms.needsHandUncover() : notifications.needsUncover()) ? "yes" : "no");
}

void syncClock() {
  const unsigned long now = millis();
  const unsigned long interval = timeReady ? 3600000UL : 5000UL;
  if (clockAttempted && now - lastClockAttempt < interval) return;
  clockAttempted = true;
  lastClockAttempt = now;
  const unsigned long epoch = network.getNetworkTime();
  if (epoch < 1704067200UL) {
    Serial.println("[TIME] Waiting for NTP");
    return;
  }
  rtc.setEpoch(epoch);
  timeReady = true;
  Serial.println("[TIME] UTC clock synchronized");
}

void setup() {
  Serial.begin(9600);
  const unsigned long started = millis();
  while (!Serial && millis() - started < 3000UL) {}
  Serial.println("Parent monitor: home screen");
  carrier.withCase();
  if (!carrier.begin()) {
    Serial.println("Carrier could not start");
    while (true) delay(100);
  }
  rtc.begin();
  display.begin();
  alarms.begin();
  network.begin(serviceLocalTasks, handleMessage, handleConnectionChange);
  display.update(state, false, false, false, 0);
}

void loop() {
  serviceLocalTasks();
  network.update();
  const bool connected = network.isConnected();
  const uint32_t now = static_cast<uint32_t>(millis());
  const uint32_t epoch = timeReady ? static_cast<uint32_t>(rtc.getEpoch()) : 0;
  const bool freshTelemetry = state.telemetry.available && timeReady &&
      now - state.telemetry.receivedAt <= Config::ENV_DATA_TIMEOUT_MS &&
      epoch >= state.telemetry.sampleEpoch &&
      epoch - state.telemetry.sampleEpoch <= Config::ENV_DATA_TIMEOUT_MS / 1000UL;
  if (freshTelemetry) alarms.setEnvironment(state.telemetry.temperatureC, state.telemetry.humidityPct);
  alarms.setEnvironmentEnabled(connected && freshTelemetry);
  pollHandSensor();
  notifications.update(connected && state.childStatus != ChildStatus::Offline &&
      !alarms.isOfflineActive() && alarms.environmentWarning() == EnvironmentWarning::None,
      handCovered, static_cast<uint32_t>(millis()), handReady);
  // Pause event notifications before handling the gesture so it cannot clear both.
  alarms.updateTouch(currentTouches, static_cast<uint32_t>(millis()));
  alarms.updateHand(handCovered, static_cast<uint32_t>(millis()), handReady);
  notifications.updateTouch(currentTouches, static_cast<uint32_t>(millis()));
  const EnvironmentWarning environment = alarms.environmentWarning();
  reportHandSensor();
  alarms.updateOutputs(notifications.visible() != nullptr);
  syncClock();
  display.update(state, connected, touch0Held, timeReady,
      timeReady ? static_cast<uint32_t>(rtc.getEpoch()) : 0, alarms.isMuted(), notifications.visible(),
      environment, alarms.environmentReminder());
}
