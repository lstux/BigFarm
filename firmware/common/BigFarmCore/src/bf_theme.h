#pragma once

#include <Arduino.h>
#include <WebServer.h>

#include "bf_theme_data.h"

namespace bf {
namespace theme {

// Thème d'interface (couleurs et motif) : pages web du module et, sur la centrale, l'écran.
// Enregistré en NVS. La centrale impose le sien aux modules qu'elle pilote (POST /api/theme).
void load();
const Data &current();
// false si l'identifiant est inconnu.
bool set(const String &id);
// Incrémenté à chaque changement (la centrale redémarre pour repeindre l'écran).
uint32_t revision();

// Variables CSS du thème (clair, et sombre selon le réglage de l'appareil).
String css();
// Couleur sombre du thème courant (écran de la centrale), 0xRRGGBB.
uint32_t screen(Color c);

// GET /api/theme (thème courant et liste), POST /api/theme (theme=<id>, JSON),
// POST /theme (formulaire de la page /wifi, retour sur /wifi).
void registerRoutes(WebServer &server);
// Section « Apparence » de la page /wifi.
String settingsSection();

}  // namespace theme
}  // namespace bf
