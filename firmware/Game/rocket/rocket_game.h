#ifndef __ROCKET_GAME_H
#define __ROCKET_GAME_H

#include <stdint.h>
#include <stdbool.h>

/* Interne à Rocket Space (menu.c n'inclut que rocket.h).
 *
 *  - rocket_track.c : le circuit, 5 secteurs décrits par des tronçons ;
 *  - rocket_sim.c   : la partie à 60 pas par seconde, sans accès matériel ;
 *  - rocket_draw.c  : tout le dessin, dans gfx_fb ;
 *  - rocket.c       : boucles, joystick, boutons, sons et record.
 *
 * Le monde est en pixels : x comme à l'écran, d = distance parcourue, qui
 * augmente vers le haut. La fusée est toujours dessinée à la ligne RK_SHIP_Y :
 * un point à la distance d est à l'écran en y = RK_SHIP_Y - (d - distance). */

#define RK_W          240
#define RK_H          320
#define RK_SHIP_Y     250

/* ---- Circuit ------------------------------------------------------------- */

typedef enum {
    RK_FREE,      /* rien : la route glisse vers son nouveau centre */
    RK_ROCKS,     /* n astéroïdes fixes */
    RK_DRIFT,     /* n astéroïdes qui dérivent d'un bord à l'autre */
    RK_LASER,     /* n demi-lasers, en alternance à gauche et à droite */
    RK_GATE,      /* n barrières percées d'une porte fixe */
    RK_SLIDE,     /* n barrières dont la porte coulisse */
    RK_PULSE,     /* n orbes d'énergie qui enflent et se dégonflent */
    RK_SPIN,      /* n hélices laser qui tournent autour d'un moyeu */
    RK_PISTON,    /* n barrières dont la porte s'ouvre et se referme */
    RK_COMET,     /* n comètes qui foncent vers la fusée, annoncées en haut */
    RK_HOLE,      /* n trous noirs qui attirent la fusée */
    RK_ISLAND,    /* la route se sépare en deux autour d'un îlot de largeur n */
} rk_kind_t;

typedef enum { RK_NONE, RK_CRYSTALS, RK_SHIELD } rk_item_t;

/* Un tronçon amène la route à (cx, w). RK_FREE y va sur toute sa longueur,
 * les autres sur les 30 premiers %, puis placent leurs obstacles. */
typedef struct {
    uint16_t len;    /* px */
    uint8_t cx, w;   /* centre et largeur de la route à la fin */
    uint8_t kind, n;
    uint8_t item;
} rk_seg_t;

#define RK_SECTORS 5

typedef struct {
    const char *name;
    const rk_seg_t *segs;
    uint8_t nb;
    uint8_t speed;     /* px par seconde sans boost, au premier tour */
    uint8_t rough;     /* irrégularité des parois, px */
} rk_sector_t;

extern const rk_sector_t rk_sectors[RK_SECTORS];

/* ---- Partie -------------------------------------------------------------- */

#define RK_ROW     4     /* une ligne de route tous les 4 px, interpolée */
#define RK_ROWS    128   /* anneau de 512 px : écran + marge */
#define RK_AHEAD   (RK_SHIP_Y + 24)   /* distance construite devant la fusée */

typedef struct {
    int16_t l, r;        /* bords de la route : libre si l < x < r */
    int16_t il, ir;      /* îlot, absent si il >= ir */
    int16_t sector;      /* numéro depuis le départ (tours compris) */
} rk_row_t;

typedef struct {
    uint8_t kind;        /* 0 = libre, sinon rk_kind_t */
    uint8_t size;        /* rayon de l'astéroïde, ou demi-ouverture de la porte */
    uint8_t look;
    int32_t d;
    float cx, amp, phase, rate;   /* position : cx + amp.sin(phase + rate.t) */
} rk_obst_t;

typedef struct {
    uint8_t kind;        /* 0 = libre, sinon rk_item_t */
    int16_t x;
    int32_t d;
} rk_pick_t;

