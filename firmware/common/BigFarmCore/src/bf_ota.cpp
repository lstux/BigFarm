#include "bf_ota.h"

#include <ArduinoOTA.h>
#include <ESPmDNS.h>
#include <HTTPClient.h>
#include <Update.h>
#include <WiFi.h>
#include <WiFiClientSecure.h>
#include <esp_ota_ops.h>

#include "bf_auth.h"
#include "bf_system.h"
#include "bf_web.h"

namespace bf {

static const uint16_t kOtaPort = 3232;

static WebServer *gServer = nullptr;
static OtaHooks gHooks;
static volatile bool gInProgress = false;
static uint32_t gRestartAt = 0;
static String gLastResult;
static uint8_t gLastPercent = 255;

static void notifyStart() {
  gInProgress = true;
  gLastPercent = 255;
  if (gHooks.onStart) gHooks.onStart();
}

static void notifyProgress(uint32_t done, uint32_t total) {
  if (total == 0) return;
  const uint8_t pct = static_cast<uint8_t>(done * 100ULL / total);
  if (pct == gLastPercent) return;
  gLastPercent = pct;
  if (gHooks.onProgress) gHooks.onProgress(pct);
}

static void notifyEnd(bool ok, const String &message) {
  gInProgress = false;
  gLastResult = message;
  Serial.printf("[maj] %s\n", message.c_str());
  if (gHooks.onEnd) gHooks.onEnd(ok, message.c_str());
}

// ---------------------------------------------------------------------------
// Mise à jour depuis le site du projet (GitHub Pages)

#ifndef BF_UPDATE_BASE
#define BF_UPDATE_BASE "https://lstux.github.io/BigFarm/flash/"
#endif

// Le cœur Arduino valide un nouveau firmware dès son démarrage ; on attend qu'il ait retrouvé le Wi-Fi.
extern "C" bool verifyRollbackLater() { return true; }

static const uint32_t kValidAfterMs = 30000, kGiveUpMs = 180000;
static const uint32_t kFirstCheckMs = 90000, kCheckEveryMs = 24UL * 3600 * 1000, kRetryMs = 3600000;
static bool gPending = false, gSiteRequested = false, gChecked = false;
static String gLatest, gMd5, gSiteError;
static int gSize = 0;
static uint32_t gCheckedAt = 0, gLastTry = 0;

// « 0.5.1 » plus récent que « 0.5.0 » ? Faux si l'une des deux est illisible.
static bool newerVersion(const char *candidate, const char *current) {
  int a[3], b[3];
  if (sscanf(candidate, "%d.%d.%d", &a[0], &a[1], &a[2]) != 3 || sscanf(current, "%d.%d.%d", &b[0], &b[1], &b[2]) != 3)
    return false;
  for (int i = 0; i < 3; i++)
    if (a[i] != b[i]) return a[i] > b[i];
  return false;
}

// Valeur d'une clé dans le petit manifest JSON (chaîne ou nombre), sans bibliothèque JSON.
static String manifestValue(const String &json, const char *key) {
  const int k = json.indexOf(String("\"") + key + "\"");
  if (k < 0) return "";
  int i = json.indexOf(':', k);
  if (i < 0) return "";
  i++;
  while (i < static_cast<int>(json.length()) && json[i] == ' ') i++;
  if (i < static_cast<int>(json.length()) && json[i] == '"') {
    const int end = json.indexOf('"', i + 1);
    return end < 0 ? "" : json.substring(i + 1, end);
  }
  int end = i;
  while (end < static_cast<int>(json.length()) && isdigit(static_cast<unsigned char>(json[end]))) end++;
  return json.substring(i, end);
}

#ifdef BF_UPDATE_DIR
// Certificats racine (Mozilla), embarqués par tools/crt_bundle.py et board_build.embed_files.
extern const uint8_t kRootCerts[] asm("_binary_cert_x509_crt_bundle_bin_start");

static String siteUrl(const char *file) { return String(BF_UPDATE_BASE) + BF_UPDATE_DIR + "/" + file; }

static bool siteGet(HTTPClient &http, WiFiClientSecure &tls, const String &url, int &code) {
  tls.setCACertBundle(kRootCerts);
  http.setConnectTimeout(8000);
  http.setTimeout(15000);
  http.setFollowRedirects(HTTPC_STRICT_FOLLOW_REDIRECTS);
  code = 0;
  if (!http.begin(tls, url)) return false;
  http.setUserAgent(String("BigFarm/") + firmwareVersion());
  code = http.GET();
  return code == 200;
}
#endif

bool otaSiteCheck() {
#ifdef BF_UPDATE_DIR
  if (WiFi.status() != WL_CONNECTED) {
    gSiteError = "pas de Wi-Fi";
    return false;
  }
  WiFiClientSecure tls;
  HTTPClient http;
  int code = 0;
  if (!siteGet(http, tls, siteUrl("manifest.json"), code)) {
    gSiteError = code > 0 ? "site : erreur " + String(code) : String("site injoignable");
    http.end();
    return false;
  }
  const String body = http.getString();
  http.end();
  const String version = manifestValue(body, "version");
  if (!version.length()) {
    gSiteError = "manifest illisible";
    return false;
  }
  gLatest = version;
  gMd5 = manifestValue(body, "md5");
  gSize = manifestValue(body, "size").toInt();
  gCheckedAt = millis() ? millis() : 1;
  gChecked = true;
  gSiteError = "";
  Serial.printf("[maj] site : version %s publiée (installée : %s)\n", gLatest.c_str(), firmwareVersion());
  return true;
#else
  gSiteError = "non disponible pour ce module";
  return false;
#endif
}

static void siteInstall() {
#ifdef BF_UPDATE_DIR
  if (!otaSiteCheck()) {
    notifyEnd(false, "échec : " + gSiteError);
    return;
  }
  if (!newerVersion(gLatest.c_str(), firmwareVersion())) {
    gLastResult = "déjà à jour (" + gLatest + ")";
    return;
  }
  Serial.printf("[maj] téléchargement de la version %s depuis le site\n", gLatest.c_str());
  notifyStart();
  WiFiClientSecure tls;
  HTTPClient http;
  int code = 0;
  if (!siteGet(http, tls, siteUrl("firmware.bin"), code)) {
    http.end();
    notifyEnd(false, "échec : téléchargement (" + String(code) + ")");
    return;
  }
  const int length = http.getSize();
  if (length < 100000 || (gSize && length != gSize)) {
    http.end();
    notifyEnd(false, "échec : taille inattendue");
    return;
  }
  if (!Update.begin(length, U_FLASH)) {
    http.end();
    notifyEnd(false, "échec : pas assez de place");
    return;
  }
  if (gMd5.length() == 32) Update.setMD5(gMd5.c_str());
  Update.onProgress([](size_t done, size_t total) { notifyProgress(done, total); });
  const size_t written = Update.writeStream(*http.getStreamPtr());
  http.end();
  if (written != static_cast<size_t>(length) || !Update.end()) {
    const String err = String("échec : ") + Update.errorString();
    Update.abort();
    notifyEnd(false, err);
    return;
  }
  notifyEnd(true, "réussie (" + gLatest + "), redémarrage");
  gRestartAt = millis() + 1500;
#endif
}

void otaSiteInstall() { gSiteRequested = true; }
String otaSiteLatest() { return gLatest; }
bool otaSiteNewer() { return gLatest.length() && newerVersion(gLatest.c_str(), firmwareVersion()); }

static bool runningPending() {
  esp_ota_img_states_t state;
  const esp_partition_t *running = esp_ota_get_running_partition();
  return running != nullptr && esp_ota_get_state_partition(running, &state) == ESP_OK &&
         state == ESP_OTA_IMG_PENDING_VERIFY;
}

// Nouveau firmware : gardé dès qu'il a le Wi-Fi depuis 30 s, abandonné s'il ne l'a pas après 3 min.
static void siteLoop() {
  const uint32_t now = millis();
  const bool online = WiFi.status() == WL_CONNECTED;
  if (gPending) {
    if (online && now > kValidAfterMs) {
      esp_ota_mark_app_valid_cancel_rollback();
      gPending = false;
      Serial.println("[maj] nouveau firmware validé");
    } else if (now > kGiveUpMs) {
      Serial.println("[maj] pas de Wi-Fi avec le nouveau firmware : retour au précédent");
      notifyEnd(false, "retour à la version précédente");
      delay(500);
      esp_ota_mark_app_invalid_rollback_and_reboot();
    }
    return;
  }
  if (!online || gInProgress || gRestartAt) return;
  if (gSiteRequested) {
    gSiteRequested = false;
    siteInstall();
    return;
  }
#ifdef BF_UPDATE_DIR
  const bool due = !gChecked ? now > kFirstCheckMs : now - gCheckedAt > kCheckEveryMs;
  if (due && (gLastTry == 0 || now - gLastTry > kRetryMs)) {
    gLastTry = now;
    gChecked = true;
    otaSiteCheck();
  }
#endif
}

static void handleSiteState() {
  if (gServer->hasArg("verifier")) otaSiteCheck();
  JsonWriter j;
  j.beginObject();
  j.add("installee", firmwareVersion());
  if (gLatest.length()) j.add("publiee", gLatest);
  j.add("plus_recente", otaSiteNewer());
  if (gSiteError.length()) j.add("erreur", gSiteError);
  j.add("en_cours", static_cast<bool>(gInProgress) || gSiteRequested);
  if (gLastResult.length()) j.add("derniere", gLastResult);
  j.endObject();
  gServer->send(200, "application/json; charset=utf-8", j.str());
}

static void handleSiteInstall() {
  otaSiteInstall();
  gServer->send(202, "text/plain; charset=utf-8",
                "Téléchargement lancé : le module redémarre tout seul s'il trouve une version plus récente.");
}

// ---------------------------------------------------------------------------
// Page web /maj

static const char kPageHtml[] PROGMEM = R"HTML(
<section><h2>Mettre à jour le firmware</h2>
<p>Fichier produit par PlatformIO : <code>.pio/build/&lt;environnement&gt;/firmware.bin</code>.
Le module redémarre sur la nouvelle version une fois le fichier vérifié.</p>
<form id="f" method="post" action="/maj" enctype="multipart/form-data">
<input type="file" name="firmware" accept=".bin" required>
<p><button type="submit">Envoyer la mise à jour</button></p>
</form>
<p id="etat"></p>
</section>
<script>
document.getElementById('f').onsubmit=function(ev){
  ev.preventDefault();
  var fichier=this.elements.firmware.files[0];if(!fichier)return;
  var d=new FormData();d.append('firmware',fichier,fichier.name);
  var x=new XMLHttpRequest(),etat=document.getElementById('etat');
  x.upload.onprogress=function(e){if(e.lengthComputable)etat.textContent='Envoi : '+Math.round(e.loaded*100/e.total)+' %';};
  x.onload=function(){etat.textContent=x.responseText;};
  x.onerror=function(){etat.textContent='Connexion perdue (le module redémarre peut-être déjà).';};
  x.open('POST','/maj');x.send(d);etat.textContent='Envoi…';
};
</script>
)HTML";

