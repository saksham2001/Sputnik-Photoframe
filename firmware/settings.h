#pragma once

#include <cJSON.h>

#include "library.h"
#include "home_wifi.h"

constexpr uint32_t kSessionMs = 300000;

long numberField(const String &value) {
  if (value.isEmpty() || value.length() > 9) return -1;
  for (char c : value) if (c < '0' || c > '9') return -1;
  return value.toInt();
}

bool selection(const String &list, const bool *present, Rotation &result) {
  if (list.isEmpty() || list.length() > 3 * kLast) return false;
  int start = 0;
  while (true) {
    int end = list.indexOf(',', start);
    const long id = numberField(list.substring(start, end < 0 ? list.length() : end));
    if (id < 1 || id > kLast || !present[id] || result.enabled[id]) return false;
    result.enabled[id] = 1;
    if (end < 0) return true;
    start = end + 1;
  }
}

void sendState(WebServer &server, const Rotation &r, unsigned current, unsigned queued,
               uint32_t elapsed, prints::Record &record) {
  std::unique_ptr<cJSON, decltype(&cJSON_Delete)> root(cJSON_CreateObject(), cJSON_Delete);
  cJSON *state = root.get(), *works = cJSON_Parse(kWorks);
  if (!state || !works) {
    cJSON_Delete(works);
    return server.send(503);
  }
  cJSON_AddItemToObject(state, "works", works);
  cJSON_AddNumberToObject(state, "minutes", r.minutes);
  cJSON_AddNumberToObject(state, "current", current);
  cJSON_AddNumberToObject(state, "next", queued);
  cJSON_AddNumberToObject(state, "firstAdded", kFirstAdded);
  cJSON_AddNumberToObject(state, "capacity", kCapacity);
  cJSON_AddNumberToObject(state, "seconds", elapsed < kSessionMs ? (kSessionMs - elapsed) / 1000 : 0);
  unsigned id = 0;
  cJSON *work;
  cJSON_ArrayForEach(work, works) {
    cJSON_AddNumberToObject(work, "id", ++id);
    cJSON_AddBoolToObject(work, "enabled", r.enabled[id]);
  }
  for (id = kFirstAdded; id <= kLast; ++id) {
    if (!prints::read(id, record)) continue;
    const auto &caption = record.caption;
    work = cJSON_CreateObject();
    cJSON_AddItemToArray(works, work);
    cJSON_AddNumberToObject(work, "id", id);
    cJSON_AddBoolToObject(work, "enabled", r.enabled[id]);
    cJSON_AddStringToObject(work, "title", caption.title);
    cJSON_AddStringToObject(work, "artist", caption.artist);
    String url;
    if (caption.museum) url = String("https://www.artic.edu/artworks/") + caption.museum;
    cJSON_AddStringToObject(work, "url", url.c_str());
  }
  char *json = cJSON_PrintUnformatted(state);
  if (!json) return server.send(503);
  server.send(200, "application/json", json);
  cJSON_free(json);
}

bool authenticated(WebServer &server) {
  return server.header("Authorization").startsWith("Digest ") &&
         server.authenticate("frame", kSetupKey);
}

// WebServer streams the body before running middleware. Stage exactly one
// packed print in RAM. RAW_ABORTED and partial transfers never reach flash.
struct Upload {
  bool active, complete;

  void receive(WebServer &server, prints::Record &record) {
    if (server.header("Content-Type") != "application/octet-stream") return;
    HTTPRaw &body = server.raw();
    switch (body.status) {
      case RAW_START:
        active = server.clientContentLength() == kBytes &&
                 server.header("X-Sputnik") == "1" && authenticated(server);
        break;
      case RAW_WRITE:
        if (active && body.totalSize <= kBytes)
          memcpy(record.pixels + body.totalSize - body.currentSize, body.buf, body.currentSize);
        break;
      case RAW_END:
        complete = active && body.totalSize == kBytes;
        break;
      case RAW_ABORTED:
        active = complete = false;
        break;
    }
  }
};

