#include "CoverDetector.h"
#include "Config.h"

void CoverDetector::learn(float value, float& baseline, uint8_t& samples,
                           bool learnBackground, bool covered) {
  if (samples < Config::HAND_BASELINE_SAMPLES) {
    ++samples;
    baseline += (value - baseline) / samples;
  } else if (learnBackground) {
    baseline += (value - baseline) / 8.0f;
  } else if (!covered && value > baseline) {
    // A brighter/farther sample is clear evidence of an uncovered sensor.
    baseline = value;
  }
}

void CoverDetector::sampleProximity(int value, uint32_t now, bool learnBackground) {
  proximityValue = value;
  proximityValid = value >= 0 && value <= 255;
  if (!proximityValid) return;
  lastProximity = now;
  learn(value, proximityBaseline, proximitySamples, learnBackground, proximityLatched);
  if (proximitySamples < Config::HAND_BASELINE_SAMPLES) return;
  const float change = proximityBaseline > value ? proximityBaseline - value : 0;
  const float signal = change * Config::HAND_SENSITIVITY_MULTIPLIER;
  // The library returns an inverted proximity value: 255 far, 0 near.
  if (signal >= 255 - Config::HAND_NEAR_MAX) proximityLatched = true;
  else if (signal <= 255 - Config::HAND_RELEASE_MIN) proximityLatched = false;
}

void CoverDetector::sampleLight(int value, uint32_t now, bool learnBackground) {
  lightValid = value >= 0 && value <= 65535;
  if (!lightValid) return;
  lastLight = now;
  // Freeze the light reference while notifications are queued. Their green LEDs
  // must not raise the background and leave a false cover after they turn off.
  if (learnBackground) learn(value, lightBaseline, lightSamples, true, lightLatched);
  if (lightSamples < Config::HAND_BASELINE_SAMPLES ||
      lightBaseline < Config::HAND_LIGHT_MIN_BASELINE) {
    lightLatched = false;
    lightDrop = 0;
    return;
  }
  lightDrop = value < lightBaseline ? 100.0f * (lightBaseline - value) / lightBaseline : 0;
  const float signal = lightDrop * Config::HAND_SENSITIVITY_MULTIPLIER;
  if (signal >= Config::HAND_LIGHT_COVER_DROP_PCT) lightLatched = true;
  else if (signal <= Config::HAND_LIGHT_RELEASE_DROP_PCT) lightLatched = false;
}

void CoverDetector::update(uint32_t now) {
  const bool proximityFresh = proximityValid &&
    proximitySamples >= Config::HAND_BASELINE_SAMPLES &&
    now - lastProximity <= Config::HAND_SAMPLE_TIMEOUT_MS;
  const bool lightFresh = lightValid && lightSamples >= Config::HAND_BASELINE_SAMPLES &&
    lightBaseline >= Config::HAND_LIGHT_MIN_BASELINE &&
    now - lastLight <= Config::HAND_SAMPLE_TIMEOUT_MS;
  freshProximityCovered = proximityFresh && proximityLatched;
  freshLightCovered = lightFresh && lightLatched;
  coveredValue = freshProximityCovered || freshLightCovered;
  // A stale covered channel must not look like the hand was removed.
  const bool uncertainCover = (proximityLatched && !proximityFresh) ||
                              (lightLatched && !lightFresh);
  readyValue = coveredValue || (!uncertainCover && (proximityFresh || lightFresh));
}
