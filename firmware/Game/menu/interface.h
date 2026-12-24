#ifndef __INTERFACE_H
#define __INTERFACE_H

#include "display.h"
#include "font8x8.h"

#define MENU_ROWS (LCD_H / FONT_H)   /* 40 lignes */
#define MENU_COLS (LCD_W / FONT_W)   /* 30 colonnes */

/* Zones communes aux deux grilles du menu (en cases) */
#define TITLE_FIRST_ROW 1    /* "GAME" lignes 1-5, "GIRL" lignes 7-11 */
#define TITLE_LAST_ROW  11
#define TITLE_LETTER_H  5

/* Pourcentage de batterie, écrit par-dessus le cadre du haut (" 100% " = 6 cases) */
#define BATTERY_ROW     0
#define BATTERY_COL     22

/* Badge " FACILE " du mode facile, sur le cadre du haut à gauche (8 cases) */
#define EASY_ROW        0
#define EASY_COL        2

/* Tuiles des jeux : cadres de 12 x 5 cases, positions dans menu_layout_t. Deux
 * rangées peuvent partager une ligne de cadre (menu avec Filou) */
#define TILE_W          12
#define TILE_H          5
#define TILE_ICON_FIRST 1    /* lignes de l'icône, relatives à la tuile */
#define TILE_ICON_LAST  2
#define TILE_NAME_ROW   3    /* ligne du nom, relative à la tuile */

typedef enum
{
    GAME_SNAKE,
    GAME_PONG,
    GAME_2048,
    GAME_PUISSANCE4,
    GAME_ROCKET,
    GAME_TETRIS,
    GAME_FLAPPY,
    GAME_BRIQUES,
    GAME_PACMAN,
    GAME_FILOU,      /* caché tant que le code PIN n'a pas été tapé */
    GAME_REGLAGES,   /* pas un jeu : écran des réglages */
    GAME_COUNT
} game_id_t;

typedef struct
{
    uint8_t row;   /* case du coin haut-gauche */
    uint8_t col;
    uint8_t game;  /* game_id_t */
} tile_t;

/* Mise en page complète du menu */
typedef struct
{
    const char (*grid)[MENU_COLS + 1];   /* MENU_ROWS lignes, +1 pour le '\0' */
    const tile_t *tiles;
    uint8_t nb_tiles;
    uint8_t hint_row;                    /* ligne de l'aide du joystick */
} menu_layout_t;

extern const menu_layout_t menu_base;         /* sans Filou */
extern const menu_layout_t menu_avec_filou;   /* Filou débloqué */

#endif /* __INTERFACE_H */
