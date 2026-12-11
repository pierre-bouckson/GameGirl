#include <stdio.h>
#include "buzzer.h"
#include <string.h>
#include "main.h"
#include "display.h"
#include "font8x8.h"
#include "input.h"
#include "rocket.h"
#include "easy.h"

/* Port du jeu exam2_stm32 : la version d'origine dessinait dans un terminal
 * (1 ligne de route en haut, puis scroll vers le bas). On garde le même
 * écran de caractères, émulé ici puis dessiné sur le LCD. */

/* Géométrie du jeu d'origine */
#define SCREEN_W   64       /* largeur de la piste en colonnes */
#define CAR_ROW    30       /* ligne de la fusée (1 = haut du terminal) */
#define ADC_MAX    4095     /* pleine échelle de l'ADC 12 bits */

/* Période d'une image : TIM6 à 45 ms, 10 ms quand le bouton est maintenu */
#define PERIOD_MS        45
#define PERIOD_BOOST_MS  10

/* Pilotage : l'inclinaison du joystick donne la vitesse de la fusée, et non
 * plus sa position (une position absolue faisait sauter la fusée de plusieurs
 * colonnes au moindre geste, et le bruit de l'ADC la faisait trembler).
 * Vitesse en colonnes par ligne de défilement : 0,75 suffit déjà pour suivre
 * tout le circuit, le maximum laisse de la marge pour rattraper un écart. */
#define STEER_DEADZONE   350     /* zone morte autour du centre (valeur ADC) */
#define STEER_MAX_SPEED  1.5f    /* colonnes par ligne, joystick à fond */
#define EASY_MAX_SPEED   1.2f

/* Mode facile : défilement plus lent et route élargie de chaque côté */
#define EASY_PERIOD_MS   70
#define EASY_WIDEN       5      /* colonnes ajoutées de chaque côté de la route */

/* Rendu LCD : 64 colonnes de 3 px = 192 px, le score à droite */
#define CELL_W     3
#define CELL_H     FONT_H
#define TERM_ROWS  (LCD_H / CELL_H)              /* 40 lignes */
#define SCORE_X    (SCREEN_W * CELL_W + 4)

#define ROAD_COLOR  COLOR_WHITE                  /* ANSI 1;37 */
#define CAR_COLOR   RGB565(80, 120, 255)         /* ANSI 1;34 */
#define SCORE_BG    RGB565(200, 0, 0)            /* ANSI 41 */
#define OVER_COLOR  RGB565(255, 60, 60)          /* ANSI 1;31 */

/* Définis dans main.c : DMA de l'ADC joystick et flag levé par l'EXTI0 (PA0) */
extern volatile uint8_t button_pressed;

typedef struct
{
    char c;
    uint16_t fg;
} term_cell_t;

/* Écran du terminal : [0] = ligne du haut */
static term_cell_t term[TERM_ROWS][SCREEN_W];

static int widen;   /* élargissement de la route : 0, ou EASY_WIDEN en mode facile */

/* Bords de la route à la ligne idx du circuit, élargis en mode facile */
static int edge_left(uint32_t idx)
{
    int e = rocket_edges[idx][0] - widen;
    return (e < 1) ? 1 : e;
}

static int edge_right(uint32_t idx)
{
    int e = rocket_edges[idx][1] + widen;
    return (e > SCREEN_W - 1) ? SCREEN_W - 1 : e;
}

/* Vitesse de la fusée (colonnes par ligne) selon l'inclinaison de l'axe Y.
 * Courbe quadratique : les petits mouvements donnent des corrections fines. */
static float steer_speed(float max_speed)
{
    int v = (int)joy_raw_y() - JOY_CENTER;
    int d = v > 0 ? 1 : -1;

    /* Rebond du ressort au relâchement : ignoré, comme le demande input.h */
    if (v == 0 || d == joy_rebound_y())
        return 0.0f;

    int mag = v > 0 ? v : -v;
    if (mag <= STEER_DEADZONE)
        return 0.0f;

    float half = (v > 0) ? (JOY_MAX - JOY_CENTER) : JOY_CENTER;
    float n = (float)(mag - STEER_DEADZONE) / (half - STEER_DEADZONE);
    if (n > 1.0f)
        n = 1.0f;
    return d * max_speed * n * n;
}

static void term_clear(void)
{
    for (int r = 0; r < TERM_ROWS; r++)
        for (int c = 0; c < SCREEN_W; c++)
            term[r][c] = (term_cell_t){' ', COLOR_BLACK};
}

/* Équivalent de "\e[1T" : tout descend d'une ligne, la ligne du haut est vide */
static void term_scroll_down(void)
{
    memmove(&term[1], &term[0], sizeof(term) - sizeof(term[0]));
    for (int c = 0; c < SCREEN_W; c++)
        term[0][c] = (term_cell_t){' ', COLOR_BLACK};
}

