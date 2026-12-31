#pragma once

#include <math.h>
#include <stdint.h>

class TiltAlarm {
 public:
  void update(uint32_t now, bool valid, float x, float y, float z) {
    const float magnitude = sqrtf(x * x + y * y + z * z);
    if (!valid || !(magnitude >= 6.5f && magnitude <= 13.5f)) {
      // Impacts interrupt the timer. Only a missing sensor clears the alarm.
      pending = false;
      degrees = -1;
      if (!valid) tilted = false;
      return;
    }

    // Unit vector from 115 readings with the enclosure upright.
    const float upX = 0.012777f, upY = 0.003954f, upZ = 0.999911f;
    float dot = (x * upX + y * upY + z * upZ) / magnitude;
    if (dot > 1) dot = 1;
    if (dot < -1) dot = -1;
    degrees = lroundf(acosf(dot) * 57.29578f);

    // Compare before rounding. Trip at 70 degrees and clear below 55.
    const float cos70 = 0.34202014f, cos55 = 0.57357644f;
    const bool crossing = tilted ? dot > cos55 : dot <= cos70;
    if (!crossing) {
      pending = false;
    } else if (!pending) {
      pending = true;
      crossingSince = now;
    } else if (now - crossingSince >= (tilted ? 200u : 400u)) {
      tilted = !tilted;
      pending = false;
      blinkStart = now;
    }
  }

  bool active() const { return tilted; }
  int angle() const { return degrees; }
  bool ledOn(uint32_t now) const {
    return tilted && (now - blinkStart) % 500u < 250u;
  }

 private:
  bool tilted = false;
  bool pending = false;
  int degrees = -1;
  uint32_t crossingSince = 0;
  uint32_t blinkStart = 0;
};
