#pragma once

#include <Arduino.h>
#include <WebServer.h>

#include "bf_json.h"

namespace bf {

// Mises à jour sans fil (OTA), trois façons :
// - depuis PlatformIO : environnement « -ota » (protocole espota, port 3232) ;
// - depuis le navigateur : page /maj, envoi du fichier firmware.bin ;
// - depuis le site du projet (GitHub Pages) : le module lit flash/<BF_UPDATE_DIR>/manifest.json et
//   télécharge lui-même le dernier firmware compilé (bouton de la page /maj, commande série).
// Après une mise à jour, le nouveau firmware doit retrouver le Wi-Fi en moins de 3 minutes ;
// sinon, ou s'il plante avant, la puce revient au firmware précédent.
// Mot de passe espota : le mot de passe BigFarm (voir bf_auth.h), « bigfarm-setup » tant qu'aucun n'est défini.
struct OtaHooks {
  void (*onStart)() = nullptr;                 // début de la mise à jour
  void (*onProgress)(uint8_t percent) = nullptr;
  void (*onEnd)(bool ok, const char *message) = nullptr;
};

// À appeler après WifiSetup::begin() (le mDNS doit être démarré).
void otaBegin(WebServer &server, const OtaHooks &hooks);
// À appeler dans loop().
void otaLoop();
// Vrai pendant une mise à jour (les modules peuvent suspendre leurs tâches lourdes).
bool otaInProgress();
// Mise à jour depuis le site : lire la dernière version publiée (vrai si lue), installer au prochain otaLoop().
bool otaSiteCheck();
void otaSiteInstall();
// Dernière version publiée (vide si jamais lue) et si elle est plus récente que celle qui tourne.
String otaSiteLatest();
bool otaSiteNewer();
void addOtaStatus(JsonWriter &json);

}  // namespace bf
