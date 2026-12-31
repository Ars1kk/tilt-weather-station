#include <Wire.h>
#include <RTClib.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADXL345_U.h>
#include "tilt.h"
#include "weather.h"

RTC_DS3231 rtc;
Adafruit_ADXL345_Unified accel(12345);
TiltAlarm alarm;
bool clockOK = false, accelOK = false;
uint8_t accelAddr = 0x53;

const uint8_t RED_PIN = 7;
bool lampTest = false, pinFault = false;
uint32_t testStart = 0;

bool responds(uint8_t address) {
  Wire.beginTransmission(address);
  return Wire.endTransmission() == 0;
}

uint8_t updateLamp(uint32_t now) {
  if (pinFault) return 4;
  if (now - testStart >= 60000UL) lampTest = false;
  const bool lit = lampTest || alarm.ledOn(now);
  const uint8_t level = lit ? HIGH : LOW;
  digitalWrite(RED_PIN, level);
  delayMicroseconds(8);
  if (digitalRead(RED_PIN) != level) {
    pinMode(RED_PIN, INPUT);
    pinFault = true;
    return 4;
  }
  if (lampTest) return 3;
  if (lit) return 2;
  return alarm.active() ? 1 : 0;
}

const uint8_t AHT_ADDR = 0x38;
uint8_t bmpAddr = 0;
BmpTrim trim;
bool envReady = false, airOK = false, pressureOK = false;
float airC = 0, humidity = 0, hPa = 0;

bool fetchBytes(uint8_t addr, uint8_t *data, uint8_t count) {
  if (Wire.requestFrom(addr, count) != count) return false;
  for (uint8_t i = 0; i < count; ++i) data[i] = Wire.read();
  return true;
}

bool readReg(uint8_t addr, uint8_t reg, uint8_t *data, uint8_t count) {
  Wire.beginTransmission(addr);
  Wire.write(reg);
  return Wire.endTransmission(false) == 0 && fetchBytes(addr, data, count);
}

bool sendAHT(uint8_t command, uint8_t param) {
  Wire.beginTransmission(AHT_ADDR);
  Wire.write(command);
  Wire.write(param);
  Wire.write(uint8_t(0));
  return Wire.endTransmission() == 0;
}

bool triggerAHT() {
  uint8_t status;
  if (!fetchBytes(AHT_ADDR, &status, 1) || (status & 0x80)) return false;
  if (!(status & 0x08)) {
    sendAHT(0xBE, 0x08);  // Allow a full cycle for calibration.
    return false;
  }
  return sendAHT(0xAC, 0x33);
}

bool initBarometer() {
  uint8_t id, bytes[24];
  for (uint8_t addr = 0x77; addr >= 0x76; --addr) {
    if (!readReg(addr, 0xD0, &id, 1) || id != 0x58) continue;
    if (readReg(addr, 0x88, bytes, sizeof bytes) && trim.load(bytes)) {
      bmpAddr = addr;
      return true;
    }
  }
  return false;
}

bool triggerBarometer() {
  if (!bmpAddr && !initBarometer()) return false;
  Wire.beginTransmission(bmpAddr);
  Wire.write(0xF4);
  Wire.write(0x31);  // Forced mode, temperature x1 and pressure x8
  return Wire.endTransmission() == 0;
}

bool readBarometer() {
  uint8_t status, data[6];
  if (!readReg(bmpAddr, 0xF3, &status, 1) || (status & 0x09)) return false;
  return readReg(bmpAddr, 0xF7, data, sizeof data) && trim.pressure(data, hPa);
}

void weatherTick(uint32_t now) {
  // Keep sampling the accelerometer while the weather sensors convert.
  static uint32_t started = 0;
  static bool first = true, busy = false, airStarted = false, pressureStarted = false;
  if (!busy) {
    if (!first && now - started < 2000) return;
    first = false;
    busy = true;
    started = now;
    airStarted = triggerAHT();
    pressureStarted = triggerBarometer();
    return;
  }
  if (now - started < 100) return;
  uint8_t data[7];
  airOK = airStarted && fetchBytes(AHT_ADDR, data, sizeof data)
          && decodeAHT20(data, airC, humidity);
  pressureOK = pressureStarted && readBarometer();
  if (!pressureOK) bmpAddr = 0;
  busy = false;
  envReady = true;
}

bool fast = false;

