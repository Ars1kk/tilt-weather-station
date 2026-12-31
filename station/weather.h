#pragma once

#include <stdint.h>

// Both sensors pack a 20-bit reading into the top bits of three bytes.
inline uint32_t read20(const uint8_t *p) {
  return (uint32_t(p[0]) << 12) | (uint16_t(p[1]) << 4) | (p[2] >> 4);
}

inline bool decodeAHT20(const uint8_t *data, float &celsius, float &humidity) {
  if ((data[0] & 0x88) != 0x08) return false;  // Busy or uncalibrated
  uint8_t crc = 0xFF;
  for (uint8_t i = 0; i < 6; ++i) {
    crc ^= data[i];
    for (uint8_t bit = 0; bit < 8; ++bit) {
      crc = (crc << 1) ^ ((crc & 0x80) ? 0x31 : 0);
    }
  }
  if (crc != data[6]) return false;

  const uint32_t rawT = (uint32_t(data[3] & 15) << 16) | (uint16_t(data[4]) << 8) | data[5];
  celsius = rawT * (200.0f / 1048576.0f) - 50.0f;
  humidity = read20(data + 1) * (100.0f / 1048576.0f);
  return celsius >= -40 && celsius <= 85;
}

// BMP280 calibration registers 0x88 through 0x9F. Only T1 and P1 are unsigned.
struct BmpTrim {
  uint16_t t1, p1;
  int16_t t2, t3, p2, p3, p4, p5, p6, p7, p8, p9;

  bool load(const uint8_t *bytes) {
    uint16_t c[12];
    for (uint8_t i = 0; i < 12; ++i) {
      c[i] = bytes[2 * i] | (uint16_t(bytes[2 * i + 1]) << 8);
    }
    if (!c[0] || !c[3] || c[0] == 0xFFFF || c[3] == 0xFFFF) return false;
    t1 = c[0]; t2 = c[1]; t3 = c[2];
    p1 = c[3]; p2 = c[4]; p3 = c[5];
    p4 = c[6]; p5 = c[7]; p6 = c[8];
    p7 = c[9]; p8 = c[10]; p9 = c[11];
    return true;
  }

  bool pressure(const uint8_t *data, float &hPa) const {
    const uint32_t rawP = read20(data);
    const uint32_t rawT = read20(data + 3);
    if (!rawP || !rawT || rawP == 0x80000UL || rawT == 0x80000UL) return false;

    // The BMP280 die temperature is used only for pressure compensation.
    // Bosch BST-BMP280-DS001, sections 3.11 and 8.
    const float d = rawT / 131072.0f - t1 / 8192.0f;
    const float fine = d * (8.0f * t2 + d * t3);
    const float k = fine * 0.5f - 64000.0f;
    const float offset = p4 * 65536.0f + k * (p5 * 0.5f + k * p6 / 131072.0f);
    const float scale = p1 * (1.0f + k * (p2 + k * p3 / 524288.0f) / 17179869184.0f);
    if (scale <= 0) return false;
    const float p = (1048576.0f - rawP - offset / 4096.0f) * 6250.0f / scale;
    const float correction = p7 + p * (p8 / 32768.0f + p * p9 / 2147483648.0f);
    hPa = (p + correction / 16.0f) / 100.0f;
    return hPa >= 300 && hPa <= 1100;
  }
};
