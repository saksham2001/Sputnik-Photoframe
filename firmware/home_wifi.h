#pragma once

#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "gallery.h"

struct Home {
  char ssid[33], password[64];
};

#if __has_include("wifi_private.h")
#include "wifi_private.h"
#else
constexpr Home kHome{};
#endif

bool joinHome(const Home &home) {
  WiFi.setAutoReconnect(false);
  WiFi.begin(home.ssid, home.password);
  const uint32_t start = millis();
  while (millis() - start < 15000) {
    if (WiFi.isConnected() && WiFi.localIP() != IPAddress()) return true;
    delay(100);
  }
  WiFi.disconnect();
  return false;
}

bool provision() {
  if (!WiFi.softAP("Sputnik Frame", kSetupKey, 1, false, 1)) return false;
  // Even while testing a new network, accept credentials only on the setup AP.
  WebServer server(WiFi.softAPIP(), 80);
  const char *headers[] = {"X-Sputnik", "Host"};
  server.collectHeaders(headers, 2);
  bool connected = false;
  server.on("/", HTTP_GET, [&] {
    server.sendHeader("Cache-Control", "no-store");
    server.sendHeader("X-Frame-Options", "DENY");
    server.send_P(200, "text/html; charset=utf-8", kSetupPage);
  });
  server.on("/connect", HTTP_POST, [&] {
    if (server.header("X-Sputnik") != "1" || server.header("Host") != "192.168.4.1" ||
        server.client().localIP() != WiFi.softAPIP()) return server.send(403);
    const auto ssid = server.arg("ssid"), password = server.arg("password");
    Home home{};
    if (!ssid.length() || ssid.length() >= sizeof(home.ssid) ||
        password.length() < 8 || password.length() >= sizeof(home.password))
      return server.send(400, "text/plain", "Use up to 32 bytes for the name and 8–63 for the password.");
    ssid.toCharArray(home.ssid, sizeof(home.ssid));
    password.toCharArray(home.password, sizeof(home.password));
    if (!joinHome(home))
      return server.send(400, "text/plain", "Could not join. Check the name, password and 2.4 GHz signal.");
    Preferences prefs;
    if (!prefs.begin("frame", false) || prefs.putBytes("home", &home, sizeof(home)) != sizeof(home)) {
      WiFi.disconnect();
      return server.send(500, "text/plain", "Could not save this network.");
    }
    connected = true;
    server.send(200, "text/plain", WiFi.localIP().toString());
  });
  server.begin();
  const uint32_t start = millis();
  while (!connected && millis() - start < 180000) {
    server.handleClient();
    delay(5);
  }
  if (connected) delay(1000);
  server.stop();
  // The caller shuts down Wi-Fi on failure. On success keep only the station.
  return connected && WiFi.mode(WIFI_STA);
}

bool connectFrame(bool changeNetwork) {
  WiFi.persistent(false);
  WiFi.setHostname("sputnik");
  if (kHome.ssid[0]) return joinHome(kHome);
  Home home{};
  Preferences prefs;
  const bool saved = !changeNetwork && prefs.begin("frame", true) &&
      prefs.getBytes("home", &home, sizeof(home)) == sizeof(home) &&
      home.ssid[0] && !home.ssid[32] && !home.password[63];
  prefs.end();
  // Never advertise an access point just because the router is offline.
  return saved ? joinHome(home) : provision();
}
