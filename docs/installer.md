# Installer le firmware

## Depuis le navigateur (le plus simple)

Ouvrir la [page d'installation](flash/index.html) dans Chrome ou Edge sur un ordinateur, choisir **Caméra** ou **Centrale**, puis suivre les étapes. Aucun logiciel à installer. Laisser « Erase device » décochée pour une mise à jour : le Wi-Fi et les réglages sont gardés.

Pour la caméra avec l'adaptateur ESP32-CAM-MB : si la connexion échoue, maintenir le bouton IO0 de l'adaptateur pendant le choix du port. Sur la base sur plaque, sans adaptateur : maintenir BOOT, appuyer sur RESET, relâcher RESET, puis cliquer ; à la fin, relâcher BOOT et appuyer sur RESET (voir [Construire](construire.md)).

## Depuis PlatformIO

Prérequis : [PlatformIO](https://platformio.org/) (CLI ou extension VS Code).

```sh
# Caméra (via l'adaptateur ESP32-CAM-MB)
pio run -d firmware/cam -t upload
pio device monitor -d firmware/cam

# Centrale
pio run -d firmware/central -t upload
pio device monitor -d firmware/central
```

Dans VS Code, ouvrir le dossier `firmware/cam` ou `firmware/central` comme projet PlatformIO. Si le téléversement de la caméra échoue, maintenir IO0 (bouton de l'adaptateur) au début du flash.

## Après le premier flash

1. Ouvrir le moniteur série (115200 bauds) : le diagnostic complet s'affiche au démarrage.
2. Configurer le Wi-Fi : voir [Réseau et mises à jour](reseau-et-maj.md).
3. Les mises à jour suivantes se font sans câble (OTA).

## Compilation automatique

Chaque changement dans `firmware/` est compilé par GitHub Actions (caméra et centrale). Les fichiers de la dernière compilation sur `main` alimentent la page d'installation.
