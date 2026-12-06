#include "web_app.h"

#include <BigFarmCore.h>
#include <HTTPClient.h>
#include <WiFi.h>
#include <time.h>

#include <vector>

#include "camera_client.h"
#include "web_app_page.h"

namespace webapp {

// Une requête à servir par une tâche : la connexion du navigateur lui est confiée
// (le serveur web de la centrale passe aussitôt à la requête suivante).
enum Kind : uint8_t { JOB_PROXY = 0, JOB_ZIP_SERIES, JOB_ZIP_PHOTOS };

struct Job {
  WiFiClient client;
  Kind kind = JOB_PROXY;
  bool post = false;
  String path;  // chemin sur la caméra, avec sa requête
  String body;  // corps d'un POST (formulaire)
  String name;  // série (ZIP)
};

static const int kProxySlots = 6;  // requêtes en attente (chacune garde une connexion ouverte)
static QueueHandle_t gProxyQueue = nullptr;
static QueueHandle_t gZipQueue = nullptr;
static volatile bool gZipBusy = false;

// ---------------------------------------------------------------------------
// Réponses écrites directement sur la connexion du navigateur

static const char *reason(int code) {
  switch (code) {
    case 200: return "OK";
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 404: return "Not Found";
    case 502: return "Bad Gateway";
    case 503: return "Service Unavailable";
    default: return "";
  }
}

static void writeHead(WiFiClient &c, int code, const String &type, long length, const String &extra) {
  String h = "HTTP/1.1 " + String(code) + " " + reason(code) + "\r\nContent-Type: " + type + "\r\n";
  if (length >= 0) h += "Content-Length: " + String(length) + "\r\n";
  h += extra;
  h += "Connection: close\r\n\r\n";
  c.print(h);
}

static String jsonEscape(const String &s) {
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    const char ch = s[i];
    if (ch == '"' || ch == '\\') o += '\\';
    if (static_cast<uint8_t>(ch) >= 0x20) o += ch;
  }
  return o;
}

static void writeError(WiFiClient &c, int code, const String &message) {
  const String b = "{\"erreur\":\"" + jsonEscape(message) + "\"}";
  writeHead(c, code, "application/json; charset=utf-8", b.length(), "Cache-Control: no-store\r\n");
  c.print(b);
}

// ---------------------------------------------------------------------------
// Caméra

static String cameraHost() { return camclient::status().host; }

static bool openCamera(HTTPClient &http, const String &host, const String &path, uint32_t timeoutMs) {
  http.setConnectTimeout(3000);
  http.setTimeout(timeoutMs);
  if (!http.begin("http://" + host + path)) return false;
  const String auth = bf::auth::clientHeader();
  if (auth.length()) http.addHeader("Authorization", auth);
  return true;
}

static const char kRefused[] =
    "mot de passe BigFarm refusé par la caméra : mettre le même sur la centrale et sur la caméra";

// Relais d'une requête : même code, même type, même corps.
static void runProxy(Job &j) {
  const String host = cameraHost();
  if (host.length() == 0) {
    writeError(j.client, 503, "caméra introuvable");
    return;
  }
  HTTPClient http;
  if (!openCamera(http, host, j.path, 15000)) {
    writeError(j.client, 502, "adresse de caméra invalide");
    return;
  }
  static const char *keys[] = {"Content-Type", "Content-Disposition", "Cache-Control"};
  http.collectHeaders(keys, 3);
  int code;
  if (j.post) {
    http.addHeader("Content-Type", "application/x-www-form-urlencoded");
    code = http.POST(j.body);
  } else {
    code = http.GET();
  }
  if (code <= 0) {
    writeError(j.client, 502, "caméra injoignable");
  } else if (code == 401) {
    writeError(j.client, 502, kRefused);  // pas de 401 : le navigateur redemanderait le mot de passe de la centrale
  } else {
    String extra;
    if (http.header("Content-Disposition").length()) {
      extra += "Content-Disposition: " + http.header("Content-Disposition") + "\r\n";
    }
    const String cache = http.header("Cache-Control");
    extra += "Cache-Control: " + (cache.length() ? cache : String("no-store")) + "\r\n";
    const String type = http.header("Content-Type");
    writeHead(j.client, code, type.length() ? type : String("application/octet-stream"), http.getSize(), extra);
    http.writeToStream(&j.client);
  }
  http.end();
}

// ---------------------------------------------------------------------------
// Archive ZIP sans compression, écrite au fil de l'eau (descripteur de données après chaque fichier).

static uint32_t gCrcTable[256];

static void crcInit() {
  for (uint32_t i = 0; i < 256; i++) {
    uint32_t c = i;
    for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
    gCrcTable[i] = c;
  }
}

