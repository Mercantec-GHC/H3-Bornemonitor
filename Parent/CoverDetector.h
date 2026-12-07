#pragma once
#include <stdint.h>

class CoverDetector {
public:
  void sampleProximity(int value, uint32_t now, bool learnBackground);
  void sampleLight(int value, uint32_t now, bool learnBackground);
  void update(uint32_t now);
  bool ready() const { return readyValue; }
  bool covered() const { return coveredValue; }
  int proximity() const { return proximityValue; }
  float lightDropPercent() const { return lightDrop; }
  bool proximityCovered() const { return freshProximityCovered; }
  bool lightCovered() const { return freshLightCovered; }

private:
  static void learn(float value, float& baseline, uint8_t& samples,
                    bool learnBackground, bool covered);
  int proximityValue = -1;
  float proximityBaseline = 0;
  float lightBaseline = 0;
  float lightDrop = 0;
  uint8_t proximitySamples = 0;
  uint8_t lightSamples = 0;
  uint32_t lastProximity = 0;
  uint32_t lastLight = 0;
  bool proximityValid = false;
  bool lightValid = false;
  bool proximityLatched = false;
  bool lightLatched = false;
  bool readyValue = false;
  bool coveredValue = false;
  bool freshProximityCovered = false;
  bool freshLightCovered = false;
};
