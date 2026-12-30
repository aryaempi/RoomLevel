#include <Arduino.h>
#include <math.h>
#include <Wire.h>
#include <VL53L1X.h>
#include <SSD1306Ascii.h>
#include <SSD1306AsciiWire.h>

constexpr uint8_t modePin = 2;
constexpr uint8_t capturePin = 3;
constexpr uint8_t clearPin = 4;
constexpr uint8_t mpuAddress = 0x68;
constexpr uint8_t oledAddress = 0x3C;
constexpr uint8_t powerManagement = 0x6B;
constexpr uint8_t accelerometerConfig = 0x1C;
constexpr uint8_t accelerometerOutput = 0x3B;
constexpr int16_t rearOffsetMm = 0;
constexpr float levelLimitDeg = 0.5f;
constexpr unsigned long rangeFreshMs = 350;

enum Mode : uint8_t { Level, Distance, Room, Walls, ModeCount };

struct WireTimeout {
  template <typename Bus>
  static auto configure(Bus& bus, int)
      -> decltype(bus.setWireTimeout(25000, true), void()) {
    bus.setWireTimeout(25000, true);
  }

  // Keep the bus defaults on cores without a Wire transaction timeout.
  template <typename Bus>
  static void configure(Bus&, long) {}
};

struct Button {
  uint8_t pin;
  bool lastSample;
  bool stableState;
  unsigned long changedAt;

  void begin() {
    pinMode(pin, INPUT_PULLUP);
    stableState = lastSample = digitalRead(pin);
  }

  bool pressed(unsigned long now) {
    const bool sample = digitalRead(pin);
    if (sample != lastSample) {
      lastSample = sample;
      changedAt = now;
    }
    if (sample == stableState || now - changedAt < 25) {
      return false;
    }
    stableState = sample;
    return stableState == LOW;
  }
};

struct Vector {
  float x;
  float y;
  float z;
};

Button modeButton{modePin, HIGH, HIGH, 0};
Button captureButton{capturePin, HIGH, HIGH, 0};
Button clearButton{clearPin, HIGH, HIGH, 0};
SSD1306AsciiWire oled;
VL53L1X ranger;
Mode mode = Level;
Vector gravity{};
Vector reference{0, 0, 1};
bool mpuReady = false;
bool tiltValid = false;
bool rangerReady = false;
bool rangeValid = false;
bool oledReady = false;
uint16_t rangeMm = 0;
uint16_t heldMm = 0;
uint16_t roomMm[2]{};
uint16_t wallMm[5]{};
uint8_t roomCount = 0;
uint8_t wallCount = 0;
unsigned long lastRangeAt = 0;
unsigned long lastSensorPollAt = 0;
unsigned long lastDisplayAt = 0;

bool writeMpu(uint8_t address, uint8_t value) {
  Wire.beginTransmission(mpuAddress);
  Wire.write(address);
  Wire.write(value);
  return Wire.endTransmission() == 0;
}

int16_t readAxis() {
  const uint16_t highByte = static_cast<uint8_t>(Wire.read());
  const uint16_t lowByte = static_cast<uint8_t>(Wire.read());
  return static_cast<int16_t>((highByte << 8) | lowByte);
}

void updateTilt() {
  if (!mpuReady) {
    return;
  }
  Wire.beginTransmission(mpuAddress);
  Wire.write(accelerometerOutput);
  if (Wire.endTransmission(false) != 0 ||
      Wire.requestFrom(static_cast<int>(mpuAddress), 6) != 6) {
    tiltValid = false;
    return;
  }
  Vector sample{static_cast<float>(readAxis()), static_cast<float>(readAxis()),
                static_cast<float>(readAxis())};
  const float magnitude = sqrtf(sample.x * sample.x + sample.y * sample.y +
                                sample.z * sample.z);
  if (magnitude < 14746.0f || magnitude > 18022.0f) {
    tiltValid = false;
    return;
  }
  sample.x /= magnitude;
  sample.y /= magnitude;
  sample.z /= magnitude;
  if (!tiltValid) {
    gravity = sample;
  } else {
    constexpr float weight = 0.15f;
    gravity.x += weight * (sample.x - gravity.x);
    gravity.y += weight * (sample.y - gravity.y);
    gravity.z += weight * (sample.z - gravity.z);
  }
  tiltValid = true;
}

float angleFromReference() {
  const float dot = gravity.x * reference.x + gravity.y * reference.y +
                    gravity.z * reference.z;
  const float crossX = gravity.y * reference.z - gravity.z * reference.y;
  const float crossY = gravity.z * reference.x - gravity.x * reference.z;
  const float crossZ = gravity.x * reference.y - gravity.y * reference.x;
  return atan2f(sqrtf(crossX * crossX + crossY * crossY + crossZ * crossZ), dot) *
         RAD_TO_DEG;
}

void updateRange() {
  if (!rangerReady || !ranger.dataReady()) {
    return;
  }
  const uint16_t mm = ranger.read(false);
  rangeValid = ranger.last_status == 0 &&
               ranger.ranging_data.range_status == VL53L1X::RangeValid &&
               mm >= 40 && mm <= 4000;
  if (rangeValid) {
    rangeMm = mm;
    lastRangeAt = millis();
  }
}

bool hasRange(unsigned long now) {
  return rangeValid && now - lastRangeAt <= rangeFreshMs;
}

void capture(unsigned long now) {
  if (mode == Level) {
    if (tiltValid) {
      reference = gravity;
    }
    return;
  }
  if (!hasRange(now)) {
    return;
  }
  if (mode == Distance) {
    heldMm = rangeMm;
    return;
  }
  const int32_t correctedMm = static_cast<int32_t>(rangeMm) + rearOffsetMm;
  if (correctedMm <= 0 || correctedMm > UINT16_MAX) {
    return;
  }
  if (mode == Room && roomCount < 2) {
    roomMm[roomCount++] = correctedMm;
  } else if (mode == Walls && wallCount < 5) {
    wallMm[wallCount++] = correctedMm;
  }
}