static uint32_t crcUpdate(uint32_t crc, const uint8_t *d, size_t n) {
  crc = ~crc;
  while (n--) crc = gCrcTable[(crc ^ *d++) & 0xFF] ^ (crc >> 8);
  return ~crc;
}

class ZipWriter {
 public:
  explicit ZipWriter(WiFiClient &c) : c_(c) {
    time_t now = time(nullptr);
    struct tm t;
    localtime_r(&now, &t);
    if (t.tm_year < 100) {  // heure inconnue : 1er janvier 2026
      t.tm_year = 126;
      t.tm_mon = 0;
      t.tm_mday = 1;
      t.tm_hour = t.tm_min = t.tm_sec = 0;
    }
    dosTime_ = static_cast<uint16_t>((t.tm_hour << 11) | (t.tm_min << 5) | (t.tm_sec / 2));
    dosDate_ = static_cast<uint16_t>(((t.tm_year - 80) << 9) | ((t.tm_mon + 1) << 5) | t.tm_mday);
  }

  bool ok() const { return ok_; }
  size_t count() const { return entries_.size(); }

  // Ajoute un fichier dont le contenu est lu sur `in` (`size` octets).
  bool addFile(const String &name, Stream &in, size_t size) {
    Entry e;
    e.name = name;
    e.offset = offset_;
    e.size = size;
    uint8_t h[30];
    header(h, 0x04034b50);
    put16(h + 4, 20);
    put16(h + 6, 0x0808);  // descripteur de données + noms en UTF-8
    put16(h + 8, 0);       // stocké, sans compression
    put16(h + 10, dosTime_);
    put16(h + 12, dosDate_);
    put32(h + 14, 0);
    put32(h + 18, 0);
    put32(h + 22, 0);
    put16(h + 26, name.length());
    put16(h + 28, 0);
    if (!write(h, 30) || !write(reinterpret_cast<const uint8_t *>(name.c_str()), name.length())) return false;

    uint8_t buf[4096];
    uint32_t crc = 0;
    size_t left = size;
    uint32_t lastData = millis();
    while (left > 0) {
      const int avail = in.available();
      if (avail <= 0) {
        if (millis() - lastData > 10000) return fail();
        delay(2);
        continue;
      }
      const size_t want = left < sizeof(buf) ? left : sizeof(buf);
      const int n = in.readBytes(buf, want < static_cast<size_t>(avail) ? want : static_cast<size_t>(avail));
      if (n <= 0) continue;
      lastData = millis();
      crc = crcUpdate(crc, buf, n);
      if (!write(buf, n)) return false;
      left -= n;
    }
    e.crc = crc;
    uint8_t d[16];
    header(d, 0x08074b50);
    put32(d + 4, crc);
    put32(d + 8, size);
    put32(d + 12, size);
    if (!write(d, 16)) return false;
    entries_.push_back(e);
    return true;
  }

  // Répertoire central et fin d'archive.
  bool finish() {
    const uint32_t start = offset_;
    for (const Entry &e : entries_) {
      uint8_t h[46];
      header(h, 0x02014b50);
      put16(h + 4, 20);
      put16(h + 6, 20);
      put16(h + 8, 0x0808);
      put16(h + 10, 0);
      put16(h + 12, dosTime_);
      put16(h + 14, dosDate_);
      put32(h + 16, e.crc);
      put32(h + 20, e.size);
      put32(h + 24, e.size);
      put16(h + 28, e.name.length());
      put16(h + 30, 0);
      put16(h + 32, 0);
      put16(h + 34, 0);
      put16(h + 36, 0);
      put32(h + 38, 0);
      put32(h + 42, e.offset);
      if (!write(h, 46) || !write(reinterpret_cast<const uint8_t *>(e.name.c_str()), e.name.length())) return false;
    }
    uint8_t z[22];
    header(z, 0x06054b50);
    put16(z + 4, 0);
    put16(z + 6, 0);
    put16(z + 8, entries_.size());
    put16(z + 10, entries_.size());
    put32(z + 12, offset_ - start);
    put32(z + 16, start);
    put16(z + 20, 0);
    return write(z, 22);
  }

 private:
  struct Entry {
    String name;
    uint32_t offset = 0;
    uint32_t size = 0;
    uint32_t crc = 0;
  };

  static void put16(uint8_t *p, uint16_t v) {
    p[0] = v & 0xFF;
    p[1] = v >> 8;
  }
  static void put32(uint8_t *p, uint32_t v) {
    for (int i = 0; i < 4; i++) p[i] = (v >> (8 * i)) & 0xFF;
  }
  static void header(uint8_t *p, uint32_t signature) { put32(p, signature); }

