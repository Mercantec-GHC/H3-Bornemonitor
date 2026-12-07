#pragma once
#include <Arduino_MKRIoTCarrier.h>
#include "ParentState.h"
#include "DismissButton.h"

class AlarmManager {
public:
  explicit AlarmManager(MKRIoTCarrier& carrier);
  void begin();
  void setChildStatus(ChildStatus status);
  void setEnvironment(float temperatureC, float humidityPct);
  void setEnvironmentEnabled(bool enabled);
  EnvironmentWarning environmentWarning() const;
  EnvironmentWarning environmentReminder() const;
  // Input processing is safe inside the local Wi-Fi wait callback.
  void updateInputs(uint8_t touchMask);
  void updateTouch(uint8_t touchMask, uint32_t now);
  void updateHand(bool covered, uint32_t now, bool ready);
  uint32_t handHoldProgressMs(uint32_t now) const {
    return environmentHandHolding ? now - environmentHandStartedAt : 0;
  }
  bool needsHandUncover() const { return !environmentHandArmed; }
  // Apply hardware outputs from loop(), outside network callbacks.
  void updateOutputs(bool notificationVisible = false);
  bool isMuted() const { return offlineActive && muted; }
  bool isOfflineActive() const { return offlineActive; }
  bool ledsAreOff() const { return ledColor == 0; }

private:
  EnvironmentWarning environmentState(bool dismissed) const;
  void updateOfflineSequence(uint8_t previousTouches, unsigned long now);
  void dismissEnvironment();
  void resetEnvironmentInputs();
  DismissButton dismissButton;
  MKRIoTCarrier& carrier;
  bool offlineActive = false;
  bool muted = false;
  bool pendingBeep = false;
  uint32_t ledColor = 0;
  bool clearSound = false;
  uint8_t rawTouches = 0;
  uint8_t stableTouches = 0;
  uint8_t muteStep = 0;
  bool inputArmed = false;
  unsigned long touchChangedAt = 0;
  unsigned long sequenceStartedAt = 0;
  bool environmentEnabled = false;
  bool temperatureActive = false;
  bool humidityActive = false;
  bool temperatureLow = false;
  bool humidityLow = false;
  bool temperatureDismissed = false;
  bool humidityDismissed = false;
  bool pendingTemperatureBeep = false;
  bool environmentSoundPlaying = false;
  bool environmentHandArmed = false;
  bool environmentHandHolding = false;
  uint32_t environmentHandStartedAt = 0;
  uint32_t lastEnvironmentHandAt = 0;
};
