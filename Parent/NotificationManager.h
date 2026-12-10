#pragma once
#include "ParentState.h"
#include "DismissButton.h"
#include <stddef.h>

class NotificationManager {
public:
  bool enqueue(InstantType type, uint32_t eventId, uint32_t epoch);
  void update(bool canShow, bool handCovered, uint32_t now, bool proximityReady = true);
  void updateTouch(uint8_t touchMask, uint32_t now);
  const InstantNotification* visible() const { return showing ? &queue[head] : nullptr; }
  size_t pendingCount() const { return count; }
  bool needsUncover() const { return requireUncover; }
  uint32_t coverProgressMs(uint32_t now) const {
    return showing && coverTracking ? now - coverStartedAt : 0;
  }

private:
  void dismiss();
  DismissButton dismissButton;
  static constexpr size_t CAPACITY = 16;
  InstantNotification queue[CAPACITY] = {};
  size_t head = 0;
  size_t count = 0;
  bool showing = false;
  uint32_t visibleTime = 0;
  uint32_t lastTick = 0;
  bool requireUncover = false;
  bool coverTracking = false;
  uint32_t coverStartedAt = 0;
};
