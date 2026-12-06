#include "bf_auth.h"

#include <Preferences.h>
#include <esp_system.h>
#include <mbedtls/base64.h>

namespace bf {
namespace auth {

static const char kNamespace[] = "bf-auth";
static const char kRealm[] = "BigFarm";
static String gPassword;
static String gStreamKey;
static uint32_t gRevision = 0;
static bool gLoaded = false;

void load() {
  if (gLoaded) return;
  gLoaded = true;
  Preferences p;
  if (p.begin(kNamespace, true)) {
    gPassword = p.getString("pass", "");
    p.end();
  }
  char key[17];
  for (int i = 0; i < 8; i++) snprintf(key + 2 * i, 3, "%02x", static_cast<unsigned>(esp_random() & 0xFF));
  gStreamKey = key;
  Serial.printf("[auth] mot de passe BigFarm : %s\n", gPassword.length() ? "défini" : "aucun (accès libre)");
}

bool hasPassword() {
  load();
  return gPassword.length() > 0;
}

const String &password() {
  load();
  return gPassword;
}

bool valid(const String &pass) {
  if (pass.length() < kMinLength || pass.length() > kMaxLength) return false;
  for (size_t i = 0; i < pass.length(); i++) {
    const char c = pass[i];
    if (c < 0x20 || c > 0x7E) return false;
  }
  return true;
}

bool set(const String &pass) {
  load();
  if (pass.length() && !valid(pass)) return false;
  Preferences p;
  if (!p.begin(kNamespace, false)) return false;
  p.putString("pass", pass);
  p.end();
  gPassword = pass;
  gRevision++;
  Serial.printf("[auth] mot de passe BigFarm %s\n", pass.length() ? "enregistré" : "retiré");
  return true;
}

uint32_t revision() { return gRevision; }

const String &streamKey() {
  load();
  return gStreamKey;
}

// Comparaison en temps constant (pour la forme).
static bool sameText(const String &a, const String &b) {
  if (a.length() != b.length()) return false;
  uint8_t diff = 0;
  for (size_t i = 0; i < a.length(); i++) diff |= static_cast<uint8_t>(a[i] ^ b[i]);
  return diff == 0;
}

bool checkHeader(const String &authorization) {
  if (!hasPassword()) return true;
  String v = authorization;
  v.trim();
  if (!v.startsWith("Basic ") && !v.startsWith("basic ")) return false;
  const String b64 = v.substring(6);
  unsigned char out[160];
  size_t len = 0;
  if (b64.length() > 200 ||
      mbedtls_base64_decode(out, sizeof(out) - 1, &len, reinterpret_cast<const unsigned char *>(b64.c_str()),
                            b64.length()) != 0) {
    return false;
  }
  out[len] = 0;
  const char *colon = strchr(reinterpret_cast<const char *>(out), ':');
  if (colon == nullptr) return false;
  return sameText(String(colon + 1), gPassword);  // identifiant libre
}

String clientHeader() {
  if (!hasPassword()) return String();
  const String plain = "bigfarm:" + gPassword;
  unsigned char out[128];
  size_t len = 0;
  if (mbedtls_base64_encode(out, sizeof(out) - 1, &len, reinterpret_cast<const unsigned char *>(plain.c_str()),
                            plain.length()) != 0) {
    return String();
  }
  out[len] = 0;
  return "Basic " + String(reinterpret_cast<const char *>(out));
}

bool authorized(WebServer &server) {
  if (!hasPassword()) return true;
  return server.hasHeader("Authorization") && checkHeader(server.header("Authorization"));
}

// Premier gestionnaire de la chaîne : retrouve le gestionnaire réel, contrôle le mot de passe,
// puis lui passe la main (requête et envoi de fichier).
class Gate : public RequestHandler {
 public:
  explicit Gate(WebServer &server) : server_(server) {}

  bool canHandle(HTTPMethod method, String uri) override { return target(method, uri) != nullptr; }

  bool canUpload(String uri) override {
    RequestHandler *h = target(server_.method(), uri);
    return h != nullptr && h->canUpload(uri);
  }

  void upload(WebServer &server, String uri, HTTPUpload &up) override {
    if (!authorized(server)) return;  // données ignorées ; la réponse 401 suit dans handle()
    RequestHandler *h = target(server.method(), uri);
    if (h) h->upload(server, uri, up);
  }

  bool handle(WebServer &server, HTTPMethod method, String uri) override {
    RequestHandler *h = target(method, uri);
    if (h == nullptr) return false;
    if (!authorized(server)) {
      server.requestAuthentication(BASIC_AUTH, kRealm,
                                   "Mot de passe BigFarm requis (identifiant : bigfarm).");
      return true;
    }
    return h->handle(server, method, uri);
  }

 private:
  RequestHandler *target(HTTPMethod method, const String &uri) {
    for (RequestHandler *h = next(); h != nullptr; h = h->next()) {
      if (h->canHandle(method, uri)) return h;
    }
    return nullptr;
  }

  WebServer &server_;
};

void protect(WebServer &server) {
  load();
  server.addHandler(new Gate(server));
}

}  // namespace auth
}  // namespace bf