static const char kSitePageHtml[] PROGMEM = R"HTML(
<section id="site"><h2>Depuis le site du projet</h2>
<p>Le module télécharge lui-même le dernier firmware compilé par GitHub (page de flash du site).</p>
<p id="pub">…</p>
<p><button type="button" id="ver">Vérifier</button> <button type="button" id="ins" disabled>Installer</button></p>
</section>
<script>
(function(){
var pub=document.getElementById('pub'),ins=document.getElementById('ins'),ver=document.getElementById('ver');
function show(e){
  if(e.en_cours){pub.textContent='Mise à jour en cours…';ins.disabled=true;return;}
  var t=e.publiee?('Dernière version publiée : '+e.publiee+(e.plus_recente?' (plus récente)':' (déjà installée)')):'Version publiée : pas encore lue.';
  if(e.erreur)t+=' — '+e.erreur;
  if(e.derniere)t+=' — dernière mise à jour : '+e.derniere;
  pub.textContent=t;ins.disabled=!e.plus_recente;
}
function lire(v){return fetch('/maj/site'+(v?'?verifier=1':'')).then(function(r){return r.json();}).then(show).catch(function(){pub.textContent='Module injoignable (il redémarre peut-être).';});}
ver.onclick=function(){pub.textContent='Lecture du site…';lire(true);};
ins.onclick=function(){if(!confirm('Installer la dernière version ? Le module redémarre.'))return;ins.disabled=true;
  fetch('/maj/site',{method:'POST'}).then(function(){pub.textContent='Téléchargement… le module redémarre tout seul.';setTimeout(function(){location.reload();},60000);});};
lire(false);
})();
</script>
)HTML";

