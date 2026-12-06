#include "bf_theme.h"

#include <Preferences.h>

#include "bf_json.h"
#include "bf_web.h"

namespace bf {
namespace theme {

#include "bf_theme_data.inc"

static const char kNamespace[] = "bf-theme";
static size_t gIndex = 0;
static bool gLoaded = false;
static uint32_t gRevision = 0;
static WebServer *gServer = nullptr;

static int find(const String &id) {
  for (size_t i = 0; i < kThemeCount; i++) {
    if (id == kThemes[i].id) return static_cast<int>(i);
  }
  return -1;
}

void load() {
  if (gLoaded) return;
  gLoaded = true;
  String id = kDefaultId;
  Preferences p;
  if (p.begin(kNamespace, true)) {
    id = p.getString("id", kDefaultId);
    p.end();
  }
  const int i = find(id);
  gIndex = i >= 0 ? static_cast<size_t>(i) : static_cast<size_t>(find(kDefaultId) < 0 ? 0 : find(kDefaultId));
}

const Data &current() {
  load();
  return kThemes[gIndex];
}

bool set(const String &id) {
  load();
  const int i = find(id);
  if (i < 0) return false;
  if (static_cast<size_t>(i) == gIndex) return true;
  Preferences p;
  if (p.begin(kNamespace, false)) {
    p.putString("id", id);
    p.end();
  }
  gIndex = static_cast<size_t>(i);
  gRevision++;
  Serial.printf("[theme] %s\n", kThemes[gIndex].name);
  return true;
}

uint32_t revision() { return gRevision; }

uint32_t screen(Color c) { return current().dark[c]; }

static void vars(String &out, const uint32_t *pal) {
  static const char *const kVar[C_COUNT] = {"bg",      "surface", "surface2", "text",   "muted",  "accent",
                                            "accent2", "header1", "header2",  "border", "danger", "accent-text"};
  out += ":root{";
  char buf[40];
  for (int i = 0; i < C_COUNT; i++) {
    snprintf(buf, sizeof buf, "--%s:#%06lX;", kVar[i], static_cast<unsigned long>(pal[i]));
    out += buf;
  }
  out += "}";
}

String css() {
  const Data &t = current();
  String s;
  s.reserve(900);
  vars(s, t.light);
  s += "@media (prefers-color-scheme:dark){";
  vars(s, t.dark);
  s += "}";
  return s;
}

static void sendJson(int code) {
  JsonWriter j;
  j.beginObject();
  j.add("theme", current().id);
  j.beginArray("themes");
  for (size_t i = 0; i < kThemeCount; i++) {
    j.beginObject();
    j.add("id", kThemes[i].id);
    j.add("nom", kThemes[i].name);
    j.endObject();
  }
  j.endArray();
  j.endObject();
  gServer->sendHeader("Cache-Control", "no-store");
  gServer->send(code, "application/json", j.str());
}

String settingsSection() {
  String s = F("<section id=\"apparence\"><h2>Apparence</h2><form method=\"post\" action=\"/theme\">"
               "<label for=\"theme\">Thème des pages");
  s += F(" (sur la centrale : aussi l'écran, et imposé aux modules qu'elle pilote)</label><select id=\"theme\" name=\"theme\">");
  for (size_t i = 0; i < kThemeCount; i++) {
    s += "<option value=\"";
    s += kThemes[i].id;
    s += i == gIndex ? "\" selected>" : "\">";
    s += kThemes[i].name;
    s += "</option>";
  }
  s += F("</select> <button type=\"submit\">Appliquer</button></form></section>");
  return s;
}

void registerRoutes(WebServer &server) {
  gServer = &server;
  load();
  server.on("/api/theme", HTTP_GET, []() { sendJson(200); });
  server.on("/api/theme", HTTP_POST, []() { sendJson(set(gServer->arg("theme")) ? 200 : 400); });
  server.on("/theme", HTTP_POST, []() {
    set(gServer->arg("theme"));
    gServer->sendHeader("Location", "/wifi#apparence", true);
    gServer->send(303, "text/plain", "");
  });
}

}  // namespace theme
}  // namespace bf