  bool write(const uint8_t *d, size_t n) {
    if (!ok_) return false;
    size_t done = 0;
    uint32_t start = millis();
    while (done < n) {
      const size_t w = c_.write(d + done, n - done);
      if (w == 0) {
        if (!c_.connected() || millis() - start > 15000) return fail();
        delay(5);
        continue;
      }
      done += w;
      start = millis();
    }
    offset_ += n;
    return true;
  }
  bool fail() {
    ok_ = false;
    return false;
  }

  WiFiClient &c_;
  std::vector<Entry> entries_;
  uint32_t offset_ = 0;
  uint16_t dosTime_ = 0;
  uint16_t dosDate_ = 0;
  bool ok_ = true;
};

// Liste des fichiers : chaînes du tableau "images" (séries) ou valeurs "nom" (photos).
static std::vector<String> parseNames(const String &body, bool series) {
  std::vector<String> names;
  if (series) {
    int p = body.indexOf("\"images\":[");
    if (p < 0) return names;
    p += 10;
    const int end = body.indexOf(']', p);
    while (p >= 0 && p < end) {
      const int a = body.indexOf('"', p);
      if (a < 0 || a > end) break;
      const int b = body.indexOf('"', a + 1);
      if (b < 0) break;
      names.push_back(body.substring(a + 1, b));
      p = b + 1;
    }
  } else {
    int p = 0;
    while ((p = body.indexOf("\"nom\":\"", p)) >= 0) {
      const int a = p + 7;
      const int b = body.indexOf('"', a);
      if (b < 0) break;
      names.push_back(body.substring(a, b));
      p = b + 1;
    }
  }
  return names;
}

static String urlEncode(const String &s) {
  static const char hex[] = "0123456789ABCDEF";
  String o;
  for (size_t i = 0; i < s.length(); i++) {
    const uint8_t c = static_cast<uint8_t>(s[i]);
    if (isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
      o += static_cast<char>(c);
    } else {
      o += '%';
      o += hex[c >> 4];
      o += hex[c & 15];
    }
  }
  return o;
}

static void runZip(Job &j) {
  const bool series = j.kind == JOB_ZIP_SERIES;
  const String host = cameraHost();
  if (host.length() == 0) {
    writeError(j.client, 503, "caméra introuvable");
    return;
  }
  // Liste des fichiers
  String listBody;
  {
    HTTPClient http;
    const String path = series ? "/api/timelapse/images?serie=" + urlEncode(j.name) : String("/api/photos");
    if (!openCamera(http, host, path, 20000)) {
      writeError(j.client, 502, "adresse de caméra invalide");
      return;
    }
    const int code = http.GET();
    if (code == 200) listBody = http.getString();
    http.end();
    if (code == 401) {
      writeError(j.client, 502, kRefused);
      return;
    }
    if (code != 200) {
      writeError(j.client, code > 0 ? 502 : 503, code > 0 ? "liste refusée par la caméra" : "caméra injoignable");
      return;
    }
  }
  const std::vector<String> names = parseNames(listBody, series);
  listBody = String();
  if (names.empty()) {
    writeError(j.client, 404, "aucune image");
    return;
  }

  const String file = series ? j.name : String("photos");
  writeHead(j.client, 200, "application/zip", -1,
            "Content-Disposition: attachment; filename=\"" + file + ".zip\"\r\nCache-Control: no-store\r\n");
  ZipWriter zip(j.client);
  uint32_t skipped = 0;
  for (size_t i = 0; i < names.size() && zip.ok(); i++) {
    HTTPClient http;
    const String path = series ? "/tl?serie=" + urlEncode(j.name) + "&nom=" + urlEncode(names[i])
                               : "/photo?nom=" + urlEncode(names[i]);
    if (!openCamera(http, host, path, 15000)) break;
    const int code = http.GET();
    const int size = http.getSize();
    if (code == 200 && size > 0) {
      zip.addFile((series ? j.name + "/" : String()) + names[i], *http.getStreamPtr(), static_cast<size_t>(size));
    } else {
      skipped++;
    }
    http.end();
  }
  if (zip.ok()) zip.finish();
  Serial.printf("[web] ZIP %s : %u fichier(s), %u ignoré(s)%s\n", file.c_str(), static_cast<unsigned>(zip.count()),
                static_cast<unsigned>(skipped), zip.ok() ? "" : ", interrompu");
}

// ---------------------------------------------------------------------------
// Tâches

static void proxyTask(void *) {
  for (;;) {
    Job *j = nullptr;
    if (xQueueReceive(gProxyQueue, &j, portMAX_DELAY) != pdTRUE || j == nullptr) continue;
    j->client.setTimeout(15);
    runProxy(*j);
    j->client.flush();
    j->client.stop();
    delete j;
  }
}

