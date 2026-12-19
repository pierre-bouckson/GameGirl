# GameGirl

Une console de jeu portable faite maison, **cadeau de Noël pour mes nièces**. Tout est fait pour l'occasion : le circuit imprimé, le boîtier imprimé en 3D (avec le prénom de chacune gravé sur la façade) et les jeux.

## Jouer

| Commande | Dans le menu | Dans un jeu |
|---|---|---|
| Joystick | choisir un jeu | se déplacer |
| **A** | lancer le jeu | action du jeu (sauter, tourner, accélérer…) |
| **START** | - | revenir au menu à tout moment |

Les jeux : Puissance 4, Rocket, 2048, Snake, Pong, Tetris, Flappy Bird, et un jeu caché.

L'écran **Réglages** permet de changer la luminosité, le volume et le **mode facile**, qui simplifie chaque jeu pour les plus petites. Les réglages et les records restent en mémoire quand la console est éteinte.

Après 5 minutes sans y toucher, la console se met en veille : appuyer sur **A** la rallume. Elle se recharge en USB-C.

### Débloquer Filou, le jeu caché

> **Attention, spoiler !** Le code est **`2165`**.

1. Dans le menu, ouvrir **Réglages**, descendre sur **CODE PIN** et pousser le joystick sur le côté.
2. Haut / bas change le chiffre, gauche / droite change de position.
3. Valider avec **A** : « FILOU EST DEBLOQUE ! » s'affiche et *Filou le renard* apparaît dans le menu.

Retaper le même code cache Filou de nouveau. Le code se change dans `firmware/Game/reglages/secret.h` (`SECRET_PIN`).

## Comment ça marche

- **Processeur** : un STM32F429 (ARM Cortex-M4 à 128 MHz), programmé en C, sans système d'exploitation.
- **Écran** : 2,4 pouces, 240 × 320 pixels. Le jeu dessine une image dans une mémoire externe (SDRAM) pendant que le processeur envoie la précédente à l'écran tout seul, puis les deux sont échangées : l'image ne scintille pas.
- **Commandes** : un joystick analogique, les boutons A, B, START et SELECT, et un buzzer pour les sons.
- **Alimentation** : une batterie lithium rechargeable en USB-C. La console prévient quand la batterie est faible et s'éteint avant de l'abîmer.
- **Sauvegardes** : réglages, records et progression sont dans une zone réservée de la mémoire flash, conservée quand on met les jeux à jour.

| Dossier | Contenu |
|---|---|
| `firmware/` | le code : `Engine/` (écran, son, batterie, sauvegardes…) et `Game/` (un dossier par jeu) |
| `PCB/` | le circuit imprimé (KiCad) |
| `boitier/` | le boîtier à imprimer en 3D et son [guide de montage](boitier/README.md) |

## Installer le programme

Il faut `arm-none-eabi-gcc`, `make`, OpenOCD et une sonde ST-LINK branchée sur le connecteur SWD (J3). La console doit être allumée et réveillée.

```sh
cd firmware
make          # compile
make flash    # envoie le programme dans la console
```

## Remettre la mémoire à zéro

À faire par exemple avant d'offrir la console. Cette commande efface **définitivement** tous les records, les réglages et la progression de Filou, et le cache de nouveau. Les jeux restent installés.

```sh
openocd -f board/stm32f429disc1.cfg -c "init; reset halt; flash erase_sector 0 11 11; reset run; exit"
```

Si d'anciens records réapparaissent, la console a connu une vieille version du programme, qui les rangeait ailleurs (puces de 2 Mo seulement). Relancer alors la commande en ajoutant `flash erase_sector 0 17 23;` avant `reset run`.
