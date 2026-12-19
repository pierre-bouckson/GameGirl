/* Circuit de Rocket Space : 5 secteurs parcourus en boucle, de plus en plus
 * vite (un tour sur deux est en miroir, voir rocket_sim.c).
 *
 * Règles pour modifier un tronçon :
 *  - la route reste entre 8 et 232 : cx - w/2 >= 8 et cx + w/2 <= 232 ;
 *  - un bord ne bouge pas de plus de 0,45 px par px parcouru (la fusée glisse
 *    au plus à 0,75) ;
 *  - au moins 110 px entre deux astéroïdes et 180 px entre deux barrières,
 *    sur les 70 % de longueur qui leur sont réservés ;
 *  - route d'au moins 150 px pour les astéroïdes et les comètes, 190 px pour
 *    un îlot ou un orbe, 210 px pour une hélice ou un trou noir (3 au plus) ;
 *  - un secteur commence et finit par une route centrée (le portail). */

#include "rocket_game.h"

#define C RK_CRYSTALS
#define S RK_SHIELD

/* Prise en main : grandes courbes, premiers astéroïdes, un embranchement */
static const rk_seg_t nebuleuse[] = {
    {300, 120, 150, RK_FREE,   0, 0},
    {380,  95, 130, RK_FREE,   0, C},
    {420, 150, 120, RK_FREE,   0, C},
    {420,  90, 112, RK_FREE,   0, 0},
    {860, 120, 190, RK_ROCKS,  4, 0},
    {300, 120, 110, RK_FREE,   0, C},
    {860, 120, 210, RK_ISLAND, 72, S},
    {300, 125, 110, RK_FREE,   0, 0},
    {420, 168, 100, RK_FREE,   0, C},
    {460,  76, 100, RK_FREE,   0, C},
    {420, 150,  96, RK_FREE,   0, 0},
    {900, 120, 190, RK_PULSE,  4, 0},
    {300, 120, 110, RK_FREE,   0, 0},
};

/* Gorge étroite et sinueuse, puis éboulements */
static const rk_seg_t canyon[] = {
    {240, 120, 100, RK_FREE,   0, 0},
    {360, 168,  90, RK_FREE,   0, C},
    {420,  72,  88, RK_FREE,   0, C},
    {420, 170,  86, RK_FREE,   0, C},
    {300, 110,  90, RK_FREE,   0, 0},
    {900, 120, 180, RK_ROCKS,  5, S},
    {320, 160,  84, RK_FREE,   0, 0},
    {300,  95,  80, RK_FREE,   0, C},
    {300, 150,  78, RK_FREE,   0, C},
    {300,  85,  80, RK_FREE,   0, C},
    {240, 120, 110, RK_FREE,   0, 0},
    {800, 120, 210, RK_ISLAND, 84, C},
    {440,  70,  86, RK_FREE,   0, 0},
    {440, 172,  84, RK_FREE,   0, C},
    {240, 120, 110, RK_FREE,   0, 0},
    {1000,120, 170, RK_COMET,  6, 0},
    {280, 120, 100, RK_FREE,   0, 0},
};

/* Grandes cavernes : blocs de glace à la dérive et îlots */
static const rk_seg_t glace[] = {
    {240, 120, 100, RK_FREE,   0, 0},
    {800, 120, 200, RK_DRIFT,  4, 0},
    {340,  85, 100, RK_FREE,   0, C},
    {240, 120, 110, RK_FREE,   0, 0},
    {800, 120, 216, RK_ISLAND, 90, S},
    {380, 165,  90, RK_FREE,   0, C},
    {240, 120, 110, RK_FREE,   0, 0},
    {900, 120, 210, RK_HOLE,   3, 0},
    {360,  75,  88, RK_FREE,   0, 0},
    {420, 165,  84, RK_FREE,   0, C},
    {240, 120, 110, RK_FREE,   0, 0},
    {760, 120, 216, RK_ISLAND, 96, C},
    {300, 120,  80, RK_FREE,   0, 0},
    {1000,120, 190, RK_DRIFT,  6, 0},
    {280, 120, 100, RK_FREE,   0, 0},
};

/* Couloirs droits : lasers, portes, chicanes */
static const rk_seg_t station[] = {
    {240, 120, 100, RK_FREE,   0, 0},
    {900, 120, 160, RK_LASER,  3, C},
    {280,  80, 100, RK_FREE,   0, C},
    {320, 160, 100, RK_FREE,   0, C},
    {1150,120, 210, RK_SPIN,   4, 0},
    {780, 120, 210, RK_ISLAND, 80, S},
    {380,  85,  86, RK_FREE,   0, 0},
    {300, 155,  86, RK_FREE,   0, C},
    {1100,120, 170, RK_SLIDE,  3, 0},
    {300, 150,  90, RK_FREE,   0, C},
    {1100,120, 170, RK_PISTON, 4, 0},
    {280, 120, 100, RK_FREE,   0, 0},
};

/* Le plus dur : tout se mélange */
static const rk_seg_t fournaise[] = {
    {240, 120, 100, RK_FREE,   0, 0},
    {380, 170,  84, RK_FREE,   0, C},
    {420,  72,  80, RK_FREE,   0, C},
    {240, 120, 110, RK_FREE,   0, 0},
    {1000,120, 180, RK_COMET,  7, 0},
    {1000,120, 190, RK_PULSE,  5, 0},
    {800, 120, 216, RK_ISLAND, 92, S},
    {440, 165,  78, RK_FREE,   0, C},
    {360,  78,  76, RK_FREE,   0, C},
    {360, 162,  76, RK_FREE,   0, C},
    {240, 120, 110, RK_FREE,   0, 0},
    {1000,120, 216, RK_SPIN,   4, 0},
    {1300,120, 160, RK_GATE,   4, C},
    {760, 120, 216, RK_ISLAND, 98, C},
    {1000,120, 216, RK_HOLE,   3, 0},
    {300, 120, 100, RK_FREE,   0, 0},
};

#define SECTOR(name, segs, speed, rough) {name, segs, sizeof(segs) / sizeof(segs[0]), speed, rough}

const rk_sector_t rk_sectors[RK_SECTORS] = {
    SECTOR("NEBULEUSE", nebuleuse, 180, 3),
    SECTOR("CANYON",    canyon,    192, 3),
    SECTOR("GLACE",     glace,     206, 2),
    SECTOR("STATION",   station,   216, 0),
    SECTOR("FOURNAISE", fournaise, 228, 3),
};
