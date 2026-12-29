#pragma once

#include <ESPmDNS.h>
#include <Preferences.h>
#include <WebServer.h>
#include <WiFi.h>

#include "gallery.h"

const char kSetupPage[] PROGMEM = R"HTML(<!doctype html>
<html lang="en">
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1">
<title>Sputnik · Connect</title>
<style>
*{box-sizing:border-box}
body{font:16px/1.5 system-ui,sans-serif;background:#f7f3ea;color:#2e3027;max-width:430px;padding:28px;margin:auto}
header{font:26px Georgia,serif;border-bottom:1px solid #dcd6ca;padding-bottom:16px}
header::before{content:'●';color:#ce5834;margin-right:9px}
h1{font:normal 31px Georgia,serif;margin:30px 0 10px}
p{color:#645e52;font-size:15px}label{font-weight:500}
input,button{width:100%;font:inherit;min-height:48px;padding:10px 14px;border-radius:10px}
input{display:block;background:#fffcf6;border:1px solid #b7ae9d;margin:5px 0 18px}
button{color:white;background:#234939;border:0;font-weight:600}
button:disabled{opacity:.6}a{color:#864326}
[role=alert]{color:#9f321e}
</style>
<header>Sputnik</header>
<form method="post" action="/connect">
  <h1>Join your home Wi-Fi</h1>
  <p>Enter a 2.4 GHz network. Sputnik saves it on the frame and only connects when you press PTT.</p>
  <label>Network name<input required name="ssid" maxlength="32" autocapitalize="off" spellcheck="false" autocomplete="off"></label>
  <label>Wi-Fi password<input required name="password" type="password" minlength="8" maxlength="63" autocomplete="off"></label>
  <button>Connect frame</button>
  <p role="alert"></p>
</form>
<section hidden>
  <h1>Connected</h1>
  <p>Return your phone to home Wi-Fi and open <a href="http://sputnik.local/">sputnik.local</a>
  or <a id="ip"></a> within five minutes.</p>
  <p>Sign in as <b>frame</b> with the <b>Sputnik Frame</b> setup password. Keep this address for later.</p>
</section>
<script>
const form = document.querySelector('form'), button = form.querySelector('button');
form.onsubmit = async event => {
  event.preventDefault();
  button.disabled = true;
  button.textContent = 'Connecting…';
  form.querySelector('p[role]').textContent = '';
  try {
    const response = await fetch('/connect', {
      method:'POST', headers:{'X-Sputnik':'1'}, body:new URLSearchParams(new FormData(form))
    });
    const message = await response.text();
    if (!response.ok) throw Error(message);
    form.reset();
    form.hidden = true;
    const ip = document.querySelector('#ip');
    ip.textContent = message;
    ip.href = 'http://' + message + '/';
    document.querySelector('section').hidden = false;
  } catch (error) {
    form.querySelector('p[role]').textContent = error.name === 'TypeError'
      ? 'Connection interrupted. Try sputnik.local on home Wi-Fi or reconnect to Sputnik Frame.'
      : error.message;
    button.disabled = false;
    button.textContent = 'Connect frame';
  }
};
</script>
</html>)HTML";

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
