# Assets de Turbo Kart

Tout ce que le jeu affiche est produit par `kart_gen.c`, un programme C pour
l'ordinateur (pas pour la console). Il ne dépend que de la libc et de libm.

Depuis `firmware/` :

```sh
cc -O3 -ffast-math -march=native -o /tmp/kart_gen Game/kart/assets/kart_gen.c -lm
/tmp/kart_gen                 # régénère tout (~15 s)
/tmp/kart_gen /tmp/apercus    # idem, avec des aperçus .ppm dans /tmp/apercus
/tmp/kart_gen /tmp/apercus layout    # aperçu rapide des tracés seulement
make
```

Il écrit `Game/kart/kart_data.c` (palettes, lignes médianes, décor,
mini-cartes, table des sprites) et les fichiers `.bin` de ce dossier, inclus
tels quels dans le firmware par `.incbin`. Ne pas les modifier à la main : tout
changement se fait dans `kart_gen.c`, puis on le relance. Le contrat entre le
générateur et le jeu est `../kart_assets.h`.

## Contenu

| Fichier | Taille | Contenu |
|---|---|---|
| `t1_*`, `t2_*` | 2 × 237 Ko | Circuits : carte de tuiles 128 × 128 et 2048 tuiles 8 × 8 (sol de 1024 × 1024 texels), niveau mip 512 × 512 (768 tuiles), carte de collision 256 × 256 à 2 bits, panorama 1024 × 64 |
| `clouds.bin` | 16 Ko | Couche de nuages commune (couleurs prises dans la palette du panorama) |
| `sprites.bin` | ~52 Ko | Kart (9 vues + virage), arbres, buissons, pneus, panneaux, drapeaux, palmiers, cactus, rochers |

## Comment c'est fait

- **Tracés** : splines de Catmull-Rom fermées (`track1_cp`, `track2_cp`), avec
  une demi-largeur de route par point. La ligne médiane est rééchantillonnée
  à 1 texel ; la courbure décide des vibreurs et des bacs à graviers.
- **Sol** : chaque texel est calculé à partir de sa distance à la ligne médiane
  (route, ligne blanche, vibreurs, dégagement, haie ou rochers infranchissables,
  décor), avec du bruit pour le grain, les bandes d'herbe tondue, les traces de
  pneus, et les ombres portées des objets du décor. 2 × 2 échantillons par
  texel pour l'anticrénelage.
- **Palettes** : 16 matériaux × 16 nuances (index = matériau × 16 + nuance),
  ombres froides et lumières chaudes.
- **Compression** : l'image de 1024 × 1024 est découpée en blocs de 8 × 8,
  regroupés par k-means en 2048 tuiles ; chaque tuile garde le bloc réel le
  plus proche du centre de son groupe (le grain n'est pas lissé). 1 Mo d'image
  tient ainsi dans 160 Ko.
- **Sprites** : rendus en 3D par ray-marching de champs de distance signés
  (boîtes arrondies, cylindres, capsules, cônes, tores, bruit pour le
  feuillage), éclairés (diffus, spéculaire, liseré) avec 3 × 3 échantillons par
  pixel puis un contour sombre. Les rampes 16..31 (carrosserie) et 32..47
  (combinaison) de la palette des sprites sont remplacées pour chaque pilote.

Pour un nouveau circuit : ajouter ses points de contrôle et une entrée dans
`tracks[]`, augmenter `KART_NB_TRACKS` dans `kart_assets.h`, ajouter sa clé de
record dans `storage.h`. Vérifier le tracé avec le mode `layout` (les tronçons
doivent rester à plus de ~130 texels l'un de l'autre). Il reste ~100 Ko de
flash libre : un circuit en prend ~240.
