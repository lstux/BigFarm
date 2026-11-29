# Réseau et mises à jour

Valable pour la caméra et la centrale.

## Premier réglage du Wi-Fi

1. Sans réseau enregistré, le module ouvre un point d'accès **`BigFarm-cam-xxxxxx`** ou **`BigFarm-central-xxxxxx`**, mot de passe **`bigfarm-setup`**.
2. S'y connecter : la page de configuration s'ouvre toute seule (sinon aller sur `http://192.168.4.1/wifi`). La liste des réseaux détectés s'affiche : toucher le sien, saisir le mot de passe.
3. Ou depuis le moniteur série : `wifi "Nom du réseau" motdepasse`.
4. Une fois connecté, le module est joignable sur `http://<nom>.local/` (ou son adresse IP, affichée sur le port série).

![Liste des réseaux sur la centrale](captures/central-wifi-liste.png)

**Depuis l'écran de la centrale** : Réglages → « Changer de réseau », choix dans la liste, mot de passe au clavier virtuel AZERTY, puis la centrale redémarre et se connecte.

## Nom sur le réseau

Chaque module est joignable sur `http://<nom>.local/`. Par défaut c'est son identifiant (`bf-cam-9581b0`). Pour le changer : page `/wifi` (section « Nom sur le réseau »), commande série `nom <nom>`, ou écran de la centrale (Réglages → Renommer). Une seule carte à la fois par nom sur le réseau.

## Mises à jour sans fil (OTA)

- **Depuis PlatformIO** : `pio run -d firmware/cam -e esp32cam-ota -t upload --upload-port <nom>.local` (centrale : `-e guition-4848s040-ota`). Mot de passe `bigfarm-setup`, déjà configuré dans `platformio.ini`.
- **Depuis le navigateur** : page `/maj` du module, envoyer le fichier `firmware.bin` (dans `.pio/build/<environnement>/`).

La centrale affiche la progression à l'écran et coupe le flux de la caméra pendant la mise à jour.

## Si ça ne marche pas

- Pas d'adresse visible après un redémarrage : ouvrir `http://<nom>.local`, ou lire l'adresse sur le port série (`info`), ou regarder la liste des appareils de la box.
- Oublier le réseau : commande `oublier` ou bouton sur la page `/wifi`. Le module ouvre à nouveau son point d'accès.