static void zipTask(void *) {
  for (;;) {
    Job *j = nullptr;
    if (xQueueReceive(gZipQueue, &j, portMAX_DELAY) != pdTRUE || j == nullptr) continue;
    gZipBusy = true;
    j->client.setTimeout(15);
    runZip(*j);
    j->client.flush();
    j->client.stop();
    delete j;
    gZipBusy = false;
  }
}

// ---------------------------------------------------------------------------
// Routes

static WebServer *gServer = nullptr;

static String formFromArgs(WebServer &server) {
  String out;
  for (int i = 0; i < server.args(); i++) {
    if (server.argName(i) == "plain") continue;
    if (out.length()) out += '&';
    out += urlEncode(server.argName(i)) + "=" + urlEncode(server.arg(i));
  }
  return out;
}

static bool enqueue(QueueHandle_t q, Job *j) {
  if (xQueueSend(q, &j, 0) == pdTRUE) return true;
  delete j;
  return false;
}

// « /cam/<chemin> » : relayé vers « <chemin> » sur la caméra.
class CamRoute : public RequestHandler {
 public:
  bool canHandle(HTTPMethod method, String uri) override {
    return (method == HTTP_GET || method == HTTP_POST) && uri.startsWith("/cam/");
  }

  bool handle(WebServer &server, HTTPMethod method, String uri) override {
    Job *j = new Job();
    j->kind = JOB_PROXY;
    j->post = method == HTTP_POST;
    j->path = uri.substring(4);
    const String form = formFromArgs(server);
    if (j->post) {
      j->body = form;
    } else if (form.length()) {
      j->path += "?" + form;
    }
    j->client = server.client();
    if (!enqueue(gProxyQueue, j)) {
      server.sendHeader("Retry-After", "2");
      server.send(503, "application/json", "{\"erreur\":\"centrale occupée, réessayer\"}");
    }
    return true;  // la tâche répond ; le serveur ne doit rien envoyer
  }
};

static void handleZip() {
  WebServer &s = *gServer;
  Job *j = new Job();
  if (s.hasArg("serie")) {
    j->kind = JOB_ZIP_SERIES;
    j->name = s.arg("serie");
    for (size_t i = 0; i < j->name.length(); i++) {
      const char c = j->name[i];
      if (!isalnum(static_cast<unsigned char>(c)) && c != '-' && c != '_') {
        delete j;
        s.send(400, "text/plain; charset=utf-8", "Nom de série invalide");
        return;
      }
    }
  } else {
    j->kind = JOB_ZIP_PHOTOS;
  }
  if (gZipBusy) {
    delete j;
    s.send(503, "text/plain; charset=utf-8", "Un téléchargement est déjà en cours : réessayer à la fin.");
    return;
  }
  j->client = s.client();
  if (!enqueue(gZipQueue, j)) {
    s.send(503, "text/plain; charset=utf-8", "Un téléchargement est déjà en cours : réessayer à la fin.");
  }
}

// État de la caméra vu par la centrale (sans interroger la caméra).
static void handleState() {
  const camclient::Status st = camclient::status();
  bf::JsonWriter j;
  j.beginObject();
  j.add("etat", camclient::stateText(st.state));
  j.add("trouvee", st.host.length() > 0 && st.state != camclient::STATE_NOT_FOUND);
  j.add("adresse", st.host);
  j.add("identifiant", st.id);
  j.add("firmware", st.firmware);
  if (st.message.length()) j.add("message", st.message);
  j.add("centrale", bf::hostName());
  j.add("mot_de_passe", bf::auth::hasPassword());
  j.endObject();
  gServer->sendHeader("Cache-Control", "no-store");
  gServer->send(200, "application/json", j.str());
}

static void handlePage() {
  String page = bf::pageHeader("BigFarm");
  page += FPSTR(kAppPageHtml);
  page += bf::pageFooter();
  gServer->send(200, "text/html; charset=utf-8", page);
}

void begin(WebServer &server) {
  gServer = &server;
  crcInit();
  gProxyQueue = xQueueCreate(kProxySlots, sizeof(Job *));
  gZipQueue = xQueueCreate(1, sizeof(Job *));
  // Cœur 0, comme la lecture du flux : le cœur 1 garde l'écran et le serveur web.
  xTaskCreatePinnedToCore(proxyTask, "bf-relais", 8192, nullptr, 1, nullptr, 0);
  xTaskCreatePinnedToCore(zipTask, "bf-zip", 12288, nullptr, 1, nullptr, 0);

  server.on("/", HTTP_GET, handlePage);
  server.on("/api/centrale", HTTP_GET, handleState);
  server.on("/telecharger", HTTP_GET, handleZip);
  server.addHandler(new CamRoute());
}

}  // namespace webapp
