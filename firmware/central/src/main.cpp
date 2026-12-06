// BigFarm Central.
//
// - Écran tactile 480x480 (LVGL) : Accueil, Caméra, Mesures, Commandes, Modules, Réglages.
// - Caméra : découverte automatique (mDNS) du module BigFarm Cam, flux affiché à l'écran.
// - Diagnostic au démarrage : mémoire réelle, PSRAM, bus du tactile (GT911), microSD.
// - Web : diagnostic (/) et configuration Wi-Fi ; console série (« aide »).
//
// Les sorties de la carte fille ne sont pas touchées.

#include <Arduino.h>
#include <BigFarmCore.h>
#include <SD.h>
#include <SPI.h>
#include <WebServer.h>
#include <Wire.h>

#include <vector>

#include "board_guition_4848s040.h"
#include "camera_client.h"
#include "web_app.h"
#include "camera_view.h"
#include "display.h"
#include "ui.h"
#include "wifi_panel.h"

#ifndef BF_FW_VERSION
#define BF_FW_VERSION "dev"
#endif

static WebServer server(80);
static bf::WifiSetup wifi;
static bf::SerialConsole console;

static bf::PsramTestResult psramTest;
static bf::StorageTestResult sdTest;
static SPIClass sdSpi(FSPI);

// ---------------------------------------------------------------------------
// Tactile (I2C)

struct TouchDiag {
  bool done = false;
  std::vector<uint8_t> found;  // adresses qui répondent sur le bus du tactile
  bool gt911 = false;
  uint8_t gt911Address = 0;
  String productId;
  uint16_t firmware = 0;
};
static TouchDiag touchDiag;

// Lit des registres 16 bits du GT911 (adresse de registre sur 2 octets, poids fort d'abord).
static bool gt911Read(uint8_t addr, uint16_t reg, uint8_t *out, uint8_t len) {
  Wire.beginTransmission(addr);
  Wire.write(static_cast<uint8_t>(reg >> 8));
  Wire.write(static_cast<uint8_t>(reg & 0xFF));
  if (Wire.endTransmission(false) != 0) return false;
  if (Wire.requestFrom(addr, len) != len) return false;
  for (uint8_t i = 0; i < len; i++) out[i] = Wire.read();
  return true;
}

static void scanTouchBus() {
  touchDiag = TouchDiag();
  touchDiag.done = true;
  Serial.println("[i2c] scan du bus du tactile...");
  for (uint8_t addr = 1; addr < 127; addr++) {
    Wire.beginTransmission(addr);
    if (Wire.endTransmission() == 0) touchDiag.found.push_back(addr);
  }
  for (size_t i = 0; i < touchDiag.found.size(); i++) {
    const uint8_t addr = touchDiag.found[i];
    Serial.printf("[i2c]   0x%02x\n", addr);
    if (addr != BOARD_GT911_ADDR_A && addr != BOARD_GT911_ADDR_B) continue;
    // Registres 0x8140-0x8143 : identifiant produit (ASCII), 0x8144-0x8145 : firmware.
    uint8_t buf[6] = {0};
    if (gt911Read(addr, 0x8140, buf, sizeof buf)) {
      char id[5];
      memcpy(id, buf, 4);
      id[4] = '\0';
      touchDiag.gt911 = true;
      touchDiag.gt911Address = addr;
      touchDiag.productId = id;
      touchDiag.firmware = buf[4] | (buf[5] << 8);
      Serial.printf("[i2c] contrôleur tactile : GT%s à 0x%02x, firmware 0x%04x\n", id, addr, touchDiag.firmware);
    }
  }
  if (touchDiag.found.empty()) Serial.println("[i2c]   aucun périphérique");
}

static void addTouch(bf::JsonWriter &j) {
  j.beginObject("tactile");
  char pins[24];
  snprintf(pins, sizeof pins, "SDA %d, SCL %d", BOARD_TOUCH_SDA, BOARD_TOUCH_SCL);
  j.add("bus_i2c", pins);
  j.beginArray("adresses_trouvees");
  for (size_t i = 0; i < touchDiag.found.size(); i++) {
    char a[8];
    snprintf(a, sizeof a, "0x%02x", touchDiag.found[i]);
    j.add(nullptr, a);
  }
  j.endArray();
  if (touchDiag.gt911) {
    j.add("controleur", "GT" + touchDiag.productId);
    char a[8];
    snprintf(a, sizeof a, "0x%02x", touchDiag.gt911Address);
    j.add("adresse", a);
    char fw[8];
    snprintf(fw, sizeof fw, "0x%04x", touchDiag.firmware);
    j.add("firmware", fw);
  } else {
    j.add("controleur", "non identifié");
  }
  j.endObject();
}

