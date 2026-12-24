#include "interface.h"

/* Mise en page du menu, 1 caractère = 1 case de 8x8 px.
 * menu.c colorie chaque case selon sa zone (voir interface.h) :
 *  - titre : '#' = bloc plein, en dégradé
 *  - icônes des tuiles : G/W/R/Y/B/D = bloc vert/blanc/rouge/jaune/bleu/gris, '.' = trou,
 *    C = bloc cyan, chiffres = cases de 2048 colorées, ':' = filet, 'o' = balle */
/* Menu normal : Filou n'y apparaît pas. 5 rangées collées pour garder le grand titre */
static const char grid_base[MENU_ROWS][MENU_COLS + 1] =
{
    {"+============================+"},   /*  0 */
    {"|   ###   ###  #   # #####   |"},   /*  1 */
    {"|  #     #   # ## ## #       |"},   /*  2 */
    {"|  # ### ##### # # # ####    |"},   /*  3 */
    {"|  #   # #   # #   # #       |"},   /*  4 */
    {"|   ###  #   # #   # #####   |"},   /*  5 */
    {"|                            |"},   /*  6 */
    {"|   ###  ##### ####  #       |"},   /*  7 */
    {"|  #       #   #   # #       |"},   /*  8 */
    {"|  # ###   #   ####  #       |"},   /*  9 */
    {"|  #   #   #   #  #  #       |"},   /* 10 */
    {"|   ###  ##### #   # #####   |"},   /* 11 */
    {"|                            |"},   /* 12 */
    {"| +----------+  +----------+ |"},   /* 13 */
    {"| |R    GGGW |  | W  : o   | |"},   /* 14 */
    {"| |  GGGG    |  | W  :   W | |"},   /* 15 */
    {"| |  Snake   |  |   Pong   | |"},   /* 16 */
    {"| +----------+  +----------+ |"},   /* 17 */
    {"| +----------+  +----------+ |"},   /* 18 */
    {"| |   2  4   |  | B.BRBRB.B| |"},   /* 19 */
    {"| |   8  16  |  | BYBRBYBRB| |"},   /* 20 */
    {"| |   2048   |  |Puissance4| |"},   /* 21 */
    {"| +----------+  +----------+ |"},   /* 22 */
    {"| +----------+  +----------+ |"},   /* 23 */
    {"| |DD   R  DD|  |  R  YY  C| |"},   /* 24 */
    {"| |D   RWR  D|  | RRR YY  C| |"},   /* 25 */
    {"| |  Rocket  |  |  Tetris  | |"},   /* 26 */
    {"| +----------+  +----------+ |"},   /* 27 */
    {"| +----------+  +----------+ |"},   /* 28 */
    {"| |GG   YWR  |  | RRYYGGBB | |"},   /* 29 */
    {"| |    YY  GG|  |  o  WWW  | |"},   /* 30 */
    {"| |  Flappy  |  | Briques  | |"},   /* 31 */
    {"| +----------+  +----------+ |"},   /* 32 */
    {"|        +----------+        |"},   /* 33 */
    {"|        | Y.Y GGGD |        |"},   /* 34 */
    {"|        |  Y  GGGD |        |"},   /* 35 */
    {"|        | Reglages |        |"},   /* 36 */
    {"|        +----------+        |"},   /* 37 */
    {"|   < JOYSTICK : CHOISIR >   |"},   /* 38 */
    {"+============================+"},   /* 39 */
};

