#include <Arduino.h>
#include <HWCDC.h>
#include <driver/rtc_io.h>
#include <esp_rtc_time.h>
#include <esp_sleep.h>

#include "gallery.h"
#include "panel.h"
#include "settings.h"

static_assert(kBytes == panel::kFrameBytes);
using indicator::kPtt;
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
  const bool pressed = indicator::buttonWake(wake);
  panel::begin();
  indicator::begin(wake);
  usb.begin(115200);
  if (!rotation.minutes) loadRotation(rotation);

  // A fixed network skips setup even if the button is held.
  if (pressed || (cold && digitalRead(kPtt) == LOW)) {
    indicator::show(indicator::Setup);
    const uint32_t start = millis();
    while (!kHome.ssid[0] && digitalRead(kPtt) == LOW && millis() - start < 3000) delay(10);
    if (connectFrame(millis() - start >= 3000)) {
      const auto address = WiFi.localIP();
      usb.printf("Home Wi-Fi http://%s/\r\n", address.toString().c_str());
      if (MDNS.begin("sputnik")) MDNS.addService("http", "tcp", 80);
      indicator::show(indicator::Gallery);
      serveGallery(rotation, current, queued, address);
      MDNS.end();
    } else {
      indicator::flash(indicator::Error, 500);
    }
    WiFi.mode(WIFI_OFF);
    indicator::show(indicator::Off);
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
  indicator::show(indicator::Updating);
  const bool ok = panel::showImage(next < kFirstAdded ? gallery[next - 1] : record->pixels);
  if (ok) {
    current = next;
    queued = 0;
    if (indicator::powered()) indicator::flash(indicator::Success, 180);
    else indicator::show(indicator::Off);
  } else {
    indicator::flash(indicator::Error, 500);
  }
  usb.printf("Frame %u %s, %lu ms\r\n", next,
             ok ? "displayed" : "failed, check SPI, BUSY and PWR", millis() - started);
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
  // Charge confirmation can span the next deadline if PTT was pressed late.
  const bool active = indicator::charging();
  if (deadline <= int64_t(esp_rtc_get_time_us())) return;
  const bool armed = indicator::armSleep(active);
  if (usb.isPlugged()) {
    const int64_t remaining = deadline - int64_t(esp_rtc_get_time_us());
    usb.printf("Deep sleep %lld s, PTT %s\r\n", remaining / kSecond, armed ? "armed" : "off");
    usb.flush();
    delay(100);
  }
  const int64_t sleepUs = deadline - int64_t(esp_rtc_get_time_us());
  if (sleepUs <= 0 || esp_sleep_enable_timer_wakeup(sleepUs) != ESP_OK) {
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_ALL);
    indicator::show(indicator::Off);
    if (sleepUs > 0) delay(1000);
    return;
  }
  panel::holdForSleep();
  esp_deep_sleep_start();
}