// ---------------------------------------------------------------------------
// microSD (SPI)

static void testSd() {
  sdTest = bf::StorageTestResult();
  sdTest.done = true;
  char bus[48];
  snprintf(bus, sizeof bus, "SPI (CS %d, SCK %d, MOSI %d, MISO %d)", BOARD_SD_CS, BOARD_SD_SCK, BOARD_SD_MOSI,
           BOARD_SD_MISO);
  sdTest.bus = bus;
  Serial.println("[sd] montage de la microSD...");
  if (!SD.begin(BOARD_SD_CS, sdSpi, 20000000)) {
    sdTest.error = "carte absente, illisible ou brochage différent";
    Serial.println("[sd] aucune carte lisible");
    return;
  }
  sdTest.mounted = true;
  sdTest.cardType = bf::cardTypeText(SD.cardType());
  sdTest.cardSize = SD.cardSize();
  sdTest.totalBytes = SD.totalBytes();
  sdTest.usedBytes = SD.usedBytes();
  bf::runReadWriteTest(SD, sdTest, 1024 * 1024);
  Serial.printf("[sd] %s, %s, test %s\n", sdTest.cardType.c_str(), bf::humanBytes(sdTest.cardSize).c_str(),
                sdTest.rwOk ? "OK" : sdTest.error.c_str());
}

// ---------------------------------------------------------------------------
// Diagnostic

static String buildDiag() {
  bf::JsonWriter j;
  j.beginObject();
  bf::addSystemInfo(j);
  bf::addPsramTest(j, psramTest);
  addTouch(j);
  bf::addStorage(j, "microsd", sdTest);
  display::addStatus(j);
  camclient::addStatus(j);
  bf::addTime(j);
  bf::addOtaStatus(j);
  j.beginObject("sorties");
  j.add("etat", "non pilotées (carte fille à identifier avant tout usage)");
  j.endObject();
  wifi.addStatus(j);
  j.endObject();
  return j.str();
}

static void printDiag() {
  Serial.println("===== Diagnostic BigFarm Central =====");
  bf::printJsonPretty(Serial, buildDiag());
  Serial.println("======================================");
}

// ---------------------------------------------------------------------------
// Web et console

static const char kCameraFormHtml[] PROGMEM = R"HTML(
<section><h2>Caméra BigFarm</h2>
<p>La centrale cherche la caméra automatiquement sur le réseau. Pour fixer son adresse :</p>
<form method="post" action="/camera"><label for="hote">Adresse IP de la caméra (vide = automatique)</label>
<input id="hote" name="hote" placeholder="192.168.1.50" pattern="[0-9.]*"> <button type="submit">Enregistrer</button></form>
</section>
)HTML";

static void handleCameraHost() {
  String host = server.arg("hote");
  host.trim();
  IPAddress ip;
  if (host.length() && !ip.fromString(host)) {
    server.send(400, "text/plain; charset=utf-8", "Adresse IP invalide");
    return;
  }
  camclient::setManualHost(host);
  server.sendHeader("Location", "/diag", true);
  server.send(303, "text/plain", "");
}

static void setupWeb() {
  bf::addNavLink("/", "Accueil");
  bf::addNavLink("/diag", "Diagnostic");
  server.on("/diag", HTTP_GET, []() { bf::sendDiagPage(server, kCameraFormHtml); });
  webapp::begin(server);
  server.on("/camera", HTTP_POST, handleCameraHost);
  server.on("/api/diag", HTTP_GET, []() {
    server.sendHeader("Cache-Control", "no-store");
    server.send(200, "application/json", buildDiag());
  });
  server.begin();
  Serial.println("[web] serveur démarré sur le port 80");
}

