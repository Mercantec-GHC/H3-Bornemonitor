#pragma once
#include <Arduino_MKRIoTCarrier.h>
#include "ParentState.h"

class AlarmManager {
public:
  explicit AlarmManager(MKRIoTCarrier& carrier);
  void begin();
  void setChildStatus(ChildStatus status);
  // Input processing is safe inside the local Wi-Fi wait callback.
  void updateInputs(uint8_t touchMask);
  // Apply hardware outputs from loop(), outside network callbacks.
  void updateOutputs();
  bool isMuted() const { return offlineActive && muted; }

private:
  MKRIoTCarrier& carrier;
  bool offlineActive = false;
  bool muted = false;
  bool pendingBeep = false;
  bool ledsOn = false;
  bool clearSound = false;
  uint8_t rawTouches = 0;
  uint8_t stableTouches = 0;
  uint8_t muteStep = 0;
  bool inputArmed = false;
  unsigned long touchChangedAt = 0;
  unsigned long sequenceStartedAt = 0;
};
