#include <assert.h>
#include <math.h>
#include "../station/tilt.h"
#include "../station/weather.h"

static void sample(TiltAlarm &alarm, uint32_t ms, float degrees) {
  const float radians = degrees * 0.017453293f;
  alarm.update(ms, true, 0, 9.81f * sinf(radians), 9.81f * cosf(radians));
}

static void tripAndClear() {
  TiltAlarm alarm;
  sample(alarm, 0, 69);
  sample(alarm, 500, 71);
  sample(alarm, 899, 71);
  assert(!alarm.active());
  sample(alarm, 900, 71);
  assert(alarm.active() && alarm.angle() == 71);
  assert(alarm.ledOn(900) && alarm.ledOn(1149));
  assert(!alarm.ledOn(1150) && alarm.ledOn(1400));

  sample(alarm, 1500, 60);
  sample(alarm, 2000, 56);
  assert(alarm.active());
  sample(alarm, 2100, 54);
  sample(alarm, 2299, 54);
  assert(alarm.active());
  sample(alarm, 2300, 54);
  assert(!alarm.active() && !alarm.ledOn(2300));
}

static void interruptedTilt() {
  TiltAlarm alarm;
  sample(alarm, 0, 90);
  sample(alarm, 350, 30);
  sample(alarm, 400, 90);
  assert(!alarm.active());
  alarm.update(750, true, 0, 0, 0);
  assert(alarm.angle() == -1);
  sample(alarm, 800, 90);
  assert(!alarm.active());
  sample(alarm, 1200, 90);
  assert(alarm.active());

  alarm.update(1250, true, 0, 0, 24);
  assert(alarm.active() && alarm.angle() == -1);
  alarm.update(1300, false, 0, 0, 0);
  assert(!alarm.active() && alarm.angle() == -1);
}

static void millisWrap() {
  TiltAlarm alarm;
  const uint32_t start = UINT32_MAX - 199;
  sample(alarm, start, 90);
  sample(alarm, 199, 90);
  assert(!alarm.active());
  sample(alarm, 200, 90);
  assert(alarm.active());

  TiltAlarm clearing;
  sample(clearing, UINT32_MAX - 550, 90);
  sample(clearing, UINT32_MAX - 150, 90);
  sample(clearing, UINT32_MAX - 50, 0);
  assert(clearing.ledOn(98) && !clearing.ledOn(99));
  sample(clearing, 148, 0);
  assert(clearing.active());
  sample(clearing, 149, 0);
  assert(!clearing.active());
}

static void airPacket() {
  uint8_t data[] = {0x08, 0x80, 0x00, 0x06, 0x00, 0x00, 0xA6};
  float celsius, humidity;
  assert(decodeAHT20(data, celsius, humidity));
  assert(celsius == 25 && humidity == 50);
  data[1] ^= 1;
  assert(!decodeAHT20(data, celsius, humidity));
}

static void pressurePacket() {
  BmpTrim trim;
  uint8_t calibration[24] = {};
  assert(!trim.load(calibration));
  calibration[1] = 0x60;
  calibration[7] = 0x90;  // P1 = 36864
  calibration[18] = 0xE0;
  calibration[19] = 0xFC;  // P7 = -800
  assert(trim.load(calibration));

  // (2^20 - 0x70000) * 6250 / P1 = 100000 Pa, plus P7 / 16 = -50 Pa.
  uint8_t data[] = {0x70, 0, 0, 0x60, 0, 0};
  float pressure;
  assert(trim.pressure(data, pressure));
  assert(fabsf(pressure - 999.50f) < 0.01f);
  data[0] = 0x80;
  assert(!trim.pressure(data, pressure));
}

int main() {
  tripAndClear();
  interruptedTilt();
  millisWrap();
  airPacket();
  pressurePacket();
}