void clearMeasurement() {
  switch (mode) {
    case Level: reference = {0, 0, 1}; break;
    case Distance: heldMm = 0; break;
    case Room: roomCount = 0; break;
    case Walls: wallCount = 0; break;
    default: break;
  }
}

void showRange(unsigned long now) {
  if (hasRange(now)) {
    oled.print(rangeMm / 1000.0f, 3);
    oled.print(F(" m"));
  } else {
    oled.print(rangerReady ? F("No valid range") : F("ToF sensor error"));
  }
}

void nextDisplayRow(uint8_t row) {
  oled.clearToEOL();
  oled.setCursor(0, row);
}

void showLevel() {
  oled.print(F("RoomLevel - Level"));
  nextDisplayRow(2);
  if (!tiltValid) {
    oled.print(mpuReady ? F("Hold still") : F("MPU6050 error"));
    nextDisplayRow(4);
    nextDisplayRow(6);
    return;
  }
  const float tilt = angleFromReference();
  oled.print(F("Tilt "));
  oled.print(tilt, 1);
  oled.print(F(" deg"));
  nextDisplayRow(4);
  oled.print(tilt <= levelLimitDeg ? F("At reference") : F("Inclined"));
  nextDisplayRow(6);
  oled.print(F("SET zero  CLR reset"));
}

void showRoom(unsigned long now) {
  oled.print(F("Rectangular room"));
  nextDisplayRow(2);
  if (roomCount < 2) {
    oled.print(roomCount == 0 ? F("SET length") : F("SET width"));
    nextDisplayRow(4);
    showRange(now);
    nextDisplayRow(6);
    return;
  }
  const float length = roomMm[0] / 1000.0f;
  const float width = roomMm[1] / 1000.0f;
  oled.print(F("Area "));
  oled.print(length * width, 2);
  oled.print(F(" m2"));
  nextDisplayRow(4);
  oled.print(F("Perim "));
  oled.print(2.0f * (length + width), 2);
  oled.print(F(" m"));
  nextDisplayRow(6);
  oled.print(F("CLR new room"));
}

void showWalls(unsigned long now) {
  oled.print(F("Wall measurements"));
  nextDisplayRow(2);
  if (wallCount < 4) {
    oled.print(F("SET wall "));
    oled.print(wallCount + 1);
    nextDisplayRow(4);
    showRange(now);
    nextDisplayRow(6);
    return;
  }
  const uint32_t totalMm = static_cast<uint32_t>(wallMm[0]) + wallMm[1] +
                           wallMm[2] + wallMm[3];
  const float total = totalMm / 1000.0f;
  oled.print(F("Total "));
  oled.print(total, 2);
  oled.print(F(" m"));
  nextDisplayRow(4);
  if (wallCount == 4) {
    oled.print(F("SET wall height"));
    nextDisplayRow(6);
    showRange(now);
    return;
  }
  oled.print(F("Gross "));
  oled.print(total * (wallMm[4] / 1000.0f), 2);
  oled.print(F(" m2"));
  nextDisplayRow(6);
  oled.print(F("CLR new room"));
}

void showDisplay(unsigned long now) {
  if (!oledReady) {
    return;
  }
  oled.setCursor(0, 0);
  switch (mode) {
    case Level: showLevel(); break;
    case Distance:
      oled.print(F("Distance from sensor"));
      nextDisplayRow(2);
      showRange(now);
      nextDisplayRow(4);
      if (heldMm > 0) {
        oled.print(F("Held "));
        oled.print(heldMm / 1000.0f, 3);
        oled.print(F(" m"));
      }
      nextDisplayRow(6);
      oled.print(F("SET hold  CLR reset"));
      break;
    case Room: showRoom(now); break;
    case Walls: showWalls(now); break;
    default: break;
  }
  oled.clearToEOL();
}

void setup() {
  modeButton.begin();
  captureButton.begin();
  clearButton.begin();
  Serial.begin(115200);
  Wire.begin();
  WireTimeout::configure(Wire, 0);
  Wire.beginTransmission(oledAddress);
  oledReady = Wire.endTransmission() == 0;
  if (oledReady) {
    oled.begin(&SH1106_128x64, oledAddress);
    oled.setFont(System5x7);
    oled.clear();
  } else {
    Serial.println(F("SH1106 error. Check wiring and I2C address."));
  }

  mpuReady = writeMpu(powerManagement, 0x01) && writeMpu(accelerometerConfig, 0);
  ranger.setTimeout(250);
  rangerReady = ranger.init() && ranger.setDistanceMode(VL53L1X::Long) &&
                ranger.setMeasurementTimingBudget(140000);
  if (rangerReady) {
    ranger.startContinuous(150);
  }
}

void loop() {
  if (millis() - lastSensorPollAt >= 25) {
    lastSensorPollAt = millis();
    if (mode == Level) { updateTilt(); }
    updateRange();
  }
  const unsigned long now = millis();
  if (modeButton.pressed(now)) {
    mode = static_cast<Mode>((mode + 1) % ModeCount);
    tiltValid = false;
  }
  const bool clearPressed = clearButton.pressed(now);
  const bool capturePressed = captureButton.pressed(now);
  if (clearPressed) {
    clearMeasurement();
  } else if (capturePressed) {
    capture(now);
  }
  if (now - lastDisplayAt >= 220) {
    lastDisplayAt = now;
    showDisplay(now);
  }
}