void readCommands(uint32_t now, bool clockReady) {
  static uint32_t lastFast = 0, lastDigit = 0;
  static char digits[11] = {};
  static uint8_t remaining = 0;

  // A partial time command must not block the 50 ms sampling loop.
  if (now - lastDigit > 150) remaining = 0;
  while (Serial.available()) {
    const int cmd = Serial.read();
    if (remaining && cmd >= '0' && cmd <= '9') {
      digits[10 - remaining] = cmd;
      lastDigit = now;
      if (--remaining == 0 && clockReady) {
        const uint32_t epoch = strtoul(digits, nullptr, 10);
        if (epoch >= 946684800UL && epoch < 4102444800UL) rtc.adjust(DateTime(epoch));
      }
      continue;
    }
    remaining = 0;
    switch (cmd) {
      case 'T': remaining = 10; lastDigit = now; break;
      case 'L': lampTest = true; testStart = now; break;
      case 'N': lampTest = false; break;
      case 'F': fast = true; lastFast = now; break;
      case 'S': fast = false; break;
    }
  }
  if (now - lastFast > 6000) fast = false;
}

void twoDigits(uint8_t n) {
  if (n < 10) Serial.print('0');
  Serial.print(n);
}

void printTime(bool clockReady) {
  if (fast) Serial.print('@');
  if (!clockReady) {
    Serial.print(F("--:--:--"));
    return;
  }
  const DateTime time = rtc.now();
  twoDigits(time.hour());
  Serial.print(':');
  twoDigits(time.minute());
  Serial.print(':');
  twoDigits(time.second());
}

void printMotion(bool valid, const sensors_vec_t &a, uint8_t lampCode) {
  if (!valid) {
    Serial.println(fast ? F(",ERR") : F(" | ADXL345 unavailable"));
  } else if (fast) {
    // Integer hundredths of m/s^2 keep 20 samples/s within 9600 baud.
    Serial.print(','); Serial.print(lroundf(a.x * 100));
    Serial.print(','); Serial.print(lroundf(a.y * 100));
    Serial.print(','); Serial.print(lroundf(a.z * 100));
    Serial.print(','); Serial.print(alarm.angle());
    Serial.print(','); Serial.println(lampCode);
  } else {
    Serial.print(F(" | X: ")); Serial.print(a.x);
    Serial.print(F(" Y: ")); Serial.print(a.y);
    Serial.print(F(" Z: ")); Serial.print(a.z);
    Serial.print(F(" | D7: "));
    if (pinFault) Serial.println(F("FAULT"));
    else if (lampTest) Serial.println(F("TEST"));
    else Serial.println(alarm.active() ? F("ALARM") : F("OFF"));
  }
}

void printWeather() {
  if (!envReady) return;
  envReady = false;
  Serial.print(fast ? F("#ENV,") : F("T="));
  if (airOK) Serial.print(airC, 2); else Serial.print(F("--"));
  Serial.print(fast ? F(",") : F(" C  RH="));
  if (airOK) Serial.print(humidity, 2); else Serial.print(F("--"));
  Serial.print(fast ? F(",") : F(" %  P="));
  if (pressureOK) Serial.print(hPa, 2); else Serial.print(F("--"));
  if (!fast) Serial.print(F(" hPa"));
  Serial.println();
}

void setup() {
  Serial.begin(9600);
  digitalWrite(RED_PIN, LOW);
  pinMode(RED_PIN, OUTPUT);
  Wire.begin();
  Wire.setWireTimeout(12000, true);
  // The sensor bus has external pull-ups.
  digitalWrite(SDA, LOW);
  digitalWrite(SCL, LOW);
  delay(100);
  clockOK = rtc.begin();
  if (clockOK) {
    const DateTime built(F(__DATE__), F(__TIME__));
    if (rtc.lostPower() || rtc.now() < built) rtc.adjust(built);
  }
  if (!responds(0x53) && responds(0x1D)) accelAddr = 0x1D;
  accelOK = accel.begin(accelAddr);
  digitalWrite(SDA, LOW);
  digitalWrite(SCL, LOW);
  if (accelOK) delay(100);
}

void loop() {
  static uint32_t lastSample = 0, lastText = 0;
  const uint32_t now = millis();
  if (now - lastSample < 50) return;
  lastSample = now;

  const bool clockReady = clockOK && responds(0x68);
  readCommands(now, clockReady);
  sensors_event_t event = {};
  const bool valid = accelOK && responds(accelAddr) && accel.getEvent(&event);
  const sensors_vec_t &a = event.acceleration;
  alarm.update(now, valid, a.x, a.y, a.z);
  const uint8_t lampCode = updateLamp(now);
  weatherTick(now);

  if (!fast && now - lastText < 500) return;
  lastText = now;
  printTime(clockReady);
  printMotion(valid, a, lampCode);
  printWeather();
}