static void fill_rect(int x, int y, int w, int h, uint16_t color)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            display_draw_pixel(x + i, y + j, color);
}

/* Dessine l'écran du terminal et le score dans le back buffer (sans swap) */
static void render(uint32_t score)
{
    display_clear(COLOR_BLACK);

    for (int r = 0; r < TERM_ROWS; r++)
    {
        for (int c = 0; c < SCREEN_W; c++)
        {
            term_cell_t cell = term[r][c];
            int x = c * CELL_W;
            int y = r * CELL_H;

            /* Une colonne fait 3 px : chaque caractère devient un motif plein */
            if (cell.c == '-')
                fill_rect(x, y + CELL_H / 2, CELL_W, 1, cell.fg);
            else if (cell.c != ' ')
                fill_rect(x, y, CELL_W, CELL_H, cell.fg);
        }
    }

    char text[12];
    snprintf(text, sizeof(text), "%lu", (unsigned long)score);
    display_draw_string(SCORE_X, 0, text, COLOR_WHITE, SCORE_BG);
}

/* Attend que le bouton soit relâché puis efface les rebonds */
static void consume_button(void)
{
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET);
    HAL_Delay(50);
    button_pressed = 0;
}

static void game_over(uint32_t score)
{
    /* Même cadre que "\e[20;32H" dans le terminal, centré sur la piste */
    const int x = (SCREEN_W * CELL_W - 13 * FONT_W) / 2;
    const int y = 19 * CELL_H;

    render(score);
    display_draw_string(x, y,              "#############", OVER_COLOR, COLOR_BLACK);
    display_draw_string(x, y + CELL_H,     "##GAME OVER##", OVER_COLOR, COLOR_BLACK);
    display_draw_string(x, y + 2 * CELL_H, "#############", OVER_COLOR, COLOR_BLACK);
    display_draw_string(x, y + 4 * CELL_H, "bouton : menu", COLOR_GRAY, COLOR_BLACK);
    display_swap();

    /* Le bouton a pu servir au boost pendant la partie : on attend un nouvel appui */
    consume_button();
    while (!button_pressed) HAL_Delay(1);   /* HAL_Delay : START reste actif */
    consume_button();
}

void menu_rocket(void)
{
    uint32_t j = 0;
    uint8_t coef = 1;
    uint32_t base_period = easy_mode() ? EASY_PERIOD_MS : PERIOD_MS;
    uint32_t period = base_period;
    uint32_t last_tick;

    widen = easy_mode() ? EASY_WIDEN : 0;
    float max_speed = easy_mode() ? EASY_MAX_SPEED : STEER_MAX_SPEED;
    float rocket_x = SCREEN_W / 2;   /* position en colonnes, part du centre */

    consume_button();
    term_clear();
    last_tick = HAL_GetTick();

    while (1)
    {
        while (HAL_GetTick() - last_tick < period);
        last_tick = HAL_GetTick();

        /* Ligne de route : '#' hors des bords, '-' une fois le circuit fini */
        uint32_t idx = (j < ROCKET_TRACK_LEN) ? j : (ROCKET_TRACK_LEN - 1);
        for (int i = 0; i < SCREEN_W; i++)
        {
            char c = (i < edge_left(idx) || i >= edge_right(idx)) ? '#' : ' ';
            if (j >= ROCKET_TRACK_LEN)
                c = '-';
            term[0][i] = (term_cell_t){c, ROAD_COLOR};
        }
        term_scroll_down();

        j++;
        uint32_t score = j * coef;

        /* L'axe Y du joystick fait glisser la fusée à gauche / à droite */
        rocket_x += steer_speed(max_speed);
        if (rocket_x < 0.0f)
            rocket_x = 0.0f;
        if (rocket_x > SCREEN_W - 1)
            rocket_x = SCREEN_W - 1;
        uint16_t x_position = (uint16_t)(rocket_x + 0.5f);

        /* Collision, une fois la fusée entrée sur le circuit */
        if (j > CAR_ROW)
        {
            uint32_t coll = j - CAR_ROW;
            if (coll >= ROCKET_TRACK_LEN)
                coll = ROCKET_TRACK_LEN - 1;

            if (!(x_position > edge_left(coll) && x_position < edge_right(coll)))
            {
                buzzer_play(SND_LOSE);
                game_over(score);
                return;
            }
        }

        /* La fusée n'est pas effacée : le scroll laisse sa traînée derrière elle */
        term[CAR_ROW - 1][x_position] = (term_cell_t){'I', CAR_COLOR};

        render(score);
        display_swap();

        /* Boost tant que le bouton est maintenu : jeu plus rapide, score x2 */
        if (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET)
        {
            period = PERIOD_BOOST_MS;
            coef = 2;
        }
        else
        {
            period = base_period;
            coef = 1;
        }
    }
}