/* Menu une fois Filou débloqué */
static const char grid_filou[MENU_ROWS][MENU_COLS + 1] =
{
    {"+============================+"},   /*  0 */
    {"|   ###   ###  #   # #####   |"},   /*  1 */
    {"|  #     #   # ## ## #       |"},   /*  2 */
    {"|  # ### ##### # # # ####    |"},   /*  3 */
    {"|  #   # #   # #   # #       |"},   /*  4 */
    {"|   ###  #   # #   # #####   |"},   /*  5 */
    {"|                            |"},   /*  6 */
    {"|   ###  ##### ####  #       |"},   /*  7 */
    {"|  #       #   #   # #       |"},   /*  8 */
    {"|  # ###   #   ####  #       |"},   /*  9 */
    {"|  #   #   #   #  #  #       |"},   /* 10 */
    {"|   ###  ##### #   # #####   |"},   /* 11 */
    {"|                            |"},   /* 12 */
    {"| +----------+  +----------+ |"},   /* 13 */
    {"| |R    GGGW |  | W  : o   | |"},   /* 14 */
    {"| |  GGGG    |  | W  :   W | |"},   /* 15 */
    {"| |  Snake   |  |   Pong   | |"},   /* 16 */
    {"| +----------+  +----------+ |"},   /* 17 */
    {"| +----------+  +----------+ |"},   /* 18 */
    {"| |   2  4   |  | B.BRBRB.B| |"},   /* 19 */
    {"| |   8  16  |  | BYBRBYBRB| |"},   /* 20 */
    {"| |   2048   |  |Puissance4| |"},   /* 21 */
    {"| +----------+  +----------+ |"},   /* 22 */
    {"| +----------+  +----------+ |"},   /* 23 */
    {"| |DD   R  DD|  |  R  YY  C| |"},   /* 24 */
    {"| |D   RWR  D|  | RRR YY  C| |"},   /* 25 */
    {"| |  Rocket  |  |  Tetris  | |"},   /* 26 */
    {"| +----------+  +----------+ |"},   /* 27 */
    {"| +----------+  +----------+ |"},   /* 28 */
    {"| |GG   YWR  |  | RRYYGGBB | |"},   /* 29 */
    {"| |    YY  GG|  |  o  WWW  | |"},   /* 30 */
    {"| |  Flappy  |  | Briques  | |"},   /* 31 */
    {"| +----------+  +----------+ |"},   /* 32 */
    {"| +----------+  +----------+ |"},   /* 33 */
    {"| | YY  R  C |  | Y.Y GGGD | |"},   /* 34 */
    {"| |GGGG  GGGG|  |  Y  GGGD | |"},   /* 35 */
    {"| |  Filou   |  | Reglages | |"},   /* 36 */
    {"| +----------+  +----------+ |"},   /* 37 */
    {"|   < JOYSTICK : CHOISIR >   |"},   /* 38 */
    {"+============================+"},   /* 39 */
};

/* Tuiles dans l'ordre de l'écran (2 par rangée) : coin haut-gauche et jeu lancé */
static const tile_t tiles_base[] =
{
    {13, 2, GAME_SNAKE},  {13, 16, GAME_PONG},
    {18, 2, GAME_2048},   {18, 16, GAME_PUISSANCE4},
    {23, 2, GAME_ROCKET}, {23, 16, GAME_TETRIS},
    {28, 2, GAME_FLAPPY}, {28, 16, GAME_BRIQUES},
    {33, 9, GAME_REGLAGES},   /* seuls et centrés sur la dernière rangée */
};

static const tile_t tiles_filou[] =
{
    {13, 2, GAME_SNAKE},  {13, 16, GAME_PONG},
    {18, 2, GAME_2048},   {18, 16, GAME_PUISSANCE4},
    {23, 2, GAME_ROCKET}, {23, 16, GAME_TETRIS},
    {28, 2, GAME_FLAPPY}, {28, 16, GAME_BRIQUES},
    {33, 2, GAME_FILOU},  {33, 16, GAME_REGLAGES},
};

const menu_layout_t menu_base  = {grid_base,  tiles_base,  sizeof tiles_base / sizeof tiles_base[0],   38};
const menu_layout_t menu_avec_filou = {grid_filou, tiles_filou, sizeof tiles_filou / sizeof tiles_filou[0], 38};
