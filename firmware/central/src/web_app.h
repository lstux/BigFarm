#pragma once

#include <WebServer.h>

// Interface web de la centrale : point d'entrée unique de BigFarm.
//
// - « / » : page de la centrale (caméra en direct, photo, timelapse, séries, photos).
// - « /cam/… » : relais vers la caméra découverte (même chemin, mêmes paramètres), avec le mot de
//   passe BigFarm de la centrale. Le navigateur n'a besoin que de l'adresse de la centrale.
// - « /telecharger?serie=… » ou « /telecharger?photos=1 » : archive ZIP (sans compression) construite
//   au fil de l'eau à partir des images de la caméra.
//
// Les échanges avec la caméra se font dans des tâches à part : l'écran et le serveur web de la
// centrale ne sont jamais bloqués par une caméra lente ou un long téléchargement.
namespace webapp {

// À appeler après WifiSetup::begin() (le contrôle du mot de passe doit être installé avant).
void begin(WebServer &server);

}  // namespace webapp
