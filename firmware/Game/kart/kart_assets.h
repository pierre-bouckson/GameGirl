#ifndef __KART_ASSETS_H
#define __KART_ASSETS_H

#include <stdint.h>

/* Assets de Turbo Kart, générés par assets/kart_gen.c (voir assets/README.md) :
 * kart_data.c et les fichiers .bin sont produits par ce programme, ne pas les
 * modifier à la main. Ce fichier est le contrat entre le générateur et le jeu. */

#define KART_NB_TRACKS   2
#define KART_NB_DRIVERS  6

/* ---- Sol (texture du mode 7) ----------------------------------------------
 * Chaque circuit est une image de 1024 x 1024 texels découpée en tuiles de
 * 8 x 8 : une carte de 128 x 128 numéros de tuile (16 bits) et un jeu de tuiles
 * de 64 octets (index de palette). Le niveau 1 (mip-map, 512 x 512 texels,
 * carte 64 x 64) sert au loin pour éviter le scintillement. */
#define KT_SIZE        1024
#define KT_MAP0_N      128
#define KT_MAP1_N      64

/* Index de palette du sol = matériau * 16 + nuance (0 sombre .. 15 clair) */
enum {
    KM_GRASS_A = 0, KM_GRASS_B, KM_ASPHALT, KM_CURB, KM_WHITE, KM_SAND,
    KM_WATER, KM_WATER_DEEP, KM_DIRT, KM_BOOST, KM_CHECKER, KM_FLOWERS,
    KM_ROCK, KM_HEDGE, KM_DUNE, KM_SPARE
};

/* Carte de collision : 256 x 256 cases de 4 x 4 texels, 2 bits par case
 * (4 cases par octet, case de gauche dans les bits de poids faible) */
#define KT_COLL_N      256
#define KT_COLL_SHIFT  2
enum { KC_ROAD = 0, KC_SLOW, KC_WALL, KC_BOOST };

/* ---- Ciel --------------------------------------------------------------------
 * Panorama de montagnes qui fait le tour complet (1024 colonnes = 360°),
 * index 0 = transparent (le dégradé du ciel passe derrière). Les nuages sont
 * une seconde couche commune aux circuits, avec les index 240..255 de la
 * palette du panorama. */
#define KT_PANO_W      1024
#define KT_PANO_H      64
#define KT_CLOUD_W     512
#define KT_CLOUD_H     32
#define KT_CLOUD_BASE  240

/* Mini-carte : 80 x 80, 2 bits par pixel (0 vide, 1 bord, 2 route, 3 départ) */
#define KT_MINI_N      80

/* ---- Décor -------------------------------------------------------------------- */
enum {
    KO_PINE = 0, KO_TREE, KO_BUSH, KO_TIRES, KO_SIGN, KO_FLAG, KO_PALM,
    KO_CACTUS, KO_ROCK, KO_NB
};

typedef struct {
    int16_t x, y;       /* texels */
    uint8_t type;       /* KO_* */
    uint8_t flip;       /* 1 = image retournée (panneaux vers la gauche) */
} kobj_t;

/* ---- Sprites -------------------------------------------------------------------
 * 8 bits par pixel dans la palette des sprites, 0 = transparent.
 * Le kart a 9 vues (de dos à de face par pas de 22,5°, les autres angles sont
 * les mêmes retournées) et une vue de dos en virage (retournée pour l'autre côté). */
enum {
    SPR_KART = 0,                  /* + 0..8 */
    SPR_KART_TURN = SPR_KART + 9,
    SPR_OBJ,                       /* + KO_* */
    SPR_NB = SPR_OBJ + KO_NB
};

typedef struct {
    uint16_t w, h;
    int16_t  ax, ay;    /* ancre : point posé au sol, en pixels dans l'image */
    uint16_t scale;     /* taille d'un pixel de l'image en texels, 8.8 */
    uint32_t offset;    /* dans kart_sprite_pixels */
} ksprite_t;

/* Rampes de la palette des sprites remplacées pour chaque pilote */
#define KSP_BODY  16    /* carrosserie : index 16..31 */
#define KSP_SUIT  32    /* combinaison et casque : index 32..47 */

/* ---- Circuit ----------------------------------------------------------------- */
typedef struct {
    int16_t x, y;       /* 1/16 de texel */
    int16_t hw;         /* demi-largeur de la route, texels */
} kcenter_t;

typedef struct {
    const char *name;

    const uint16_t *map0;      /* 128 x 128 */
    const uint8_t  *tiles0;
    const uint16_t *map1;      /* 64 x 64 */
    const uint8_t  *tiles1;
    const uint8_t  *coll;      /* 256 x 256, 2 bits */
    const uint16_t *ground_pal;
    uint8_t outside;           /* index de palette hors de la carte */

    const uint8_t  *pano;      /* KT_PANO_W x KT_PANO_H */
    const uint16_t *pano_pal;
    uint16_t sky_top, sky_mid, sky_low, haze;

    const kcenter_t *center;   /* ligne médiane, un point tous les KT_CENTER_STEP texels */
    uint16_t nb_center;

    const kobj_t *objs;
    uint16_t nb_objs;

    const uint8_t *mini;       /* mini-carte */
} ktrack_t;

#define KT_CENTER_STEP 8

extern const ktrack_t  kart_tracks[KART_NB_TRACKS];
extern const ksprite_t kart_sprites[SPR_NB];
extern const uint8_t   kart_sprite_pixels[];
extern const uint16_t  kart_sprite_pal[256];
extern const uint16_t  kart_driver_ramps[KART_NB_DRIVERS][2][16];
extern const uint8_t   kart_clouds[];

#endif /* __KART_ASSETS_H */
