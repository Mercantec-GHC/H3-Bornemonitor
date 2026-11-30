#include "AlarmManager.h"
#include "Config.h"

AlarmManager::AlarmManager(MKRIoTCarrier& carrier) : carrier(carrier) {}

void AlarmManager::begin() {
  offlineActive = muted = pendingBeep = ledsOn = clearSound = false;
  rawTouches = stableTouches = muteStep = 0;
  inputArmed = false;
  touchChangedAt = sequenceStartedAt = millis();
  carrier.Buzzer.noSound();
  carrier.leds.clear();
  carrier.leds.show();
}

void AlarmManager::setChildStatus(ChildStatus status) {
  // A local connection failure does not confirm that the child is online.
  if (status == ChildStatus::Unknown) return;
  if (status == ChildStatus::Online) {
    if (offlineActive) clearSound = true;
    offlineActive = false;
    muted = false;
    pendingBeep = false;
    muteStep = 0;
    inputArmed = false;
  } else if (!offlineActive) {
    offlineActive = true;
    muted = false;
    pendingBeep = true;
    muteStep = 0;
    inputArmed = stableTouches == 0 && rawTouches == 0;
  }
}

void AlarmManager::updateInputs(uint8_t touchMask) {
  const unsigned long now = millis();
  if (muteStep && now - sequenceStartedAt >= Config::ALARM_MUTE_TIMEOUT_MS) muteStep = 0;
  if (touchMask != rawTouches) {
    rawTouches = touchMask;
    touchChangedAt = now;
  }
  if (rawTouches == stableTouches || now - touchChangedAt < Config::ALARM_TOUCH_DEBOUNCE_MS) return;
  const uint8_t previous = stableTouches;
  stableTouches = rawTouches;
  if (!offlineActive || muted) {
    muteStep = 0;
    inputArmed = false;
    return;
  }
  if (stableTouches == 0) {
    inputArmed = true;
    return;
  }
  if (!inputArmed || previous != 0 || (stableTouches & (stableTouches - 1)) != 0) {
    inputArmed = false;
    muteStep = 0;
    return;
  }
  inputArmed = false;
  if (stableTouches == (1 << 1)) {
    muteStep = 1;
    sequenceStartedAt = now;
  } else if (stableTouches == (1 << 2) && muteStep == 1) {
    muteStep = 2;
  } else if (stableTouches == (1 << 3) && muteStep == 2) {
    muted = true;
    muteStep = 0;
  } else {
    muteStep = 0;
  }
}

void AlarmManager::updateOutputs() {
  const bool showRed = offlineActive && !muted;
  if (showRed != ledsOn) {
    if (showRed) carrier.leds.fill(carrier.leds.Color(Config::OFFLINE_LED_RED, 0, 0));
    else carrier.leds.clear();
    carrier.leds.show();
    ledsOn = showRed;
  }
  if (clearSound) {
    carrier.Buzzer.noSound();
    clearSound = false;
  }
  if (pendingBeep) {
    // The board timer stops the tone even if the main loop is waiting for Wi-Fi.
    tone(carrier.Buzzer.getPin(), Config::OFFLINE_BEEP_FREQUENCY_HZ,
         Config::OFFLINE_BEEP_DURATION_MS);
    pendingBeep = false;
  }
}
