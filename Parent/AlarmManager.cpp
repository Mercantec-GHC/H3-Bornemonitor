#include "AlarmManager.h"
#include "Config.h"
#include <math.h>

AlarmManager::AlarmManager(MKRIoTCarrier& carrier) : carrier(carrier) {}

void AlarmManager::begin() {
  offlineActive = muted = pendingBeep = clearSound = false;
  ledColor = 0;
  rawTouches = stableTouches = muteStep = 0;
  inputArmed = false;
  touchChangedAt = sequenceStartedAt = millis();
  environmentEnabled = temperatureActive = humidityActive = false;
  temperatureLow = humidityLow = false;
  temperatureDismissed = humidityDismissed = pendingTemperatureBeep = false;
  environmentSoundPlaying = false;
  resetEnvironmentInputs();
  environmentHandStartedAt = lastEnvironmentHandAt = 0;
  carrier.Buzzer.noSound();
  carrier.leds.clear();
  carrier.leds.show();
}

void AlarmManager::setChildStatus(ChildStatus status) {

  if (status == ChildStatus::Unknown) return;
  if (status == ChildStatus::Online) {
    if (offlineActive) {
      clearSound = true;
      resetEnvironmentInputs();
    }
    offlineActive = false;
    muted = false;
    pendingBeep = false;
    muteStep = 0;
    inputArmed = false;
  } else if (!offlineActive) {
    resetEnvironmentInputs();
    offlineActive = true;
    muted = false;
    pendingBeep = true;
    muteStep = 0;
    inputArmed = stableTouches == 0 && rawTouches == 0;
  }
}

EnvironmentWarning AlarmManager::environmentWarning() const {
  return environmentState(false);
}

EnvironmentWarning AlarmManager::environmentReminder() const {
  return environmentState(true);
}

EnvironmentWarning AlarmManager::environmentState(bool dismissed) const {
  if (!environmentEnabled || offlineActive) return EnvironmentWarning::None;
  const bool temperature = temperatureActive && temperatureDismissed == dismissed;
  const bool humidity = humidityActive && humidityDismissed == dismissed;
  return temperature && humidity ? EnvironmentWarning::Both
    : temperature ? (temperatureLow ? EnvironmentWarning::LowTemperature : EnvironmentWarning::HighTemperature)
    : humidity ? (humidityLow ? EnvironmentWarning::LowHumidity : EnvironmentWarning::HighHumidity)
    : EnvironmentWarning::None;
}

void AlarmManager::setEnvironment(float temperatureC, float humidityPct) {
  if (!isfinite(temperatureC) || !isfinite(humidityPct) || humidityPct < 0 || humidityPct > 100) return;
  const bool newTemperatureLow = temperatureC < Config::TEMPERATURE_LOW_C;
  const bool newHumidityLow = humidityPct < Config::HUMIDITY_LOW_PCT;
  const bool newTemperature = newTemperatureLow || temperatureC > Config::TEMPERATURE_HIGH_C;
  const bool newHumidity = newHumidityLow || humidityPct > Config::HUMIDITY_HIGH_PCT;
  if (newTemperature && (!temperatureActive || newTemperatureLow != temperatureLow)) {
    temperatureDismissed = false;
    pendingTemperatureBeep = true;
    resetEnvironmentInputs();
  } else if (!newTemperature) {
    temperatureDismissed = false;
    pendingTemperatureBeep = false;
  }
  if (newHumidity && (!humidityActive || newHumidityLow != humidityLow)) {
    humidityDismissed = false;
    resetEnvironmentInputs();
  } else if (!newHumidity) {
    humidityDismissed = false;
  }
  temperatureActive = newTemperature;
  humidityActive = newHumidity;
  temperatureLow = newTemperatureLow;
  humidityLow = newHumidityLow;
}

void AlarmManager::setEnvironmentEnabled(bool enabled) {
  if (enabled != environmentEnabled) {
    resetEnvironmentInputs();
  }
  environmentEnabled = enabled;
}

void AlarmManager::updateInputs(uint8_t touchMask) {
  const unsigned long now = millis();
  if (muteStep && now - sequenceStartedAt >= Config::ALARM_MUTE_TIMEOUT_MS) muteStep = 0;
  if (touchMask != rawTouches) {
    rawTouches = touchMask;
    touchChangedAt = now;
  }
  if (rawTouches != stableTouches && now - touchChangedAt >= Config::ALARM_TOUCH_DEBOUNCE_MS) {
    const uint8_t previous = stableTouches;
    stableTouches = rawTouches;
    updateOfflineSequence(previous, now);
  }
}

void AlarmManager::updateTouch(uint8_t touchMask, uint32_t now) {
  if (dismissButton.update(environmentWarning() != EnvironmentWarning::None, touchMask, now)) {
    dismissEnvironment();
  }
}

void AlarmManager::resetEnvironmentInputs() {
  dismissButton.reset();
  environmentHandArmed = environmentHandHolding = false;
}

void AlarmManager::dismissEnvironment() {
  if (temperatureActive) temperatureDismissed = true;
  if (humidityActive) humidityDismissed = true;
  pendingTemperatureBeep = false;
  resetEnvironmentInputs();
}

void AlarmManager::updateHand(bool covered, uint32_t now, bool ready) {
  if (environmentWarning() == EnvironmentWarning::None) {
    resetEnvironmentInputs();
    return;
  }
  if (!ready || now - lastEnvironmentHandAt > Config::HAND_SAMPLE_TIMEOUT_MS) {
    environmentHandHolding = false;
  }
  lastEnvironmentHandAt = now;
  if (!ready) return;
  if (!covered) {
    environmentHandArmed = true;
    environmentHandHolding = false;
    return;
  }
  // A hand already covering another message must be removed before this alarm.
  if (!environmentHandArmed) return;
  if (!environmentHandHolding) {
    environmentHandHolding = true;
    environmentHandStartedAt = now;
  } else if (now - environmentHandStartedAt >= Config::HAND_HOLD_MS) {
    dismissEnvironment();
  }
}

void AlarmManager::updateOfflineSequence(uint8_t previous, unsigned long now) {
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

void AlarmManager::updateOutputs(bool notificationVisible) {
  const EnvironmentWarning warning = environmentWarning();
  const bool temperatureWarning = warning == EnvironmentWarning::HighTemperature ||
    warning == EnvironmentWarning::LowTemperature || warning == EnvironmentWarning::Both;
  const uint32_t desiredColor = offlineActive
    ? (muted ? 0 : carrier.leds.Color(Config::OFFLINE_LED_RED, 0, 0))
    : warning != EnvironmentWarning::None ? carrier.leds.Color(Config::ENV_LED_LEVEL, Config::ENV_LED_LEVEL, 0)
    : notificationVisible ? carrier.leds.Color(0, Config::NOTIFICATION_LED_GREEN, 0) : 0;
  if (desiredColor != ledColor) {
    if (desiredColor) carrier.leds.fill(desiredColor);
    else carrier.leds.clear();
    carrier.leds.show();
    ledColor = desiredColor;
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
    environmentSoundPlaying = false;
  } else if (pendingTemperatureBeep && temperatureWarning) {
    tone(carrier.Buzzer.getPin(), Config::ENV_BEEP_FREQUENCY_HZ, Config::ENV_BEEP_DURATION_MS);
    pendingTemperatureBeep = false;
    environmentSoundPlaying = true;
  } else if (environmentSoundPlaying && !temperatureWarning) {
    carrier.Buzzer.noSound();
    environmentSoundPlaying = false;
  }
}
