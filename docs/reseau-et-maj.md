# Réseau et mises à jour

Valable pour la caméra et la centrale.

## Premier réglage du Wi-Fi

1. Sans réseau enregistré, le module ouvre un point d'accès **`BigFarm-cam-xxxxxx`** ou **`BigFarm-central-xxxxxx`**, mot de passe **`bigfarm-setup`**.
2. S'y connecter : la page de configuration s'ouvre toute seule (sinon aller sur `http://192.168.4.1/wifi`). La liste des réseaux détectés s'affiche : toucher le sien, saisir le mot de passe du Wi-Fi, puis définir le **mot de passe BigFarm** (voir plus bas).
3. Ou depuis le moniteur série : `wifi "Nom du réseau" motdepasse`.
4. Une fois connecté, le module est joignable sur `http://<nom>.local/` (ou son adresse IP, affichée sur le port série).

![Liste des réseaux sur la centrale](captures/central-wifi-liste.png)

**Depuis l'écran de la centrale** : Réglages → « Changer de réseau », choix dans la liste, mot de passe au clavier virtuel AZERTY, puis la centrale redémarre et se connecte.

## Mot de passe BigFarm

Un seul mot de passe, **le même sur tous les modules**. Il protège tout : pages web, flux vidéo, API, mises à jour. Le navigateur le demande une fois (identifiant : `bigfarm`). La centrale s'en sert pour piloter les autres modules.

- **Le définir** : dans le portail, en même temps que le Wi-Fi (obligatoire pour une nouvelle configuration). Sur un module déjà configuré : page `/wifi`, section « Mot de passe BigFarm ». Sur la centrale : écran Réglages → « Mot de passe BigFarm ». Le module redémarre pour l'appliquer.
- **En série** : `motdepasse <nouveau>` (sans argument : défini ou non). C'est aussi le moyen de le changer **en cas d'oubli** : il faut un accès physique au module.
- Tant qu'aucun mot de passe n'est défini, le module reste ouvert et ses pages invitent à en définir un.
- `oublier` efface le Wi-Fi mais garde le mot de passe.
- Limite : sur le réseau local, la connexion n'est pas chiffrée (HTTP). Le mot de passe évite les manipulations par erreur et les curieux, pas une écoute du Wi-Fi.
- Le point d'accès de première configuration garde le mot de passe `bigfarm-setup`.

## Nom sur le réseau

Chaque module est joignable sur `http://<nom>.local/`. Par défaut c'est son identifiant (`bf-cam-9581b0`). Pour le changer : page `/wifi` (section « Nom sur le réseau »), commande série `nom <nom>`, ou écran de la centrale (Réglages → Renommer). Une seule carte à la fois par nom sur le réseau.

## Mises à jour sans fil (OTA)

- **Depuis PlatformIO** : `pio run -d firmware/cam -e esp32cam-ota -t upload --upload-port <nom>.local` (centrale : `-e guition-4848s040-ota`). Mot de passe : celui du module, dans la variable d'environnement `BF_MOT_DE_PASSE` (`export BF_MOT_DE_PASSE=…`, ou `bigfarm-setup` pour un module sans mot de passe).
- **Depuis le navigateur** : page `/maj` du module, envoyer le fichier `firmware.bin` (dans `.pio/build/<environnement>/`).

- **Depuis le site du projet** : page `/maj` du module, section « Depuis le site du projet » : « Vérifier » lit la dernière version compilée par GitHub (celle de la page de flash), « Installer » la fait télécharger par le module lui-même, en HTTPS, sans passer par l'ordinateur. Le module regarde aussi tout seul une fois par jour (90 s après le démarrage, puis toutes les 24 h) et l'indique sur la page. Commande série : `maj-site` (lire) et `maj-site installer`.

La centrale affiche la progression à l'écran et coupe le flux de la caméra pendant la mise à jour.

### Retour automatique à la version précédente

Après une mise à jour (quelle que soit la façon), le nouveau firmware doit retrouver le Wi-Fi en moins de 3 minutes : il est alors gardé (« nouveau firmware validé » sur le port série). Sinon, ou s'il plante avant, le module revient tout seul à la version d'avant. Il faut avoir flashé une fois par USB un firmware qui gère ce retour (caméra 0.6.0, centrale 0.5.0 ou plus) ; les mises à jour d'après en profitent.

### Comment ça marche

- Le site publie pour chaque module `flash/<cam|central>/manifest.json` (version, taille et md5 de `firmware.bin`) et `firmware.bin`, à chaque fusion dans `main`.
- Le module compare la version publiée à la sienne et n'installe qu'une version plus récente ; le md5 est vérifié avant d'adopter le nouveau firmware.
- Le HTTPS s'appuie sur les certificats racine de Mozilla, embarqués à la compilation (`tools/crt_bundle.py` de BigFarmCore, environ 50 Ko). Le firmware n'est pas signé : le module fait confiance au site GitHub Pages du projet.

## Si ça ne marche pas

- Pas d'adresse visible après un redémarrage : ouvrir `http://<nom>.local`, ou lire l'adresse sur le port série (`info`), ou regarder la liste des appareils de la box.
- Oublier le réseau : commande `oublier` ou bouton sur la page `/wifi`. Le module ouvre à nouveau son point d'accès.
