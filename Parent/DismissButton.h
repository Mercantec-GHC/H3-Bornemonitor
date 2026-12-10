#pragma once
#include <stdint.h>
#include "Config.h"

class DismissButton {
public:
  void reset() {
    armed = holding = false;
    rawTouches = 0;
    changedAt = startedAt = 0;
  }

  bool update(bool active, uint8_t touches, uint32_t now) {
    if (!active) {
      reset();
      return false;
    }
    if (touches != rawTouches) {
      rawTouches = touches;
      changedAt = now;
      holding = false;
    }
    if (now - changedAt < Config::ALARM_TOUCH_DEBOUNCE_MS) return false;
    if (touches == 0) {
      armed = true;
      holding = false;
    } else if (touches != (1 << 4)) {
      armed = holding = false;
    } else if (armed) {
      if (!holding) {
        holding = true;
        startedAt = now;
      } else if (now - startedAt >= Config::DISMISS_TOUCH_HOLD_MS) {
        reset();
        return true;
      }
    }
    return false;
  }

private:
  bool armed = false;
  bool holding = false;
  uint8_t rawTouches = 0;
  uint32_t changedAt = 0;
  uint32_t startedAt = 0;
};
