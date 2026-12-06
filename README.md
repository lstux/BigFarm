# BigFarm

Système modulaire pour surveiller ses plantes vertes : une caméra, des mesures et, plus tard, quelques commandes. Chaque module est une carte ESP32 qui garde ses fonctions essentielles même sans réseau.

![Écran d'accueil de la centrale (rendu du simulateur)](docs/captures/central-accueil.png)

## Les modules

- **BigFarm Central** : carte Guition ESP32-4848S040 (ESP32-S3, écran tactile 4" 480×480). Interface principale (écran et web), coordination des modules, affichage de la caméra.
- **BigFarm Cam** : ESP32-CAM HW-297. Flux en direct, photos, timelapse sur microSD. Réutilisable hors BigFarm.
- **Modules capteurs et actionneurs** : à venir, via Wi-Fi/MQTT.

## Où en est-on

| Fait (à valider sur le matériel) | À venir |
|---|---|
| Caméra : flux MJPEG, réglages enregistrés, photos et galerie sur microSD, timelapse | Galerie des séries sur l'écran de la centrale |
| Centrale : écran tactile, navigation, clavier AZERTY, Wi-Fi depuis l'écran, vue de la caméra | Module de mesure (BME280 / AHT20) et page Mesures |
| Nom `.local` personnalisable, mises à jour sans fil (OTA), luminosité réglable | Commandes et actionneurs |
| Page d'installation dans le navigateur, guide de test | Lecture du niveau de batterie |
| Mot de passe commun, pilotage de la caméra par la centrale (écran et web), téléchargements ZIP | Copie des séries sur la carte de la centrale |

Le cadrage (v0.2) et le suivi des jalons sont dans le Notebook du projet. Les choix techniques sont dans [Décisions](docs/decisions.md).

## Par où commencer

| Je veux… | Page |
|---|---|
| Mettre le firmware sur une carte | [Installer](docs/installer.md) |
| Tout piloter depuis un navigateur (caméra, timelapse, téléchargements) | `http://<centrale>.local/` · [Centrale](docs/centrale.md) |
| Définir le mot de passe commun des modules | [Réseau et mises à jour](docs/reseau-et-maj.md#mot-de-passe-bigfarm) |
| Tester ce qui a été fait et noter mes retours | [Guide de test](docs/guide-test.html) |
| Monter la base de l'ESP32-CAM sur plaque | [Construire](docs/construire.md) |
| Utiliser la caméra (flux, photos, timelapse) | [Caméra](docs/camera.md) |
| Utiliser la centrale (écran, caméra, luminosité) | [Centrale](docs/centrale.md) |
| Régler le Wi-Fi, le nom `.local`, les mises à jour sans fil | [Réseau et mises à jour](docs/reseau-et-maj.md) |
| Connaître le matériel vérifié | [Matériel](docs/materiel.md) |

## Organisation du dépôt

```
firmware/
  cam/        BigFarm Cam (ESP32-CAM)            projet PlatformIO
  central/    BigFarm Central (Guition ESP32-S3) projet PlatformIO
  common/     BigFarmCore : code partagé (identité, diagnostic, Wi-Fi, console, pages web)
tools/
  ui-sim/     simulateur PC de l'interface de la centrale (rend les pages en PNG)
  site/       génération du site web à partir de ce README et de docs/
docs/         pages du site (Markdown), images, guide de test, page d'installation
site.json     titre, dépôt et menu du site
```

Le premier brouillon (squelette + scan I2C) est conservé dans la branche `archive/first-draft`.

## Thèmes

Les couleurs et motifs des thèmes sont définis une seule fois dans `themes/` (`themes.json` et un SVG par thème) et servent aux modules (pages web, écran de la centrale) comme au site. Pour en ajouter un : une entrée dans `themes.json`, un motif `themes/motifs/<id>.svg`, puis `python3 tools/themes/gen.py`, qui vérifie les contrastes et régénère le code des modules.

## Ce site

Le site GitHub Pages est généré à chaque changement sur `main` : ce README devient l'accueil, chaque fichier de `docs/` une page. Pour le régénérer en local : `pip install markdown`, puis `python3 tools/site/build.py`. Pour réutiliser le format dans un autre dépôt : copier `tools/site/` et `site.json`, puis adapter le menu.

## Sécurité

Les sorties de la carte fille de la centrale (L1/L2/L3, secteur) **ne sont pas pilotées** par le code actuel. Aucune charge ne doit y être raccordée avant l'identification électrique de la carte (voir [Matériel](docs/materiel.md)).
