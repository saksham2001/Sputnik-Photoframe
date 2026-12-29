// Sputnik Rev B.3 with Waveshare 1.54" e-Paper Module (E), SKU 35486.
#include <Arduino.h>
#include <HWCDC.h>
#include <SPI.h>
#include <driver/gpio.h>
#include <driver/rtc_io.h>
#include <esp_sleep.h>
#include <sys/time.h>

#include "gallery.h"

constexpr size_t kImageCount = sizeof(gallery) / sizeof(gallery[0]);
static_assert(kImageCount > 0 && sizeof(gallery[0]) == 240 * 240 / 2);

#include "settings.h"
static_assert(kIntervalMinutes >= kMinMinutes && kIntervalMinutes <= kMaxMinutes);

constexpr gpio_num_t kDin = GPIO_NUM_12, kClock = GPIO_NUM_13;
constexpr gpio_num_t kCs = GPIO_NUM_14, kDc = GPIO_NUM_21, kReset = GPIO_NUM_47;
constexpr gpio_num_t kPower = GPIO_NUM_48;  // BL pad drives the module's PWR enable.
constexpr gpio_num_t kBusy = GPIO_NUM_38;   // WROOM-1U pad 31. Leaves J7 free.
constexpr gpio_num_t kButton = GPIO_NUM_8;  // PTT, active low.
constexpr gpio_num_t kAmpEnable = GPIO_NUM_7, kMicClock = GPIO_NUM_2, kLed = GPIO_NUM_18;
constexpr gpio_num_t kQuietPins[] = {kPower, kAmpEnable, kMicClock, kLed, kReset,
                                     kCs, kDc, kClock, kDin};

HWCDC usb;
// RTC memory survives deep sleep. Only the user preference needs flash storage.
RTC_DATA_ATTR unsigned current = 0;  // 1-based. Zero until the first successful refresh.
RTC_DATA_ATTR uint16_t minutes = 0;
RTC_DATA_ATTR int64_t lastStart = -1;
constexpr int64_t kSecond = 1000000;

int64_t nowUs() {
  timeval tv;
  gettimeofday(&tv, nullptr);
  return tv.tv_sec * kSecond + tv.tv_usec;
}

// The E6 drives BUSY high on completion. Use a backup timer in case it never does.
// Keep USB responsive for serial diagnostics when connected to a computer.
void panelSleep(uint32_t ms, bool watchBusy) {
  if (usb.isPlugged()) return;
  for (auto pin : kQuietPins) gpio_hold_en(pin);
  const bool ready = !watchBusy ||
      (gpio_wakeup_enable(kBusy, GPIO_INTR_HIGH_LEVEL) == ESP_OK &&
       esp_sleep_enable_gpio_wakeup() == ESP_OK);
  if (ready && esp_sleep_enable_timer_wakeup(ms * 1000ULL) == ESP_OK) {
    esp_light_sleep_start();
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_TIMER);
  }
  if (watchBusy) {
    gpio_wakeup_disable(kBusy);
    esp_sleep_disable_wakeup_source(ESP_SLEEP_WAKEUP_GPIO);
  }
  for (auto pin : kQuietPins) gpio_hold_dis(pin);
}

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
  if (!waitBusy(LOW, 2000)) return false;
  const uint32_t started = millis();
  panelSleep(89000, true);
  const uint32_t elapsed = millis() - started;
  if (!waitBusy(HIGH, elapsed < 90000 ? 90000 - elapsed : 25)) return false;

  command(0x02, 0x00);
  delay(10);
  if (!waitBusy(HIGH, 5000)) return false;
  delay(20);
  command(0x07, 0xA5);  // Deep sleep before cutting module power.
  const uint32_t off = millis();
  panelSleep(2000, false);
  const uint32_t waited = millis() - off;
  if (waited < 2000) delay(2000 - waited);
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
  const auto wake = esp_sleep_get_wakeup_cause();
  quietOutputs();
  for (auto pin : kQuietPins) gpio_hold_dis(pin);
  gpio_deep_sleep_hold_dis();
  if (wake == ESP_SLEEP_WAKEUP_UNDEFINED) {
    rgbLedWrite(kLed, 0, 0, 0);
    pinMode(kLed, OUTPUT);
    digitalWrite(kLed, LOW);
  }
  pinMode(kBusy, INPUT);
  rtc_gpio_deinit(kButton);
  pinMode(kButton, INPUT_PULLUP);
  usb.begin(115200);
  if (!minutes) minutes = readInterval(kIntervalMinutes);
  if (wake == ESP_SLEEP_WAKEUP_EXT1 ||
      (wake == ESP_SLEEP_WAKEUP_UNDEFINED && digitalRead(kButton) == LOW)) {
    configureFrame(minutes, current);
  }
  usb.printf("Wake %s, interval %u min, current %u\r\n",
             wake == ESP_SLEEP_WAKEUP_TIMER ? "timer" :
             wake == ESP_SLEEP_WAKEUP_EXT1 ? "PTT" : "boot", minutes, current);
}

void loop() {
  const int64_t interval = minutes * 60 * kSecond;
  const int64_t now = nowUs();
  if (lastStart < 0 || now - lastStart >= interval) {
    lastStart = now;
    const unsigned next = current % kImageCount + 1;
    const bool ok = showImage(gallery[next - 1]);
    if (ok) current = next;
    usb.printf("Frame %u/%u %s, %lu ms\r\n", next, unsigned(kImageCount),
               ok ? "displayed" : "failed, check SPI, BUSY and PWR", millis());
  }

  // A button wake leaves the cycle intact. A held button cannot cause a wake loop.
  const bool buttonReady = digitalRead(kButton) == HIGH;
  const int64_t remaining = lastStart + interval - nowUs();
  if (remaining <= 0) return;
  if (usb.isPlugged()) {
    usb.printf("Deep sleep %lld s, PTT %s\r\n", remaining / kSecond,
               buttonReady ? "armed" : "held");
    usb.flush();
    delay(100);
  }
  const int64_t sleepUs = lastStart + interval - nowUs();
  if (sleepUs <= 0) return;
  if (esp_sleep_enable_timer_wakeup(sleepUs) != ESP_OK) {
    delay(1000);
    return;
  }
  if (buttonReady) {
    rtc_gpio_pulldown_dis(kButton);
    rtc_gpio_pullup_en(kButton);
    esp_sleep_enable_ext1_wakeup_io(1ULL << kButton, ESP_EXT1_WAKEUP_ANY_LOW);
  }
  for (auto pin : kQuietPins) gpio_hold_en(pin);
  gpio_deep_sleep_hold_en();
  esp_deep_sleep_start();
}
