#include "NotificationManager.h"
#include "Config.h"

bool NotificationManager::enqueue(InstantType type, uint32_t eventId, uint32_t epoch) {
  if (eventId == 0 || count == CAPACITY) return false;
  for (size_t i = 0; i < count; ++i) {
    if (queue[(head + i) % CAPACITY].eventId == eventId) return false;
  }
  InstantNotification& item = queue[(head + count) % CAPACITY];
  item.type = type;
  item.eventId = eventId;
  item.epoch = epoch;
  ++count;
  return true;
}

void NotificationManager::dismiss() {
  dismissButton.reset();
  head = (head + 1) % CAPACITY;
  --count;
  showing = false;
  visibleTime = 0;
  coverTracking = false;
}

void NotificationManager::update(bool canShow, bool handCovered, uint32_t now, bool proximityReady) {
 
  if (proximityReady && !handCovered) requireUncover = false;
  if (count == 0) {
    showing = false;
    dismissButton.reset();
    return;
  }
  if (showing) {
    const uint32_t delta = now - lastTick;
    if (delta >= Config::NOTIFICATION_TIMEOUT_MS - visibleTime) {
      dismiss();
      return;
    }
    visibleTime += delta;
  }
  lastTick = now;
  if (!canShow) {
    dismissButton.reset();
    
    if (proximityReady && handCovered) requireUncover = true;
    showing = false;
    coverTracking = false;
    return;
  }
  if (!showing) {
    showing = true;
    dismissButton.reset();
    coverTracking = false;
  }
 
  if (!proximityReady) {
    coverTracking = false;
    return;
  }
  if (!handCovered) {
    coverTracking = false;
  } else if (!requireUncover) {
    if (!coverTracking) {
      coverTracking = true;
      coverStartedAt = now;
    } else if (now - coverStartedAt >= Config::HAND_HOLD_MS) {
      requireUncover = true;
      dismiss();
    }
  }
}

void NotificationManager::updateTouch(uint8_t touchMask, uint32_t now) {
  if (dismissButton.update(showing, touchMask, now)) {
    requireUncover = true;
    dismiss();
  }
}
