#include <Arduino.h>
#include <HWCDC.h>
#include <driver/rtc_io.h>
#include <esp_rtc_time.h>
#include <esp_sleep.h>

#include "gallery.h"
#include "panel.h"
#include "settings.h"

static_assert(kImageCount && sizeof(gallery[0]) == panel::kFrameBytes);
constexpr gpio_num_t kPtt = GPIO_NUM_8;
constexpr int64_t kSecond = 1000000;

HWCDC usb;
// RTC memory survives deep sleep. Only interval changes write flash.
RTC_DATA_ATTR unsigned current = 0;  // One-based, zero before the first successful refresh.
RTC_DATA_ATTR uint16_t minutes = 0;
RTC_DATA_ATTR int64_t lastStart = -1;

void setup() {
  const auto wake = esp_sleep_get_wakeup_cause();
  const bool cold = wake == ESP_SLEEP_WAKEUP_UNDEFINED;
  panel::begin(cold);
  rtc_gpio_deinit(kPtt);
  pinMode(kPtt, INPUT_PULLUP);
  usb.begin(115200);
  if (!minutes) minutes = readInterval(kIntervalMinutes);

  // A tap wakes from sleep. Holding PTT at power-on also gives a USB flash window.
  if (wake == ESP_SLEEP_WAKEUP_EXT1 || (cold && digitalRead(kPtt) == LOW)) {
    usb.println("PTT setup at http://192.168.4.1/");
    configureFrame(minutes, current);
  }
  usb.printf("Frame %u/%u, interval %u min\r\n", current, unsigned(kImageCount), minutes);
}

void advance() {
  const unsigned next = current % kImageCount + 1;
  const uint32_t started = millis();
  const bool ok = panel::showImage(gallery[next - 1]);
  if (ok) current = next;
  usb.printf("Frame %u/%u %s, %lu ms\r\n", next, unsigned(kImageCount),
             ok ? "displayed" : "failed, check SPI, BUSY and PWR", millis() - started);
}

bool armButton() {
  // A jammed plunger cannot repeatedly wake the board.
  if (digitalRead(kPtt) == LOW) return false;
  rtc_gpio_pulldown_dis(kPtt);
  rtc_gpio_pullup_en(kPtt);
  return esp_sleep_enable_ext1_wakeup_io(1ULL << kPtt, ESP_EXT1_WAKEUP_ANY_LOW) == ESP_OK;
}

void loop() {
  // Measure start to start, including refresh time and any visit to settings.
  const int64_t interval = minutes * 60 * kSecond;
  const int64_t now = esp_rtc_get_time_us();
  if (lastStart < 0 || now - lastStart >= interval) {
    lastStart = now;
    advance();
  }

  const int64_t deadline = lastStart + interval;
  const bool armed = armButton();
  if (usb.isPlugged()) {
    const int64_t remaining = deadline - int64_t(esp_rtc_get_time_us());
    usb.printf("Deep sleep %lld s, PTT %s\r\n", remaining / kSecond, armed ? "armed" : "off");
    usb.flush();
    delay(100);
  }
  const int64_t sleepUs = deadline - int64_t(esp_rtc_get_time_us());
  if (sleepUs <= 0) return;
  if (esp_sleep_enable_timer_wakeup(sleepUs) != ESP_OK) {
    delay(1000);
    return;
  }
  panel::holdForSleep();
  esp_deep_sleep_start();
}
