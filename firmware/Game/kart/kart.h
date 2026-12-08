#ifndef __KART_H
#define __KART_H

#include <stdint.h>

/* Circuit : grille de KART_MAP_N x KART_MAP_N cases de KART_TILE unités
 * (monde de 2048 x 2048 unités), en flash dans kart_track.c */
#define KART_MAP_N   64
#define KART_TILE    32
#define KART_NB_WPS  113   /* points de la ligne idéale */

extern const char kart_map[KART_MAP_N][KART_MAP_N + 1];
extern const int16_t kart_wps[KART_NB_WPS][2];

/* Lance la course de karts. Bloquant ; seul START ramène au menu. */
void menu_kart(void);

#endif /* __KART_H */
