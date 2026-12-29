#pragma once

#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "gallery.h"
#include "page.h"

constexpr uint16_t kMinMinutes = 5, kMaxMinutes = 23 * 60;
constexpr uint32_t kSetupMs = 180000;
constexpr size_t kImageCount = sizeof(gallery) / sizeof(gallery[0]);
static_assert(kIntervalMinutes >= kMinMinutes && kIntervalMinutes <= kMaxMinutes);

long numberField(const String &field) {
  if (field.isEmpty() || field.length() > 4) return -1;
  for (char c : field) {
    if (c < '0' || c > '9') return -1;
  }
  return field.toInt();
}

uint16_t readInterval(uint16_t fallback) {
  Preferences prefs;
  if (!prefs.begin("frame", true)) return fallback;
  const uint16_t value = prefs.getUShort("minutes", fallback);
  prefs.end();
  return value >= kMinMinutes && value <= kMaxMinutes ? value : fallback;
}

bool storeInterval(uint16_t value) {
  Preferences prefs;
  if (!prefs.begin("frame", false)) return false;
  const bool ok = prefs.putUShort("minutes", value) == sizeof(value);
  prefs.end();
  return ok;
}

// Only a physical button press starts the radio. No home network is required.
void configureFrame(uint16_t &minutes, unsigned current) {
  WiFi.persistent(false);
  if (!WiFi.softAP("Sputnik Frame", kSetupKey, 1, false, 1)) {
    WiFi.mode(WIFI_OFF);
    return;
  }

  WebServer server(80);
  const uint32_t start = millis();
  bool saved = false;
  server.on("/", HTTP_GET, [&] {
    String page(kPage);
    page.replace("@MINUTES@", String(minutes));
    page.replace("@INDEX@", String(current));
    page.replace("@COUNT@", String(kImageCount));
    const uint32_t elapsed = millis() - start;
    page.replace("@SECONDS@", String(elapsed < kSetupMs ? (kSetupMs - elapsed) / 1000 : 0));
    page.replace("@WORKS@", kWorks);
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "text/html; charset=utf-8", page);
  });
  server.on("/frame", HTTP_GET, [&] {
    server.sendHeader("Cache-Control", "no-store");
    const long index = numberField(server.arg("index"));
    if (index < 1 || index > long(kImageCount)) return server.send(404);
    server.send_P(200, "application/octet-stream",
                  reinterpret_cast<const char *>(gallery[index - 1]), sizeof(gallery[0]));
  });
  server.on("/interval", HTTP_POST, [&] {
    const long value = numberField(server.arg("minutes"));
    if (value < kMinMinutes || value > kMaxMinutes)
      return server.send(400, "text/plain", "Choose 5 to 1380 minutes.");
    if (value != minutes && !storeInterval(value))
      return server.send(500, "text/plain", "Could not save the interval.");
    minutes = value;
    saved = true;
    server.send(200, "text/plain", "OK");
  });
  server.begin();
  while (!saved && millis() - start < kSetupMs) {
    server.handleClient();
    delay(5);
  }
  if (saved) delay(600);  // Deliver the confirmation before closing the AP.
  server.stop();
  WiFi.softAPdisconnect(true);
  WiFi.mode(WIFI_OFF);
}
