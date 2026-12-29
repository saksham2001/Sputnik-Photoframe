#pragma once

#include <Arduino.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>

// D1 latches the last GRB word even while the ESP32 is in deep sleep.
namespace indicator {
constexpr gpio_num_t kLed = GPIO_NUM_18, kPtt = GPIO_NUM_8;
constexpr gpio_num_t kGoodN = GPIO_NUM_10, kChargeN = GPIO_NUM_11;
constexpr int kBattery = 9;
enum Color : uint32_t {
  Off = 0, Starting = 0x100e0b, Updating = 0x00000c, Setup = 0x09000c,
  Gallery = 0x000606, Charging = 0x090300, Success = 0x000c01, Error = 0x100000
};

void show(Color color) {
  static uint32_t previous = UINT32_MAX;
  if (color == previous) return;
  rgbLedWriteOrdered(kLed, LED_COLOR_ORDER_GRB, color >> 16, (color >> 8) & 255, color & 255);
  delayMicroseconds(320);
  pinMode(kLed, OUTPUT);
  digitalWrite(kLed, LOW);
  previous = color;
}

void flash(Color color, uint32_t ms) {
  show(color);
  delay(ms);
  show(Off);
}

bool powered() { return digitalRead(kGoodN) == LOW; }

bool buttonWake(esp_sleep_wakeup_cause_t wake) {
  return wake == ESP_SLEEP_WAKEUP_EXT0 ||
         (wake == ESP_SLEEP_WAKEUP_EXT1 && (esp_sleep_get_ext1_wakeup_status() & (1ULL << kPtt)));
}

void begin(esp_sleep_wakeup_cause_t wake) {
  for (auto pin : {kPtt, kGoodN, kChargeN}) {
    rtc_gpio_deinit(pin);
    pinMode(pin, INPUT_PULLUP);
  }
  show(Off);  // Clear amber immediately on charge completion or unplug.
  if (wake == ESP_SLEEP_WAKEUP_UNDEFINED) flash(Starting, 260);
  // Give the charger time to detect the pack after insertion during sleep.
  if (wake == ESP_SLEEP_WAKEUP_EXT1 && powered() &&
      (esp_sleep_get_ext1_wakeup_status() & (1ULL << kGoodN))) delay(350);
}

// Rev B.3 divides BAT by two. Require two seconds of plausible, steady BAT
// and both open-drain signals low. A missing battery or fault can pulse CHG.
bool charging() {
  if (!powered() || digitalRead(kChargeN) != LOW) return false;
  (void)analogRead(kBattery);
  analogSetPinAttenuation(kBattery, ADC_11db);
  int first = 0;
  for (unsigned i = 0; i <= 50; ++i) {
    if (i) delay(40);
    if (!powered() || digitalRead(kChargeN) != LOW) return false;
    const int mv = 2 * analogReadMilliVolts(kBattery);
    if (!i) first = mv;
    if (mv < 2400 || mv > 4350 || abs(mv - first) > 250) return false;
  }
  return true;
}

bool pullUp(gpio_num_t pin) {
  return rtc_gpio_pulldown_dis(pin) == ESP_OK && rtc_gpio_pullup_en(pin) == ESP_OK;
}

// S3 EXT1 inputs share a polarity. On battery both insertion and PTT are
// active low. On USB, reserve EXT0 for PTT and watch for charger release.
bool armSleep(bool active) {
  const bool button = digitalRead(kPtt) != LOW && pullUp(kPtt);
  const bool good = pullUp(kGoodN);
  if (!powered()) {
    const uint64_t low = (button ? 1ULL << kPtt : 0) | (good ? 1ULL << kGoodN : 0);
    show(Off);
    return low && esp_sleep_enable_ext1_wakeup_io(low, ESP_EXT1_WAKEUP_ANY_LOW) == ESP_OK && button;
  }
  const bool armed = button && esp_sleep_enable_ext0_wakeup(kPtt, 0) == ESP_OK;
  const bool watch = active && pullUp(kChargeN);
  const uint64_t high = (1ULL << kGoodN) | (watch ? 1ULL << kChargeN : 0);
  const bool release = good && esp_sleep_enable_ext1_wakeup_io(high, ESP_EXT1_WAKEUP_ANY_HIGH) == ESP_OK;
  show(watch && release && powered() && digitalRead(kChargeN) == LOW ? Charging : Off);
  return armed;
}
}  // namespace indicator
