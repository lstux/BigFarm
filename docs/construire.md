# Construire la base ESP32-CAM

Plaque à pastilles de 14 × 20 qui porte l'ESP32-CAM, un module de charge et de boost 5 V pour accu, les boutons BOOT et RESET et des connecteurs UART et I2C.

> Ce plan est dessiné de mémoire pour le brochage AI Thinker : **comparer avec la carte réelle avant de souder**.

![Plaque, vue de dessus](images/plaque-dessus.png)

![Plaque, vue de dessous (fils côté cuivre)](images/plaque-dessous.png)

Le plan s'ouvre dans ProtoBoardDesigner : menu ☰ → **Importer**, fichier [base-esp32cam.json](materiel/base-esp32cam.json). Les composants « ESP32-CAM (AI Thinker / HW-297) » et « Chargeur + boost 5 V MH-CD42 (IP5306) » arrivent dans **Mes composants**. Les 13 réseaux ont été vérifiés dans l'app, sans alerte. 23 fils, dont 18 isolés (ceux qui croisent un autre fil). Couleurs : noir GND, rouge 5 V, orange 3V3, violet accu et IO33, bleu SDA, jaune SCL, vert UART, blanc IO0 et EN.

## Matériel

- 2 barrettes femelles 1×8 pour l'ESP32-CAM (amovible)
- MH-CD42 monté **debout** sur 6 picots, LED et bouton KEY tournés vers le bord du haut
- 2 boutons poussoirs 6 mm : BOOT (IO0 → GND) et RESET (EN → GND)
- 1 interrupteur à glissière 3 pattes, levier vers le bord gauche : coupe le 5 V entre le MH-CD42 et la caméra
- Barrettes mâles : I2C 1×4 (3V3, GND, SCL, SDA) ; UART 1×4 (GND, TX, RX, 5V) ; accu 1×2 (BAT+, BAT−) ; charge 5 V 1×2 (5V IN, GND) ; 2 picots seuls : EN et IO33
- 2 résistances de 100 kΩ (pont diviseur accu → IO33)

## Avant de souder

1. **Brochage de l'ESP32-CAM**, vue de dessus, caméra en haut. À gauche, de haut en bas : IO4, IO2, IO14, IO15, IO13, IO12, GND, 5V. À droite : GND, U0T, U0R, VCC, GND, IO0, IO16, 3V3. À comparer avec la sérigraphie de la carte.
2. **Ordre des pattes du MH-CD42** une fois debout : VIN côté droit, OUT-5V côté gauche. À vérifier avant de souder.
3. **Fil EN** : un fil fin entre la pastille du bouton reset de l'ESP32-CAM (côté EN, pas côté GND) et le picot EN.
4. **Fil IO33** : dessouder la LED rouge (ou sa résistance), puis un fil fin entre la pastille côté IO33 et le picot IO33.
5. **Tension de flash (IO12)** : libérer IO12 pour un module I2C demande de fixer la tension de flash à 3,3 V (`espefuse.py … set_flash_voltage 3.3V`). **Opération irréversible, à ne faire qu'après décision** : voir les questions en suspens du [guide de test](guide-test.html).

## À l'usage

- **Flasher par l'UART** : interrupteur sur OFF, adaptateur USB-série sur GND / TX / RX / 5V (TX de la carte → RX de l'adaptateur). Maintenir BOOT, appuyer sur RESET, relâcher BOOT.
- **Ne jamais brancher le 5V de l'adaptateur avec l'interrupteur sur ON** : deux sources 5 V se retrouveraient reliées.
- **Pas de résistances de tirage I2C sur la plaque** : les modules (BME280, AHT20…) ont les leurs.
- **Interrupteur sur OFF** : le boost s'éteint seul, l'accu continue de charger par « Charge 5 V ».
- Le module de charge coupe le boost sous environ 50 mA pendant environ 30 s. Un appui bref sur KEY allume, deux éteignent.
