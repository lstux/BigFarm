# Module caméra

ESP32-CAM HW-297. Une fois connectée au Wi-Fi, elle est joignable sur `http://<nom>.local/` (voir [Réseau et mises à jour](reseau-et-maj.md)). Toutes ses pages, son API et son flux demandent le mot de passe BigFarm une fois qu'il est défini.

## Page Caméra (`/`)

Flux en direct, photo et réglages : résolution, qualité, luminosité, contraste, saturation, miroirs, automatismes, LED blanche, limite d'images par seconde. Les réglages sont enregistrés dans le module et réappliqués au démarrage.

Mesures relevées : SVGA 800×600 à plus de 15 images/s ; UXGA 1600×1200 à environ 2-3 images/s.

## Flux et photos

- `http://<module>:81/stream` : flux MJPEG brut, jusqu'à 3 clients simultanés (par exemple la centrale et un navigateur).
- `/capture` : une photo JPEG.
- `/photos` : photos enregistrées sur la microSD (dossier `/photos`), avec téléchargement et suppression. Bouton « Enregistrer sur la carte » sur la page Caméra, commande série `photo`.
- Les photos sont nommées `AAAAMMJJ-HHMMSS.jpg` dès que l'heure est obtenue par NTP (fuseau Europe/Paris), `sansdate-00001.jpg` sinon.

## Timelapse (`/timelapse`)

Une image toutes les N secondes (10 s à 24 h) dans `/timelapse/<série>/` sur la microSD, avec sa propre résolution, qualité et LED (le flux en direct n'est pas modifié). Plage horaire facultative, y compris sur la nuit.

- Reprise automatique après une coupure ; arrêt si la carte est presque pleine.
- Liste des séries, lecteur dans le navigateur (2 à 15 images/s), téléchargement image par image, suppression d'une série.

## Pour les développeurs

- `/api/camera` : réglages en JSON (GET) ; modification par POST (champs : `resolution`, `qualite`, `luminosite`, `contraste`, `saturation`, `led`, `ips_max`, `miroir_vertical`, `miroir_horizontal`, `balance_blancs_auto`, `exposition_auto`, `gain_auto`).
- `/api/photo` (POST) prend une photo et l'enregistre ; `/api/photos` liste ; `/photo?nom=…` envoie un fichier.
- `/api/info` : identité et adresses du module, utilisées par la centrale. Le module s'annonce en mDNS (service `_bigfarm._tcp`, champ `type=cam`).
- `/diag` : diagnostic lisible ; `/api/diag` : le même en JSON.
- Console série (taper `aide`) : `info`, `wifi`, `nom`, `motdepasse`, `oublier`, `mesure`, `sd`, `photo`, `heure`, `redemarrer`.