static void handlePage() {
  String page = pageHeader(String(moduleLabel()) + " — mise à jour");
  const esp_partition_t *running = esp_ota_get_running_partition();
  page += "<section><p>Version actuelle : <b>" + htmlEscape(firmwareVersion()) + "</b>";
  if (running != nullptr) page += " (partition " + htmlEscape(running->label) + ")";
  page += ". Place disponible : " + humanBytes(ESP.getFreeSketchSpace()) + ".</p>";
  if (gLastResult.length()) page += "<p>Dernière mise à jour : " + htmlEscape(gLastResult) + "</p>";
  page += F("</section>");
  page += FPSTR(kPageHtml);
#ifdef BF_UPDATE_DIR
  page += FPSTR(kSitePageHtml);
#endif
  page += pageFooter();
  gServer->send(200, "text/html; charset=utf-8", page);
}

static void handleUpload() {
  HTTPUpload &up = gServer->upload();
  if (up.status == UPLOAD_FILE_START) {
    Serial.printf("[maj] réception de %s\n", up.filename.c_str());
    notifyStart();
    if (!Update.begin(UPDATE_SIZE_UNKNOWN, U_FLASH)) {
      Update.printError(Serial);
    }
  } else if (up.status == UPLOAD_FILE_WRITE) {
    if (Update.isRunning() && Update.write(up.buf, up.currentSize) != up.currentSize) {
      Update.printError(Serial);
    }
    // Taille totale inconnue côté serveur : progression approximative sur la place disponible.
    notifyProgress(up.totalSize, ESP.getFreeSketchSpace());
  } else if (up.status == UPLOAD_FILE_END) {
    if (Update.isRunning()) Update.end(true);
  } else if (up.status == UPLOAD_FILE_ABORTED) {
    Update.abort();
    notifyEnd(false, "envoi interrompu");
  }
}

