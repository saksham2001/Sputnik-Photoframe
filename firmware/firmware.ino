// Sputnik Rev B.3 with Waveshare 1.54" e-Paper Module (E), SKU 35486.
#include <Arduino.h>
#include <HWCDC.h>
#include <SPI.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <time.h>

#include "gallery.h"

// Leave margin for the refresh itself and the internal RTC's drift.
static_assert(kIntervalMinutes >= 5 && kIntervalMinutes <= 23 * 60);
constexpr size_t kImageCount = sizeof(gallery) / sizeof(gallery[0]);
static_assert(kImageCount > 0 && sizeof(gallery[0]) == 240 * 240 / 2);

constexpr gpio_num_t kDin = GPIO_NUM_12, kClock = GPIO_NUM_13;
constexpr gpio_num_t kCs = GPIO_NUM_14, kDc = GPIO_NUM_21, kReset = GPIO_NUM_47;
constexpr gpio_num_t kPower = GPIO_NUM_48;  // BL pad drives the module's PWR enable.
constexpr gpio_num_t kBusy = GPIO_NUM_38;   // WROOM-1U pad 31. Leaves J7 free.
constexpr gpio_num_t kPowerGood = GPIO_NUM_10;
constexpr gpio_num_t kAmpEnable = GPIO_NUM_7, kMicClock = GPIO_NUM_2, kLed = GPIO_NUM_18;
constexpr gpio_num_t kQuietPins[] = {kPower, kAmpEnable, kMicClock, kLed, kReset,
                                     kCs, kDc, kClock, kDin};

HWCDC usb;
RTC_DATA_ATTR size_t nextImage = 0;
RTC_DATA_ATTR time_t nextRefresh = 0;

void sendByte(bool data, uint8_t value) {
  digitalWrite(kDc, data);
  digitalWrite(kCs, LOW);
  SPI.write(value);
  digitalWrite(kCs, HIGH);
}

void command(uint8_t code, int parameter = -1) {
  sendByte(false, code);
  if (parameter >= 0) sendByte(true, parameter);
}

bool waitBusy(int level, uint32_t timeoutMs) {
  const uint32_t start = millis();
  while (millis() - start < timeoutMs) {
    if (digitalRead(kBusy) == level) {
      // Let a high (idle) line settle before issuing the next command.
      if (level == LOW) return true;
      delay(20);
      if (digitalRead(kBusy) == HIGH) return true;
    } else {
      delay(10);
    }
  }
  return false;
}

// Command sequence from Waveshare's 1.54inch_e-Paper_E ESP32-S3 example.
bool refresh(const uint8_t *pixels) {
  digitalWrite(kCs, HIGH);
  digitalWrite(kPower, HIGH);
  digitalWrite(kReset, LOW);
  delay(20);
  digitalWrite(kReset, HIGH);
  delay(20);
  if (!waitBusy(HIGH, 5000)) return false;
  delay(10);
  if (!waitBusy(HIGH, 5000)) return false;
  command(0xE9, 0x01);

  command(0x10);
  digitalWrite(kDc, HIGH);
  digitalWrite(kCs, LOW);
  SPI.writeBytes(pixels, sizeof(gallery[0]));
  digitalWrite(kCs, HIGH);

  command(0x04);  // Power on the panel's high-voltage rails.
  delay(10);
  if (!waitBusy(HIGH, 5000)) return false;
  delay(10);
  command(0x12, 0x00);
  delay(10);
  // The module drives BUSY low during refresh. A stuck-high input must fail too.
  if (!waitBusy(LOW, 2000) || !waitBusy(HIGH, 90000)) return false;

  command(0x02, 0x00);
  delay(10);
  if (!waitBusy(HIGH, 5000)) return false;
  delay(20);
  command(0x07, 0xA5);  // Deep sleep before cutting module power.
  delay(2000);
  return true;
}

void quietOutputs() {
  for (auto pin : kQuietPins) {
    pinMode(pin, OUTPUT);
    digitalWrite(pin, LOW);
  }
}

bool showImage(const uint8_t *pixels) {
  bool ok = false;
  if (SPI.begin(kClock, -1, kDin, -1)) {
    SPI.beginTransaction(SPISettings(2000000, MSBFIRST, SPI_MODE0));
    ok = refresh(pixels);
    SPI.endTransaction();
  }
  // Cut power and park the interface even after a BUSY timeout.
  digitalWrite(kPower, LOW);
  SPI.end();
  quietOutputs();
  return ok;
}

void setup() {
  quietOutputs();
  for (auto pin : kQuietPins) gpio_hold_dis(pin);
  gpio_deep_sleep_hold_dis();
  rgbLedWrite(kLed, 0, 0, 0);
  pinMode(kLed, OUTPUT);
  digitalWrite(kLed, LOW);
  pinMode(kBusy, INPUT);
  rtc_gpio_deinit(kPowerGood);
  pinMode(kPowerGood, INPUT_PULLUP);
  usb.begin(115200);
}

void loop() {
  // The RTC keeps time across timer and USB wakes, even without a network clock.
  const time_t now = time(nullptr);
  if (now >= nextRefresh) {
    const bool ok = showImage(gallery[nextImage]);
    usb.printf("Frame %u/%u %s\r\n", unsigned(nextImage + 1), unsigned(kImageCount),
               ok ? "displayed" : "failed, check SPI, BUSY and PWR");
    if (ok) nextImage = (nextImage + 1) % kImageCount;
    nextRefresh = now + kIntervalMinutes * 60;
    return;
  }

  // Keep native USB available on external power. An insertion on battery
  // wakes the controller without advancing the picture ahead of schedule.
  if (digitalRead(kPowerGood) == LOW || usb.isPlugged()) {
    delay(500);
    return;
  }
  const uint64_t sleepUs = (nextRefresh - now) * 1000000ULL;
  if (esp_sleep_enable_timer_wakeup(sleepUs) != ESP_OK ||
      esp_sleep_enable_ext1_wakeup_io(1ULL << kPowerGood, ESP_EXT1_WAKEUP_ANY_LOW) != ESP_OK) {
    delay(1000);
    return;
  }
  rtc_gpio_pulldown_dis(kPowerGood);
  rtc_gpio_pullup_en(kPowerGood);
  for (auto pin : kQuietPins) gpio_hold_en(pin);
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}