typedef struct {
    float x, y, vx, vy;
    uint16_t color;
    uint8_t life;        /* pas restants, 0 = libre */
} rk_part_t;

#define RK_NB_OBST  16
#define RK_NB_PICK  40
#define RK_NB_PART  56
#define RK_NB_TRAIL 32

typedef enum { RK_DEMO, RK_PLAY, RK_DEAD } rk_state_t;

/* Événements d'un pas, pour les sons */
#define RK_EV_CRYSTAL 1
#define RK_EV_SHIELD  2
#define RK_EV_HIT     4
#define RK_EV_DEAD    8
#define RK_EV_SECTOR  16
#define RK_EV_BOOST   32

#define RK_MAX_SHIELD 3

typedef struct {
    rk_state_t state;
    bool easy;
    uint32_t t;              /* pas depuis le départ */
    uint32_t state_t;        /* pas depuis le changement d'état */
    uint32_t events;

    float dist;              /* partie entière dans d, reste ici (0..1) */
    int32_t d;
    float x, vx;             /* vx : pente, px de côté par px parcouru */
    float speed;             /* px par pas */
    float slow;              /* 1 = pleine vitesse, moins après un choc */
    bool boost;
    uint8_t shield;
    uint16_t inv;            /* pas d'invincibilité restants */
    uint32_t score8;         /* score en huitièmes de point */
    uint16_t crystals, chain, chain_t;

    int sector;              /* secteur de la fusée, depuis le départ */
    uint32_t sector_t;       /* pas depuis l'entrée, pour la bannière */
    int32_t sector_d[4];     /* distance du début du secteur n, en [n & 3] */

    /* Construction du circuit */
    int gen_sector, gen_seg;
    int32_t gen_d, seg_d;
    float from_cx, from_w;

    uint32_t rng;
    rk_row_t rows[RK_ROWS];
    rk_obst_t obst[RK_NB_OBST];
    rk_pick_t pick[RK_NB_PICK];
    rk_part_t part[RK_NB_PART];
    int16_t trail_x[RK_NB_TRAIL];
    bool trail_boost[RK_NB_TRAIL];
} rk_game_t;

void rk_start(rk_game_t *g, bool easy, bool demo);
/* Un pas de 1/60 s ; steer : -1 (gauche) .. 1 (droite) */
void rk_step(rk_game_t *g, float steer, bool boost);

static inline uint32_t rk_score(const rk_game_t *g) { return g->score8 / 8; }
static inline int rk_theme(int sector) { return sector % RK_SECTORS; }
static inline int rk_lap(const rk_game_t *g) { return g->sector / RK_SECTORS + 1; }

/* Route à la distance d (interpolée) */
rk_row_t rk_road(const rk_game_t *g, int32_t d);
/* Centre d'un astéroïde ou d'une porte au pas t */
float rk_obst_x(const rk_obst_t *o, uint32_t t);
/* Rayon ou demi-ouverture au pas t (varie pour RK_PULSE et RK_PISTON) */
float rk_obst_size(const rk_obst_t *o, uint32_t t);
/* Angle d'une hélice */
static inline float rk_spin_angle(const rk_obst_t *o, uint32_t t) { return o->phase + o->rate * (float)t; }
#define RK_COMET_RANGE 520     /* distance à laquelle une comète s'élance */
#define RK_HOLE_RANGE  85      /* portée de l'attraction d'un trou noir */
static inline float rk_comet_speed(bool easy) { return easy ? 1.1f : 1.9f; }
int32_t rk_sector_len(int sector);

/* ---- Dessin (rocket_draw.c), dans gfx_fb, sans gfx_present() ------------- */

void rd_init(void);     /* textures : à appeler à chaque lancement du jeu */
void rd_game(const rk_game_t *g, uint32_t best);
void rd_title(const rk_game_t *g, uint32_t best);
void rd_game_over(const rk_game_t *g, uint32_t best, bool record);

#endif /* __ROCKET_GAME_H */