static void handleDone() {
  if (Update.hasError() || !Update.isFinished()) {
    const String err = String("échec : ") + Update.errorString();
    notifyEnd(false, err);
    gServer->send(500, "text/plain; charset=utf-8", "Échec de la mise à jour (" + String(Update.errorString()) +
                                                         "). Le module garde sa version actuelle.");
    return;
  }
  notifyEnd(true, "réussie, redémarrage");
  gServer->sendHeader("Connection", "close");
  gServer->send(200, "text/plain; charset=utf-8",
                "Mise à jour réussie. Le module redémarre, recharger la page dans une vingtaine de secondes.");
  gRestartAt = millis() + 1500;
}

// ---------------------------------------------------------------------------

// espota : le mot de passe BigFarm, ou « bigfarm-setup » tant qu'aucun n'est défini.
static uint32_t gAuthRevision = 0;
static void applyOtaPassword() {
  gAuthRevision = auth::revision();
  ArduinoOTA.setPassword(auth::hasPassword() ? auth::password().c_str() : auth::kDefaultOtaPassword);
}

void otaBegin(WebServer &server, const OtaHooks &hooks) {
  gServer = &server;
  gHooks = hooks;
  gPending = runningPending();
  if (gPending) Serial.println("[maj] nouveau firmware : validé quand il aura retrouvé le Wi-Fi");

  // espota (PlatformIO). Le mDNS est déjà démarré par WifiSetup : on annonce
  // seulement le service Arduino, sans redémarrer le mDNS.
  ArduinoOTA.setHostname(hostName().c_str());
  applyOtaPassword();
  ArduinoOTA.setPort(kOtaPort);
  ArduinoOTA.setMdnsEnabled(false);
  ArduinoOTA.setRebootOnSuccess(true);
  ArduinoOTA.onStart([]() {
    Serial.println("[maj] mise à jour par espota");
    notifyStart();
  });
  ArduinoOTA.onProgress([](unsigned int done, unsigned int total) { notifyProgress(done, total); });
  ArduinoOTA.onEnd([]() { notifyEnd(true, "réussie, redémarrage"); });
  ArduinoOTA.onError([](ota_error_t e) {
    const char *msg = e == OTA_AUTH_ERROR      ? "mot de passe refusé"
                      : e == OTA_BEGIN_ERROR   ? "démarrage impossible (place ?)"
                      : e == OTA_CONNECT_ERROR ? "connexion perdue"
                      : e == OTA_RECEIVE_ERROR ? "réception interrompue"
                                               : "vérification finale échouée";
    notifyEnd(false, String("échec : ") + msg);
  });
  ArduinoOTA.begin();
  MDNS.enableArduino(kOtaPort, true);

  server.on("/maj", HTTP_GET, handlePage);
  server.on("/maj", HTTP_POST, handleDone, handleUpload);
  server.on("/maj/site", HTTP_GET, handleSiteState);
  server.on("/maj/site", HTTP_POST, handleSiteInstall);
  addNavLink("/maj", "Mise à jour");
  Serial.printf("[maj] OTA prêt : espota sur %s.local:%u, ou page /maj\n", hostName().c_str(), kOtaPort);
}

