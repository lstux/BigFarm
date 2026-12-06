# Centrale

Carte Guition ESP32-4848S040 : écran tactile 4" 480×480.

## L'interface

Barre d'état (heure, Wi-Fi) et six sections : Accueil, Caméra, Mesures, Commandes, Modules, Réglages. Dans Réglages : état du Wi-Fi, luminosité et rotation de l'écran (enregistrées), informations système, redémarrage. Mesures et Commandes sont encore des maquettes.

![Accueil](captures/central-accueil.png) ![Réglages](captures/central-reglages.png)

Aperçus rendus sur PC avec le même code : [dossier des captures](captures). Pour les régénérer : `tools/ui-sim/build.sh`.

## La caméra sur la centrale

La centrale trouve la caméra toute seule (mDNS, service `_bigfarm._tcp`) et affiche son flux sur la page Caméra (toucher l'image pour le plein écran) et en vignette sur l'Accueil. Le flux n'est lu que quand une de ces vues est affichée.

![Page Caméra](captures/central-camera.png)

- Boutons sous l'image : résolution, Photo (hors timelapse, enregistrée sur la microSD de la caméra), **Timelapse**, pause du flux.
- La résolution se change depuis la page Caméra de l'écran. Conseil : VGA ou SVGA pour la centrale ; les grandes résolutions passent, mais elles sont réduites au décodage et la cadence baisse.
- Si la découverte échoue, fixer l'adresse : commande série `camera 192.168.1.50` (`camera auto` pour revenir à la découverte), ou formulaire sur la page web de la centrale.

## Timelapse depuis la centrale

Page Caméra → **Timelapse** : état de la caméra (en marche ou non, série, nombre d'images, dernière image, prochaine, place libre sur la carte, dernière erreur), boutons **Nouvelle série**, **Reprendre** et **Arrêter**, et réglages : intervalle (10 s à 24 h), résolution du timelapse (le flux n'est pas modifié), plage horaire (ou toute la journée). « Enregistrer les réglages » les envoie à la caméra.

La centrale lit l'état du timelapse toutes les 30 s (toutes les 3 s quand ce panneau est ouvert) ; l'Accueil affiche le nombre d'images quand un timelapse tourne. La caméra reste autonome : le timelapse continue sans la centrale.

![Timelapse sur la centrale](captures/central-timelapse.png)

## Luminosité de l'écran

Le curseur va de 5 à 100 %, réparti entre un seuil (en dessous, l'écran est noir) et le maximum. Calibrage par la console série :

- `retro 120` : essaie un rapport cyclique brut (0-255), sans l'enregistrer ;
- `retro min 120` : enregistre le seuil qui correspondra à 0 % ;
- `retro freq 1000` : change la fréquence PWM (100 à 40000 Hz).

## Console série

Taper `aide`. Commandes : `info`, `wifi`, `nom`, `motdepasse`, `oublier`, `i2c`, `sd`, `luminosite <5-100>`, `retro`, `rotation <0|90|180|270>`, `camera <ip>|auto`, `page <0-5>`, `redemarrer`.

La page web de la centrale (`/`) affiche le diagnostic (`/api/diag` en JSON).
