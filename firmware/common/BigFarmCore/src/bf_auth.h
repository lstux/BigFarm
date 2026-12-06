#pragma once

#include <Arduino.h>
#include <WebServer.h>

namespace bf {

// Mot de passe BigFarm, commun à tous les modules.
// - Défini avec le Wi-Fi (portail /wifi), modifiable ensuite (page /wifi, console « motdepasse »,
//   écran de la centrale). Enregistré en NVS, gardé par les mises à jour et par « oublier ».
// - Une fois défini, il protège tout le serveur web (authentification HTTP « Basic », identifiant
//   libre, « bigfarm » conseillé), le flux MJPEG, et sert de mot de passe aux mises à jour espota.
// - Sans mot de passe défini, tout reste ouvert et les pages invitent à en définir un.
// - La centrale utilise le sien pour interroger les autres modules : il doit être le même partout.
namespace auth {

static const uint8_t kMinLength = 8;
static const uint8_t kMaxLength = 63;
// Mot de passe des mises à jour espota tant qu'aucun mot de passe n'est défini.
static const char kDefaultOtaPassword[] = "bigfarm-setup";

void load();
bool hasPassword();
const String &password();
// Longueur et caractères (ASCII imprimable) valides.
bool valid(const String &pass);
// Enregistre le mot de passe (vide : le retire). false si invalide.
bool set(const String &pass);
// Incrémenté à chaque changement. Le module redémarre ensuite (otaLoop) pour l'appliquer à espota.
uint32_t revision();

// Protège toutes les routes de `server`. À appeler AVANT toute autre server.on() :
// le contrôle est le premier gestionnaire de la chaîne. Une adresse inconnue n'est pas
// protégée (portail captif, 404).
void protect(WebServer &server);
// Vrai si la requête en cours porte le bon mot de passe (ou si aucun n'est défini).
bool authorized(WebServer &server);
// Vérifie une valeur d'en-tête « Authorization: Basic … » (serveurs maison, ex. flux).
bool checkHeader(const String &authorization);

// Clé du flux pour les navigateurs (l'image du flux ne peut pas demander le mot de passe) :
// tirée au hasard à chaque démarrage, donnée seulement aux pages authentifiées.
const String &streamKey();

// Valeur d'en-tête « Basic … » pour interroger un autre module (vide si aucun mot de passe).
String clientHeader();

}  // namespace auth
}  // namespace bf