void otaLoop() {
  // ArduinoOTA ne change pas de mot de passe une fois démarré : redémarrage pour l'appliquer.
  if (gAuthRevision != auth::revision() && gRestartAt == 0) {
    gAuthRevision = auth::revision();
    Serial.println("[maj] mot de passe changé : redémarrage pour l'appliquer aux mises à jour");
    gRestartAt = millis() + 2000;
  }
  ArduinoOTA.handle();
  siteLoop();
  if (gRestartAt != 0 && static_cast<int32_t>(millis() - gRestartAt) >= 0) {
    Serial.println("[maj] redémarrage");
    delay(100);
    ESP.restart();
  }
}

bool otaInProgress() { return gInProgress; }

void addOtaStatus(JsonWriter &j) {
  j.beginObject("mise_a_jour");
  const esp_partition_t *running = esp_ota_get_running_partition();
  if (running != nullptr) j.add("partition", running->label);
  j.add("place_disponible", humanBytes(ESP.getFreeSketchSpace()));
  j.add("espota_port", kOtaPort);
  j.add("en_cours", static_cast<bool>(gInProgress));
  if (gLastResult.length()) j.add("derniere", gLastResult);
  if (gLatest.length()) j.add("publiee", gLatest);
  j.add("plus_recente", otaSiteNewer());
  if (gSiteError.length()) j.add("erreur_site", gSiteError);
  j.add("a_valider", gPending);
  j.endObject();
}

}  // namespace bf