static void setupConsole() {
  console.add("info", "affiche le diagnostic complet", [](const String &) { printDiag(); });
  console.add("wifi", "wifi <réseau> [mot de passe] (guillemets si espaces)", [](const String &args) {
    String ssid, pass;
    bf::SerialConsole::splitFirst(args, ssid, pass);
    if (ssid.length() == 0) {
      Serial.println("Usage : wifi <réseau> [mot de passe]");
      return;
    }
    wifi.saveCredentials(ssid, pass);
  });
  console.add("motdepasse", "motdepasse <nouveau> : mot de passe BigFarm, commun à tous les modules (sans argument : état)",
              [](const String &args) {
                String a = args;
                a.trim();
                if (a.length() == 0) {
                  Serial.println(bf::auth::hasPassword() ? "Mot de passe BigFarm : défini" : "Mot de passe BigFarm : aucun");
                  return;
                }
                if (!bf::auth::set(a)) {
                  Serial.printf("Mot de passe invalide : %u à %u caractères, sans accents ni espaces au bord\n",
                                bf::auth::kMinLength, bf::auth::kMaxLength);
                  return;
                }
                Serial.println("Mot de passe enregistré ; redémarrage pour l'appliquer.");
              });
  console.add("oublier", "oublie le réseau Wi-Fi et redémarre", [](const String &) { wifi.forget(); });
  console.add("i2c", "relance le scan du bus du tactile", [](const String &) { scanTouchBus(); });
  console.add("sd", "relance le test de la microSD", [](const String &) {
    SD.end();
    testSd();
  });
  console.add("luminosite", "luminosite <5-100> : luminosité de l'écran en %", [](const String &args) {
    const long v = args.toInt();
    if (v < 5 || v > 100) {
      Serial.println("Usage : luminosite <5-100>");
      return;
    }
    display::setBrightness(static_cast<uint8_t>(v));
  });
  console.add("retro", "retro <0-255> | retro min <0-255> | retro freq <Hz> : calibrage du rétroéclairage",
              [](const String &args) {
                String a, b;
                bf::SerialConsole::splitFirst(args, a, b);
                if (a == "min" && b.length()) {
                  display::setBacklightMin(static_cast<uint8_t>(constrain(b.toInt(), 0, 254)));
                } else if (a == "freq" && b.length()) {
                  if (!display::setBacklightFrequency(b.toInt())) Serial.println("Fréquence : 100 à 40000 Hz");
                } else if (a.length()) {
                  display::setBacklightRaw(static_cast<uint8_t>(constrain(a.toInt(), 0, 255)));
                  Serial.println("Valeur temporaire (non enregistrée).");
                }
                Serial.printf("Rétroéclairage : seuil %u (= 0 %%), fréquence %lu Hz, luminosité %u %%\n",
                              display::backlightMin(), static_cast<unsigned long>(display::backlightFrequency()),
                              display::brightness());
              });
  console.add("nom", "nom <nom> : nom sur le réseau (<nom>.local), vide = par défaut", [](const String &args) {
    if (!wifi.rename(args)) Serial.println("Nom invalide : minuscules, chiffres et tirets, 32 caractères au plus");
  });
  console.add("rotation", "rotation <0|90|180|270> : orientation de l'écran", [](const String &args) {
    if (!display::setRotation(static_cast<uint16_t>(args.toInt()))) Serial.println("Usage : rotation <0|90|180|270>");
  });
  console.add("camera", "camera <ip> : fixe l'adresse de la caméra ; camera auto : découverte automatique",
              [](const String &args) {
                String a = args;
                a.trim();
                IPAddress ip;
                if (a == "auto" || a.length() == 0) {
                  camclient::setManualHost("");
                  Serial.println("Caméra : découverte automatique");
                } else if (ip.fromString(a)) {
                  camclient::setManualHost(a);
                  Serial.printf("Caméra : adresse fixée à %s\n", a.c_str());
                } else {
                  Serial.println("Usage : camera <ip> | camera auto");
                }
              });
  console.add("page", "page <0-5> : affiche une page de l'écran", [](const String &args) {
    ui::showPage(static_cast<ui::Page>(args.toInt()));
  });
  console.add("maj-site", "maj-site [installer] : dernière version publiée sur le site, ou l'installer", [](const String &args) {
    if (args == "installer") {
      bf::otaSiteInstall();
      Serial.println("Mise à jour demandée : téléchargement dans un instant.");
    } else if (bf::otaSiteCheck()) {
      Serial.printf("Version publiée : %s%s\n", bf::otaSiteLatest().c_str(), bf::otaSiteNewer() ? " (plus récente : « maj-site installer »)" : " (déjà installée)");
    } else {
      Serial.println("Site illisible pour l'instant (Wi-Fi ?)");
    }
  });
  console.add("redemarrer", "redémarre la centrale", [](const String &) { ESP.restart(); });
}

// ---------------------------------------------------------------------------
// Liens entre l'interface et le reste (Wi-Fi, nom, mises à jour)

