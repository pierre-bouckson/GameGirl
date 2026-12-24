/* Casse-brique : boucles du jeu, entrées, sons, record et niveau atteint.
 * Organisation du code dans bq_game.h. */

#include "main.h"
#include "buzzer.h"
#include "easy.h"
#include "gfx.h"
#include "input.h"
#include "storage.h"
#include "briques.h"
#include "bq_game.h"

extern volatile uint8_t button_pressed;   /* main.c : front montant de A */

#define PAD_DEADZONE 250   /* zone morte autour du centre (valeur ADC) */
#define STEPS_MAX    5     /* pas rattrapés au plus par image */
#define LOCK_STEPS   30    /* un appui de fin de partie ne passe pas l'écran de fin */

static bq_game_t game;

static const note_t SND_BOOM[]   = {{700, 30}, {450, 40}, {300, 70}, {0, 0}};
static const note_t SND_TRAP[]   = {{600, 60}, {420, 110}, {0, 0}};
static const note_t SND_PORTAL[] = {{1200, 25}, {1800, 25}, {2600, 35}, {0, 0}};

/* ---- Entrées ------------------------------------------------------------- */

/* Vitesse de la raquette, -1..1 : courbe expo comme Pong */
static float read_steer(void)
{
    uint16_t raw = joy_raw_y();
    int v = (int)raw - JOY_CENTER;
    int dir = v > 0 ? 1 : -1;
    if (v * dir < PAD_DEADZONE || dir == joy_rebound_y())
        return 0.0f;
    return ((int)joy_expo(raw) - JOY_CENTER) / (float)JOY_CENTER;
}

/* Appui sur A depuis le dernier appel */
static bool a_pressed(void)
{
    bool p = button_pressed;
    button_pressed = 0;
    return p;
}

/* Appui sur B (front montant) */
static bool b_was;
static bool b_pressed(void)
{
    bool now = button_b(), edge = now && !b_was;
    b_was = now;
    return edge;
}

/* ---- Temps : pas fixes de 1/60 s ----------------------------------------- */

static uint32_t clock_last, clock_acc;

static void clock_reset(void)
{
    clock_last = HAL_GetTick();
    clock_acc = 0;
}

static int clock_steps(void)
{
    uint32_t now = HAL_GetTick();
    clock_acc += (now - clock_last) * 60;
    clock_last = now;
    uint32_t n = clock_acc / 1000;
    clock_acc %= 1000;
    return n > STEPS_MAX ? STEPS_MAX : (int)n;   /* après un message plein écran : pas de saut */
}

/* ---- Sauvegardes ----------------------------------------------------------- */

static uint32_t best_read(void)
{
    uint32_t v = storage_get(STORAGE_BEST_BRIQUES);
    return v == STORAGE_EMPTY ? 0 : v;
}

/* Dernier niveau atteint (0 = le premier) : on peut repartir de n'importe
 * quel niveau jusqu'à lui. Vaut aussi en mode facile. */
static int unlocked_read(void)
{
    uint32_t v = storage_get(STORAGE_BRIQUES_LEVEL);
    return v < (uint32_t)bq_nb_levels ? (int)v : 0;
}

/* ---- Écrans ---------------------------------------------------------------- */

static void play_sounds(uint32_t ev)
{
    if (ev & BQ_EV_CLEAR)
        buzzer_play(SND_WIN);
    else if (ev & BQ_EV_LOST)
        buzzer_play(SND_LOSE);
    else if (ev & BQ_EV_BOOM)
        buzzer_play(SND_BOOM);
    else if (ev & BQ_EV_TRAP)
        buzzer_play(SND_TRAP);
    else if (ev & BQ_EV_BONUS)
        buzzer_play(SND_POINT);
    else if (ev & BQ_EV_PORTAL)
        buzzer_play(SND_PORTAL);
    else if (ev & BQ_EV_BOSS)
        buzzer_tone(500, 60);
    else if (ev & BQ_EV_BRICK)
        buzzer_tone(1300 + 130 * game.combo, 25);   /* monte avec la série */
    else if (ev & BQ_EV_HARD)
        buzzer_tone(900, 20);
    else if (ev & BQ_EV_LASER)
        buzzer_tone(3000, 12);
    else if (ev & BQ_EV_PAD)
        buzzer_play(SND_HIT);
    else if (ev & BQ_EV_WALL)
        buzzer_tone(1100, 10);
}

/* Choix du niveau. Vrai : jouer ; faux : retour au menu */
static bool title_screen(int *level)
{
    int unlocked = unlocked_read(), t = 0;
    uint32_t best = best_read();

    if (*level > unlocked)
        *level = unlocked;
    button_pressed = 0;
    b_was = true;      /* B déjà tenu en arrivant : ignoré */
    new_selection();   /* oublie l'inclinaison qui a servi dans le menu */
    clock_reset();
    while (1)
    {
        t += clock_steps();
        if (new_selection())
        {
            int next = *level + selection_joy().y;
            if (selection_joy().y != 0 && next >= 0 && next <= unlocked)
            {
                *level = next;
                buzzer_play(SND_MOVE);
            }
        }
        bd_title(*level, unlocked, best, easy_mode(), t);
        gfx_present();
        if (b_pressed())
            return false;
        if (a_pressed())
        {
            buzzer_play(SND_SELECT);
            return true;
        }
    }
}

/* Une partie et son écran de fin. Vrai : rejouer à partir de *level */
static bool play(int *level)
{
    uint32_t best = best_read();
    bool record = false;

    bq_start(&game, *level, easy_mode(), HAL_GetTick());   /* l'instant de l'appui sert de hasard */
    button_pressed = 0;
    clock_reset();
    while (1)
    {
        /* L'appui n'est consommé que si un pas de jeu le voit */
        for (int n = clock_steps(); n > 0 && game.state != BQ_OVER; n--)
        {
            bq_step(&game, read_steer(), a_pressed(), button_a());
            play_sounds(game.events);

            if (game.events & BQ_EV_CLEAR && game.level + 1 < bq_nb_levels &&
                game.level + 1 > unlocked_read())
                storage_set(STORAGE_BRIQUES_LEVEL, (uint32_t)game.level + 1);
            if (game.events & BQ_EV_OVER && !game.easy && game.score > best)
            {
                record = true;
                best = game.score;
                storage_set(STORAGE_BEST_BRIQUES, best);
                buzzer_play(SND_WIN);
            }
        }

        if (game.state != BQ_OVER)
        {
            bd_game(&game);
            gfx_present();
            continue;
        }

        /* Fin de partie : l'image ne bouge plus */
        bd_game_over(&game, best, record);
        gfx_present();
        HAL_Delay(LOCK_STEPS * 1000 / 60);
        button_pressed = 0;
        b_was = true;
        while (1)
        {
            HAL_Delay(5);   /* HAL_Delay : START reste actif */
            *level = game.level % bq_nb_levels;
            if (b_pressed())
                return false;
            if (a_pressed())
            {
                buzzer_play(SND_SELECT);
                return true;
            }
        }
    }
}

void menu_briques(void)
{
    int level = unlocked_read();   /* reprend au dernier niveau atteint */
    while (title_screen(&level))
        while (play(&level))
            ;
    button_pressed = 0;
}
