#include <Arduino.h>
#include <HWCDC.h>
#include <driver/rtc_io.h>
#include <esp_rtc_time.h>
#include <esp_sleep.h>

#include "gallery.h"
#include "panel.h"
#include "settings.h"

static_assert(kBytes == panel::kFrameBytes);
constexpr gpio_num_t kPtt = GPIO_NUM_8;
constexpr int64_t kSecond = 1000000;

HWCDC usb;
// RTC memory survives deep sleep. Playback never writes flash.
RTC_DATA_ATTR unsigned current = 0;  // One-based, zero before the first successful refresh.
RTC_DATA_ATTR unsigned queued = 0;
RTC_DATA_ATTR Rotation rotation{};
RTC_DATA_ATTR int64_t lastStart = -1;

void setup() {
  const auto wake = esp_sleep_get_wakeup_cause();
  const bool cold = wake == ESP_SLEEP_WAKEUP_UNDEFINED;
  panel::begin(cold);
  rtc_gpio_deinit(kPtt);
  pinMode(kPtt, INPUT_PULLUP);
  usb.begin(115200);
  if (!rotation.minutes) loadRotation(rotation);

  // A tap opens the gallery. Hold for three seconds to replace the network.
  if (wake == ESP_SLEEP_WAKEUP_EXT1 || (cold && digitalRead(kPtt) == LOW)) {
    const uint32_t start = millis();
    while (digitalRead(kPtt) == LOW && millis() - start < 3000) delay(10);
    if (connectFrame(millis() - start >= 3000)) {
      const auto address = WiFi.localIP();
      usb.printf("Home Wi-Fi http://%s/\r\n", address.toString().c_str());
      if (MDNS.begin("sputnik")) MDNS.addService("http", "tcp", 80);
      serveGallery(rotation, current, queued, address);
      MDNS.end();
    }
    WiFi.mode(WIFI_OFF);
  }
  usb.printf("Frame %u, interval %u min\r\n", current, rotation.minutes);
}

void advance() {
  unsigned next = queued ? queued : rotation.after(current);
  const uint32_t started = millis();
  std::unique_ptr<prints::Record> record;
  if (next >= kFirstAdded) record.reset(new (std::nothrow) prints::Record);
  while (next >= kFirstAdded && (!record || !prints::read(next, *record))) {
    // A damaged slot must not stop the rest of the rotation.
    rotation.enabled[next] = 0;
    queued = 0;
    next = rotation.after(current);
  }
  if (!next) {
    rotation.enabled[1] = 1;
    next = 1;
  }
  if (next == current) {
    queued = 0;
    return;  // E-paper holds a single selected painting without a refresh.
  }
  const bool ok = panel::showImage(next < kFirstAdded ? gallery[next - 1] : record->pixels);
  if (ok) {
    current = next;
    queued = 0;
  }
  usb.printf("Frame %u %s, %lu ms\r\n", next,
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
  const int64_t interval = rotation.minutes * 60 * kSecond;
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