static void saveWifi(const String &ssid, const String &pass) { wifi.saveCredentials(ssid, pass); }
static bool renameModule(const char *name) { return wifi.rename(String(name)); }
static bool setBigFarmPassword(const char *pass) {
  const String p(pass);
  return p.length() > 0 && bf::auth::set(p);  // otaLoop redémarre pour l'appliquer
}
static bool hasBigFarmPassword() { return bf::auth::hasPassword(); }
static int themeCount() { return static_cast<int>(bf::theme::kThemeCount); }
static const char *themeName(int i) { return bf::theme::kThemes[i].name; }
static int themeCurrent() { return static_cast<int>(&bf::theme::current() - bf::theme::kThemes); }
static void setTheme(int i) { bf::theme::set(bf::theme::kThemes[i].id); }

static void otaStart() {
  camclient::setWanted(false);
  if (display::ready()) ui::showOverlay("Mise à jour", "Réception du nouveau firmware…\nNe pas couper l'alimentation.", 0);
}

static void otaProgress(uint8_t percent) {
  if (!display::ready()) return;
  char buf[64];
  snprintf(buf, sizeof buf, "Réception du nouveau firmware… %u %%\nNe pas couper l'alimentation.", percent);
  ui::showOverlay("Mise à jour", buf, percent);
}

static void otaEnd(bool ok, const char *message) {
  if (!display::ready()) return;
  if (ok) {
    ui::showOverlay("Mise à jour", "Terminée. Redémarrage…", 100);
  } else {
    ui::hideOverlay();
    ui::showMessage("Mise à jour", message);
  }
}

// ---------------------------------------------------------------------------

void setup() {
  Serial.begin(115200);
  delay(300);
  bf::setModule("central", "BigFarm Central", BF_FW_VERSION);
  Serial.printf("\n\nBigFarm Central %s — %s\n", BF_FW_VERSION, bf::moduleId().c_str());
  Serial.printf("[mem] Flash détectée %s (configurée %s), PSRAM %s\n",
                bf::humanBytes(bf::detectedFlashSize()).c_str(), bf::humanBytes(ESP.getFlashChipSize()).c_str(),
                psramFound() ? bf::humanBytes(ESP.getPsramSize()).c_str() : "absente");

  Wire.begin(BOARD_TOUCH_SDA, BOARD_TOUCH_SCL, BOARD_TOUCH_I2C_FREQ);
  scanTouchBus();

  // L'écran avant la microSD : ils partagent SCK (48) et MOSI (47).
  const bool screen = display::begin();
  if (screen) ui::showSplash("Démarrage…");

  psramTest = bf::runPsramTest(2 * 1024 * 1024);
  Serial.printf("[psram] test : %s\n", psramTest.ok ? "OK" : psramTest.error.c_str());

  sdSpi.begin(BOARD_SD_SCK, BOARD_SD_MISO, BOARD_SD_MOSI, BOARD_SD_CS);
  testSd();

  if (screen) ui::showSplash("Connexion au Wi-Fi…");
  wifi.begin(server, bf::moduleId());
  bf::timeBegin();
  camclient::begin();
  bf::OtaHooks hooks;
  hooks.onStart = otaStart;
  hooks.onProgress = otaProgress;
  hooks.onEnd = otaEnd;
  bf::otaBegin(server, hooks);
  setupWeb();
  setupConsole();
  if (screen) {
    ui::Actions actions;
    actions.openWifiPanel = wifipanel::open;
    actions.rename = renameModule;
    actions.setPassword = setBigFarmPassword;
    actions.hasPassword = hasBigFarmPassword;
    actions.themeCount = themeCount;
    actions.themeName = themeName;
    actions.themeCurrent = themeCurrent;
    actions.setTheme = setTheme;
    ui::setActions(actions);
    wifipanel::setSaveHandler(saveWifi);
    ui::begin();
  }

  printDiag();
  Serial.println("Tapez « aide » pour la liste des commandes.");
}

// Changement de thème (écran ou page web) : redémarrage pour repeindre l'écran ;
// au retour, la centrale impose le nouveau thème à la caméra.
static void checkThemeChange() {
  static uint32_t seen = 0;
  static uint32_t restartAt = 0;
  if (bf::theme::revision() != seen) {
    seen = bf::theme::revision();
    if (display::ready()) ui::showOverlay("Apparence", "Nouveau thème : redémarrage…", -1);
    restartAt = millis() + 1500;
  }
  if (restartAt != 0 && static_cast<int32_t>(millis() - restartAt) >= 0) ESP.restart();
}

void loop() {
  checkThemeChange();
  server.handleClient();
  wifi.loop();
  bf::otaLoop();
  console.loop(Serial);
  if (display::ready()) camview::loop();
  display::loop();

  static uint32_t lastTick = 0;
  if (display::ready() && millis() - lastTick >= 1000) {
    lastTick = millis();
    ui::tick();
  }
  delay(1);
}
