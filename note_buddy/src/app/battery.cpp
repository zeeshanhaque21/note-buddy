#include "Arduino.h"
#include "../../globals.h"
#include "../../types.h"
#include "battery.h"
#include "draw.h"
#include "../../config.h"
#include <math.h>

static bool batAdcReady = false;

void batteryInit() {
  if (batAdcReady) return;
  pinMode(BAT_ADC_PIN, INPUT);
  // ADC_ATTENDB_MAX (= 12 dB attenuation) → 0–3.9 V range, correct for the
  // resistor-divided LiPo rail on this board.
  // ADC_ATTEN_DB_12 was the old name; it was renamed to ADC_ATTENDB_MAX in
  // ESP-IDF 5.x (Arduino-ESP32 3.x SDK).
  analogSetPinAttenuation(BAT_ADC_PIN, ADC_ATTENDB_MAX);
  analogReadMilliVolts(BAT_ADC_PIN);
  batAdcReady = true;
}

float readBatteryVoltage() {
  if (!batAdcReady) batteryInit();
  const int samples = 16;
  uint32_t sum = 0;
  for (int i = 0; i < samples; i++) { sum += analogReadMilliVolts(BAT_ADC_PIN); delay(2); }
  float mv = (float)sum / (float)samples;
  return (mv / 1000.0f) * 2.0f;
}

int batteryPercentFromVoltage(float v) {
  if (v >= 4.35f) return 100;
  if (v <= 3.20f) return 0;
  if (v >= 4.20f) return 100;
  const float volts[] = {3.20f, 3.40f, 3.70f, 3.90f, 4.20f};
  const int   pct[]   = {0,     25,    50,    75,    100};
  for (int i = 1; i < 5; i++) {
    if (v <= volts[i]) {
      float t = (v - volts[i-1]) / (volts[i] - volts[i-1]);
      int p = pct[i-1] + (int)((pct[i] - pct[i-1]) * t + 0.5f);
      p = ((p + 2) / 5) * 5;
      return constrain(p, 0, 100);
    }
  }
  return 100;
}

int readBatteryPercent() {
  float v = readBatteryVoltage();
  if (v <= 0.1f) return -1;
  return batteryPercentFromVoltage(v);
}

// No dedicated charge-status pin on this board. A LiPo only sits above ~4.30 V
// while a charger is actively pushing it (it rests at ~4.2 V), so use that as a
// charging heuristic.
bool isBatteryCharging() {
  return readBatteryVoltage() > 4.30f;
}

// A 1 px track with a 4 px charge arc from 12 o'clock clockwise, filled pixel by pixel (by radius and angle) so
// the arc edge is smooth instead of a chain of dots.
void drawBatteryRing(int percent) {
  const int cx = 100, cy = 100, r = 82;
  strokeCircle(cx, cy, r, 1, BLACK);
  if (percent < 0) return;
  percent = constrain(percent, 0, 100);
  const float endDeg = 360.0f * percent / 100.0f;
  const float rIn = r - 1.5f, rOut = r + 2.5f;
  for (int y = cy - r - 3; y <= cy + r + 3; y++) {
    for (int x = cx - r - 3; x <= cx + r + 3; x++) {
      float dx = x - cx, dy = y - cy;
      float d2 = dx * dx + dy * dy;
      if (d2 < rIn * rIn || d2 > rOut * rOut) continue;
      float deg = atan2f(dx, -dy) * 180.0f / PI;
      if (deg < 0) deg += 360.0f;
      if (deg <= endDeg) px(x, y, BLACK);
    }
  }
}