void serveGallery(Rotation &rotation, unsigned &current, unsigned &queued, IPAddress address) {
  std::unique_ptr<prints::Record> buffer(new (std::nothrow) prints::Record{});
  if (!buffer) return;
  bool present[kLast + 1]{};
  for (unsigned id = 1; id <= kImageCount; ++id) present[id] = true;
  for (unsigned id = kFirstAdded; id <= kLast; ++id) present[id] = prints::read(id, *buffer);

  WebServer server(80);
  const char *headers[] = {"X-Sputnik", "Host", "Content-Type", "X-Title", "X-Artist", "X-Museum"};
  server.collectHeaders(headers, sizeof(headers) / sizeof(headers[0]));
  server.addMiddleware([&](WebServer &s, Middleware::Callback next) {
    s.sendHeader("Cache-Control", "no-store");
    s.sendHeader("X-Frame-Options", "DENY");
    s.sendHeader("Referrer-Policy", "no-referrer");
    const String host = s.header("Host");
    if ((host != "sputnik.local" && host != address.toString()) ||
        (s.method() == HTTP_POST && s.header("X-Sputnik") != "1")) {
      s.send(403);
      return true;
    }
    if (!authenticated(s)) {
      s.requestAuthentication(DIGEST_AUTH, "Sputnik");
      return true;
    }
    return next();
  });

  const uint32_t start = millis();
  bool saved = false;
  Upload upload{};
  server.on("/", HTTP_GET, [&] {
    server.send_P(200, "text/html; charset=utf-8", kPage);
  });
  server.on("/gallery.js", HTTP_GET, [&] {
    server.send_P(200, "text/javascript; charset=utf-8", kGalleryScript);
  });
  server.on("/art.js", HTTP_GET, [&] {
    server.send_P(200, "text/javascript; charset=utf-8", kArtScript);
  });
  server.on("/state", HTTP_GET, [&] {
    sendState(server, rotation, current, queued, millis() - start, *buffer);
  });
  server.on("/frame", HTTP_GET, [&] {
    const long id = numberField(server.arg("index"));
    if (id < 1 || id > kLast || !present[id]) return server.send(404);
    const uint8_t *pixels;
    if (id <= kImageCount) pixels = gallery[id - 1];
    else if (prints::read(id, *buffer)) pixels = buffer->pixels;
    else return server.send(404);
    server.send_P(200, "application/octet-stream", reinterpret_cast<const char *>(pixels), kBytes);
  });
  server.on("/add", HTTP_POST, [&] {
    String title = WebServer::urlDecode(server.header("X-Title"));
    String artist = WebServer::urlDecode(server.header("X-Artist"));
    const long museum = numberField(server.header("X-Museum"));
    title.trim();
    artist.trim();
    auto &caption = buffer->caption;
    if (!upload.complete || !prints::validPixels(buffer->pixels) || title.isEmpty() ||
        title.length() >= sizeof(caption.title) || artist.length() >= sizeof(caption.artist) ||
        museum < 0) return server.send(400, "text/plain", "Check the title, artist and print.");
    unsigned id = kFirstAdded;
    while (id <= kLast && present[id]) ++id;
    if (id > kLast) return server.send(409, "text/plain", "Remove a print to make room.");
    caption = {};
    caption.museum = museum;
    title.toCharArray(caption.title, sizeof(caption.title));
    artist.toCharArray(caption.artist, sizeof(caption.artist));
    if (!prints::write(id, *buffer))
      return server.send(507, "text/plain", "Could not save this print to flash.");
    present[id] = true;
    server.send(200, "application/json", String("{\"id\":") + id + "}");
  }, [&] { upload.receive(server, *buffer); });
  server.on("/remove", HTTP_POST, [&] {
    const long id = numberField(server.arg("id"));
    if (id < kFirstAdded || id > kLast || !present[id]) return server.send(404);
    Rotation remaining = rotation;
    remaining.enabled[id] = 0;
    if (!remaining.after(0)) return server.send(409, "text/plain", "Save another artwork first.");
    if (!storeRotation(rotation, remaining) || !prints::erase(id))
      return server.send(500, "text/plain", "Could not remove this print.");
    present[id] = false;
    if (queued == id) queued = 0;
    if (current == id) current = 0;  // A new print can now reuse this ID.
    server.send(200, "text/plain", "OK");
  });
  server.on("/save", HTTP_POST, [&] {
    const long minutes = numberField(server.arg("minutes")), next = numberField(server.arg("next"));
    Rotation change{};
    if (!validMinutes(minutes) || !selection(server.arg("enabled"), present, change) ||
        next < 0 || next > kLast || (next && !change.enabled[next]))
      return server.send(400, "text/plain", "Check the interval and choose at least one artwork.");
    change.minutes = minutes;
    if (!storeRotation(rotation, change))
      return server.send(500, "text/plain", "Could not save the rotation.");
    queued = next;
    saved = true;
    server.send(200, "text/plain", "OK");
  });
  server.begin();
  while (!saved && millis() - start < kSessionMs) {
    upload = {};
    server.handleClient();
    delay(5);
  }
  if (saved) delay(600);
  server.stop();
}
