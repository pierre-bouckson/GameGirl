#ifndef __BQ_GAME_H
#define __BQ_GAME_H

#include <stdbool.h>
#include <stdint.h>

/* Casse-brique, organisation du code :
 *  bq_levels.c : les niveaux (dessinés en caractères)
 *  bq_sim.c    : les règles, par pas fixes de 1/60 s, sans accès matériel
 *                (compilable sur PC pour faire jouer un robot)
 *  bq_draw.c   : le dessin, sur gfx (aplats de couleur, sans image)
 *  briques.c   : boucles, entrées, sons, record et niveau atteint
 *
 * Coordonnées en pixels de l'écran. */

#define BQ_W          240
#define BQ_TOP        24     /* bas du bandeau de score = plafond */
#define BQ_H          320
#define BQ_COLS       10
#define BQ_ROWS       13
#define BQ_BW         24     /* brique */
#define BQ_BH         12
#define BQ_GRID_Y     36     /* haut de la grille au début du niveau */
#define BQ_PAD_Y      298    /* haut de la raquette */
#define BQ_PAD_H      7
#define BQ_SHIELD_Y   312    /* ligne du bouclier */
#define BQ_LIMIT_Y    262    /* mur qui descend : à ne pas dépasser */

#define BQ_BALLS      9
#define BQ_DROPS      5
#define BQ_SHOTS      8
#define BQ_BOMBS      4
#define BQ_POPS       20
#define BQ_LIVES_MAX  6

#define BQ_BOSS_W     64
#define BQ_BOSS_H     40

/* ---- Niveaux ------------------------------------------------------------- */

typedef struct
{
    const char *name;
    const char *rows[BQ_ROWS];   /* 10 caractères par rangée, NULL = vide ; légende dans bq_levels.c */
    const char *slide;           /* par rangée : '<' ou '>' = tapis roulant, ' ' = fixe ; NULL = tout fixe */
    float descend;               /* descente du mur en px/s, 0 = fixe */
    uint8_t boss;                /* 1..4 = boss, 0 = aucun */
} bq_level_t;

extern const bq_level_t bq_levels[];
extern const int bq_nb_levels;

/* ---- Partie -------------------------------------------------------------- */

typedef enum
{
    BQ_BONUS_WIDE,     /* grande raquette */
    BQ_BONUS_MULTI,    /* chaque balle se divise en 3 */
    BQ_BONUS_LASER,    /* A tire */
    BQ_BONUS_FIRE,     /* la balle traverse les briques */
    BQ_BONUS_GLUE,     /* la raquette attrape la balle, A la relance */
    BQ_BONUS_SLOW,     /* balle lente */
    BQ_BONUS_SHIELD,   /* rattrape une balle perdue */
    BQ_BONUS_LIFE,
    BQ_BONUS_SMALL,    /* piège : petite raquette */
    BQ_NB_BONUS
} bq_bonus_t;

typedef enum
{
    BQ_READY,    /* nom du niveau, balle posée sur la raquette */
    BQ_PLAY,
    BQ_LOST,     /* pause après une vie perdue */
    BQ_CLEAR,    /* niveau réussi */
    BQ_OVER
} bq_state_t;

/* Événements du dernier pas, pour les sons */
#define BQ_EV_PAD    0x001
#define BQ_EV_WALL   0x002
#define BQ_EV_BRICK  0x004
#define BQ_EV_HARD   0x008   /* brique abîmée ou métal */
#define BQ_EV_BOOM   0x010
#define BQ_EV_BONUS  0x020
#define BQ_EV_TRAP   0x040   /* piège attrapé ou raquette touchée par une bombe */
#define BQ_EV_LASER  0x080
#define BQ_EV_BOSS   0x100
#define BQ_EV_LOST   0x200
#define BQ_EV_CLEAR  0x400
#define BQ_EV_OVER   0x800
#define BQ_EV_PORTAL 0x1000

typedef struct
{
    bool on;
    bool stuck;       /* posée sur la raquette */
    bool in_portal;   /* sort d'un portail : ne pas y rentrer aussitôt */
    float x, y;       /* centre */
    float dx, dy;     /* direction (norme 1) */
    float off;        /* décalage au centre de la raquette quand elle y est posée */
    uint16_t idle;    /* pas depuis le dernier contact avec la raquette */
} bq_ball_t;

typedef struct { bool on; uint8_t kind; float x, y; } bq_drop_t;
typedef struct { bool on; float x, y; } bq_shot_t;
typedef struct { uint8_t t; char kind; int16_t x, y; } bq_pop_t;   /* brique qui disparaît */

typedef struct
{
    bool easy;
    bq_state_t state;
    int state_t;             /* pas depuis l'entrée dans l'état */
    uint32_t events;
    uint32_t rng;

    int level;               /* 0.. ; continue après le dernier niveau (tour suivant) */
    const bq_level_t *def;
    char grid[BQ_ROWS][BQ_COLS];      /* '.' = vide */
    uint8_t fuse[BQ_ROWS][BQ_COLS];   /* pas avant l'explosion, 0 = aucune */
    float slide[BQ_ROWS];             /* décalage de la rangée, 0..BQ_W */
    float grid_y;
    int left;                /* briques à casser */
    int quiet;               /* pas depuis la dernière brique cassée */

    float pad_x, pad_w;      /* centre et largeur */
    int stun;                /* raquette bloquée par une bombe */
    float speed;             /* px par pas */
    bq_ball_t balls[BQ_BALLS];
    bq_drop_t drops[BQ_DROPS];
    bq_shot_t shots[BQ_SHOTS];
    bq_shot_t bombs[BQ_BOMBS];
    bq_pop_t pops[BQ_POPS];
    int timer[BQ_NB_BONUS];  /* pas restants de chaque bonus à durée */
    bool shield;
    int reload;
    int last_bonus, last_bonus_t;   /* nom affiché quelques instants */

    int boss_hp, boss_max, boss_flash, boss_t;
    float boss_x, boss_y;    /* coin haut-gauche */

    int lives;
    int combo;               /* briques cassées depuis la raquette */
    uint32_t score;
} bq_game_t;

/* Nouvelle partie à partir d'un niveau */
void bq_start(bq_game_t *g, int level, bool easy, uint32_t seed);

/* Un pas de 1/60 s. steer = -1..1 ; a = appui (front), a_held = A tenu */
void bq_step(bq_game_t *g, float steer, bool a, bool a_held);

/* Abscisse (coin gauche, 0..BQ_W) d'une brique ; elle dépasse à droite quand
 * sa rangée roulante la fait repasser à gauche */
float bq_brick_x(const bq_game_t *g, int r, int c);

float bq_ball_r(const bq_game_t *g);

/* ---- Dessin -------------------------------------------------------------- */

void bd_title(int level, int unlocked, uint32_t best, bool easy, int t);
void bd_game(const bq_game_t *g);
void bd_game_over(const bq_game_t *g, uint32_t best, bool record);

#endif /* __BQ_GAME_H */
