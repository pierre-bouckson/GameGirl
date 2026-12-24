#ifndef __PM_GAME_H
#define __PM_GAME_H

#include <stdbool.h>
#include <stdint.h>

/* Pacman, organisation du code :
 *  pm_mazes.c : les labyrinthes (dessinés en caractères)
 *  pm_sim.c   : les règles, par pas fixes de 1/60 s, sans accès matériel
 *               (compilable sur PC pour faire jouer un robot)
 *  pm_draw.c  : le dessin, sur gfx (aplats de couleur)
 *  pacman.c   : boucles, entrées, sons et record
 *
 * Positions en pixels dans le labyrinthe : le centre de la case (r, c) est en
 * x = c * PM_T, y = r * PM_T. x boucle sur PM_COLS * PM_T (tunnels). */

#define PM_COLS    19
#define PM_ROWS    21
#define PM_HALF    10          /* colonnes écrites dans pm_mazes.c, le reste est symétrique */
#define PM_T       12          /* côté d'une case (px) */
#define PM_W       (PM_COLS * PM_T)
#define PM_MID     9           /* colonne du milieu : porte, départ, fruit */
#define PM_DOOR_R  8           /* porte de la maison des fantômes ; la sortie est juste au-dessus */
#define PM_HOME_R  9           /* intérieur de la maison */
#define PM_FRUIT_R 11
#define PM_GHOSTS  4
#define PM_LIVES_MAX 5

extern const char *const pm_mazes[][PM_ROWS];
extern const int pm_nb_mazes;

typedef enum { PM_UP, PM_LEFT, PM_DOWN, PM_RIGHT, PM_NONE } pm_dir_t;

typedef struct
{
    float x, y;
    pm_dir_t dir;
} pm_actor_t;

typedef enum
{
    PM_G_HOME,     /* attend dans la maison */
    PM_G_LEAVE,    /* rejoint la porte et sort */
    PM_G_OUT,      /* dans le labyrinthe */
    PM_G_EYES,     /* mangé : ses yeux rentrent */
    PM_G_ENTER     /* descend dans la maison */
} pm_gstate_t;

typedef struct
{
    pm_actor_t a;
    pm_gstate_t state;
    bool scared;
    bool turn_back;   /* demi-tour à la prochaine case */
    int wait;         /* pas avant de sortir */
} pm_ghost_t;

typedef enum { PM_READY, PM_PLAY, PM_DYING, PM_CLEAR, PM_OVER } pm_state_t;

/* Événements du dernier pas, pour les sons */
#define PM_EV_DOT    0x01
#define PM_EV_POWER  0x02
#define PM_EV_GHOST  0x04
#define PM_EV_FRUIT  0x08
#define PM_EV_LIFE   0x10
#define PM_EV_DEAD   0x20
#define PM_EV_CLEAR  0x40
#define PM_EV_OVER   0x80

typedef struct
{
    bool easy;
    pm_state_t state;
    int state_t;             /* pas depuis l'entrée dans l'état */
    uint32_t events;
    uint32_t rng;

    int level;               /* 0.. ; le labyrinthe change à chaque niveau */
    char grid[PM_ROWS][PM_COLS];      /* '#', '-', 'G', '.', 'o' ou ' ' */
    uint8_t home[PM_ROWS][PM_COLS];   /* distance à la sortie de la maison, pour les yeux */
    int dots, dots_total;

    pm_actor_t pac;
    pm_dir_t want;           /* dernière direction demandée */
    bool moving;
    int pac_r;               /* case de départ */

    pm_ghost_t ghosts[PM_GHOSTS];
    int nb_ghosts;
    int mode_t;              /* alternance dispersion / poursuite */
    bool chase;
    int scared_t;            /* pas restants de l'effet d'une super pastille */
    int chain;               /* fantômes mangés pendant l'effet */
    int freeze;              /* courte pause quand un fantôme est mangé */

    int fruit_t;             /* pas restants, 0 = pas de fruit */
    int fruits;              /* déjà apparus dans ce niveau */
    int pop_t, pop_value;    /* points affichés sur place */
    float pop_x, pop_y;

    int lives;
    uint32_t score, next_life;
} pm_game_t;

void pm_start(pm_game_t *g, bool easy, uint32_t seed);

/* Un pas de 1/60 s. want = direction du stick, PM_NONE s'il est au centre
 * (Pacman garde alors la dernière demandée) */
void pm_step(pm_game_t *g, pm_dir_t want);

bool pm_open(const pm_game_t *g, int r, int c);   /* case où Pacman peut aller */
int pm_fruit_value(const pm_game_t *g);

/* ---- Dessin -------------------------------------------------------------- */

void pd_title(uint32_t best, bool easy, int t);
void pd_game(const pm_game_t *g, uint32_t best);
void pd_game_over(const pm_game_t *g, uint32_t best, bool record);

#endif /* __PM_GAME_H */
