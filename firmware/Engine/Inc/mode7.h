#ifndef __MODE7_H
#define __MODE7_H

#include <stdint.h>

/* Sol en perspective (« mode 7 ») et ciel panoramique, dessinés dans gfx_fb.
 *
 * Le monde est un plan texturé vu par une caméra à une hauteur donnée qui
 * regarde à l'horizontale : chaque ligne de l'écran sous l'horizon correspond
 * à une distance, et la ligne est un segment du plan parcouru à pas constant.
 *
 * Texture du sol : image carrée de 2^n texels découpée en tuiles 8 x 8
 * (carte de numéros de tuile 16 bits + tuiles de 64 index de palette), avec un
 * second niveau deux fois plus petit (mip-map) utilisé au loin contre le
 * scintillement. La brume éclaircit le sol avec la distance grâce à
 * M7_FOG_LEVELS palettes précalculées.
 *
 * Repère : x vers la droite de la texture, y vers le bas, angle 0 = vers +x,
 * angle croissant = rotation vers +y (sens horaire vu de dessus). */

#define M7_FOG_LEVELS 16

typedef struct {
    float x, y;       /* position, texels */
    float angle;      /* direction du regard, radians */
    float height;     /* hauteur au-dessus du sol, texels */
    float focal;      /* distance focale, pixels */
    int horizon;      /* ligne de l'horizon à l'écran */
} m7_cam_t;

typedef struct {
    const uint16_t *map0;  const uint8_t *tiles0;   /* niveau 0 */
    const uint16_t *map1;  const uint8_t *tiles1;   /* niveau 1 */
    uint8_t log2_size;                               /* 10 pour 1024 texels */
    const uint16_t *fog_pal;   /* M7_FOG_LEVELS x 256 couleurs (m7_fog_palettes) */
    uint8_t outside;           /* index de palette hors de la texture */
    uint16_t haze;             /* couleur de la brume (au-delà de fog_far) */
    float fog_near, fog_far;   /* distances de début et de fin de la brume */
} m7_ground_t;

typedef struct {
    const uint8_t *pano;       /* index, 0 = transparent */
    uint16_t pano_w, pano_h;   /* pano_w puissance de 2 */
    const uint8_t *clouds;     /* même palette */
    uint16_t cloud_w, cloud_h; /* cloud_w puissance de 2 */
    const uint16_t *pal;
    const uint16_t *rows;      /* dégradé : une couleur par ligne au-dessus de l'horizon */
    float cloud_drift;         /* décalage des nuages, en tours (1 = 360°) */
} m7_sky_t;

typedef struct {
    float x, y;        /* point à l'écran */
    float z;           /* profondeur */
    float scale;       /* pixels par texel à cette distance */
} m7_proj_t;

/* Palettes de brume : niveau 0 = palette d'origine, dernier niveau ~ haze */
void m7_fog_palettes(const uint16_t *pal, uint16_t haze, uint16_t *out);
/* Dégradé du ciel en n lignes : top en haut, mid aux 55 %, low à l'horizon */
void m7_sky_rows(uint16_t top, uint16_t mid, uint16_t low, int n, uint16_t *out);

void m7_draw_sky(const m7_cam_t *c, const m7_sky_t *s);
void m7_draw_ground(const m7_cam_t *c, const m7_ground_t *g);

/* Projection d'un point du monde (wz = hauteur au-dessus du sol). Renvoie 0 si
 * le point est derrière la caméra (ou trop près). */
int m7_project(const m7_cam_t *c, float wx, float wy, float wz, m7_proj_t *p);

/* Brume d'un objet à la profondeur z, sur 0..32 (pour gfx_sprite) */
uint32_t m7_fog(const m7_ground_t *g, float z);

#endif /* __MODE7_H */
