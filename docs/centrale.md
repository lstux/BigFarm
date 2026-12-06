# Centrale

Carte Guition ESP32-4848S040 : écran tactile 4" 480×480.

## L'interface

Barre d'état (heure, Wi-Fi) et six sections : Accueil, Caméra, Mesures, Commandes, Modules, Réglages. Dans Réglages : état du Wi-Fi, luminosité et rotation de l'écran (enregistrées), informations système, redémarrage. Mesures et Commandes sont encore des maquettes.

![Accueil](captures/central-accueil.png) ![Réglages](captures/central-reglages.png)

Aperçus rendus sur PC avec le même code : [dossier des captures](captures). Pour les régénérer : `tools/ui-sim/build.sh`.

## Interface web : le point d'entrée unique

`http://<centrale>.local/` regroupe tout, sans avoir à connaître l'adresse de la caméra :

- **Caméra** : flux en direct, photo hors timelapse, résolution du flux et des photos.
- **Timelapse** : état (série, nombre d'images, dernière et prochaine capture, place libre, erreur), Nouvelle série / Reprendre / Arrêter, réglages (intervalle, résolution, plage horaire, qualité).
- **Séries** : liste, lecteur image par image, **téléchargement en ZIP**, suppression.
- **Photos** : liste, affichage, téléchargement une par une ou **toutes en ZIP**, suppression.

Comment ça marche : la centrale relaie vers la caméra tout ce qui commence par `/cam/` (même chemin, avec son mot de passe BigFarm) et construit les ZIP au fil de l'eau (`/telecharger?serie=<série>` ou `/telecharger?photos=1`), sans compression : les JPEG le sont déjà. Seul le flux en direct est lu directement sur la caméra (adresse et clé données par la centrale). Ces échanges tournent dans des tâches à part : l'écran reste fluide pendant un téléchargement. Un seul ZIP à la fois ; une série est limitée à 5000 images par la liste de la caméra.

La caméra garde ses propres pages, utiles hors BigFarm ou en dépannage. La configuration initiale (Wi-Fi, mot de passe, nom) se fait sur chaque module.

Le diagnostic de la centrale est sur `/diag` (avec le formulaire d'adresse fixe de la caméra).

## La caméra sur la centrale

La centrale trouve la caméra toute seule (mDNS, service `_bigfarm._tcp`) et affiche son flux sur la page Caméra (toucher l'image pour le plein écran) et en vignette sur l'Accueil. Le flux n'est lu que quand une de ces vues est affichée.

![Page Caméra](captures/central-camera.png)

- Boutons sous l'image : résolution, Photo (hors timelapse, enregistrée sur la microSD de la caméra), **Timelapse**, pause du flux.
- La résolution se change depuis la page Caméra de l'écran. Conseil : VGA ou SVGA pour la centrale ; les grandes résolutions passent, mais elles sont réduites au décodage et la cadence baisse.
- Si la découverte échoue, fixer l'adresse : commande série `camera 192.168.1.50` (`camera auto` pour revenir à la découverte), ou formulaire de la page `/diag` de la centrale.

## Timelapse depuis la centrale

Page Caméra → **Timelapse** : état de la caméra (en marche ou non, série, nombre d'images, dernière image, prochaine, place libre sur la carte, dernière erreur), boutons **Nouvelle série**, **Reprendre** et **Arrêter**, et réglages : intervalle (10 s à 24 h), résolution du timelapse (le flux n'est pas modifié), plage horaire (ou toute la journée). « Enregistrer les réglages » les envoie à la caméra.

La centrale lit l'état du timelapse toutes les 30 s (toutes les 3 s quand ce panneau est ouvert) ; l'Accueil affiche le nombre d'images quand un timelapse tourne. La caméra reste autonome : le timelapse continue sans la centrale.

![Timelapse sur la centrale](captures/central-timelapse.png)

## Apparence (thèmes)

Six thèmes : **Sobre**, **Tropical**, **Champêtre**, **Potager**, **Désert**, **Jardin japonais**. Chacun a ses couleurs (version claire et sombre pour les pages web, sombre pour l'écran) et un motif dans l'en-tête des pages.

- Choix : écran Réglages → Apparence, ou page Réglages (`/wifi`) → Apparence. La centrale redémarre pour repeindre l'écran.
- La centrale **impose son thème** aux modules qu'elle pilote (au démarrage et quand elle retrouve la caméra). Une caméra seule garde le sien, réglable sur sa page Réglages.

![Thèmes sur l'écran](captures/themes-ecran.png)

## Luminosité de l'écran

Le curseur va de 5 à 100 %, réparti entre un seuil (en dessous, l'écran est noir) et le maximum. Calibrage par la console série :

- `retro 120` : essaie un rapport cyclique brut (0-255), sans l'enregistrer ;
- `retro min 120` : enregistre le seuil qui correspondra à 0 % ;
- `retro freq 1000` : change la fréquence PWM (100 à 40000 Hz).

## Console série

Taper `aide`. Commandes : `info`, `wifi`, `nom`, `motdepasse`, `oublier`, `i2c`, `sd`, `luminosite <5-100>`, `retro`, `rotation <0|90|180|270>`, `camera <ip>|auto`, `page <0-5>`, `redemarrer`.

La page `/diag` de la centrale affiche le diagnostic (`/api/diag` en JSON).
