/* Pacman : boucles du jeu, entrées, sons et record. Organisation du code dans
 * pm_game.h. */

#include "main.h"
#include "buzzer.h"
#include "easy.h"
#include "gfx.h"
#include "input.h"
#include "storage.h"
#include "pacman.h"
#include "pm_game.h"

extern volatile uint8_t button_pressed;   /* main.c : front montant de A */

#define STEPS_MAX    5     /* pas rattrapés au plus par image */
#define LOCK_MS      500   /* un appui de fin de partie ne passe pas l'écran de fin */

static pm_game_t game;

static const note_t SND_READY[] = {{1047, 90}, {1319, 90}, {1568, 90}, {2093, 120}, {1568, 90}, {2093, 220}, {0, 0}};
static const note_t SND_POWER[] = {{800, 40}, {1100, 40}, {1500, 40}, {2000, 60}, {0, 0}};
static const note_t SND_GHOST[] = {{1200, 40}, {1600, 40}, {2100, 40}, {2800, 80}, {0, 0}};
static const note_t SND_DEAD[]  = {{1800, 90}, {1500, 90}, {1250, 90}, {1000, 90}, {800, 100}, {600, 120}, {400, 220}, {0, 0}};

/* ---- Entrées ------------------------------------------------------------- */

/* Avec l'orientation du joystick, X = 1 est le haut et Y = 1 la droite */
static pm_dir_t read_dir(void)
{
    joy_mv_t mv = selection_joy();
    if (mv.x != 0)
        return mv.x == 1 ? PM_UP : PM_DOWN;
    if (mv.y != 0)
        return mv.y == 1 ? PM_RIGHT : PM_LEFT;
    return PM_NONE;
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

/* ---- Record -------------------------------------------------------------- */

static uint32_t best_read(void)
{
    uint32_t v = storage_get(STORAGE_BEST_PACMAN);
    return v == STORAGE_EMPTY ? 0 : v;
}

/* ---- Écrans -------------------------------------------------------------- */

static void play_sounds(uint32_t ev)
{
    static bool high;
    if (ev & PM_EV_DEAD)
        buzzer_play(SND_DEAD);
    else if (ev & PM_EV_CLEAR)
        buzzer_play(SND_WIN);
    else if (ev & PM_EV_LIFE)
        buzzer_play(SND_READY);
    else if (ev & PM_EV_GHOST)
        buzzer_play(SND_GHOST);
    else if (ev & PM_EV_FRUIT)
        buzzer_play(SND_POINT);
    else if (ev & PM_EV_POWER)
        buzzer_play(SND_POWER);
    else if (ev & PM_EV_DOT && !buzzer_playing())   /* deux notes qui alternent */
    {
        high = !high;
        buzzer_tone(high ? 1000 : 750, 35);
    }
}

/* Vrai : jouer ; faux : retour au menu */
static bool title_screen(void)
{
    uint32_t best = best_read();
    int t = 0;
    button_pressed = 0;
    b_was = true;   /* B déjà tenu en arrivant : ignoré */
    clock_reset();
    while (1)
    {
        t += clock_steps();
        pd_title(best, easy_mode(), t);
        gfx_present();
        if (b_pressed())
            return false;
        if (button_pressed)
            return true;
    }
}

/* Une partie et son écran de fin. Vrai : rejouer */
static bool play(void)
{
    uint32_t best = best_read();
    bool record = false;

    pm_start(&game, easy_mode(), HAL_GetTick());
    buzzer_play(SND_READY);
    clock_reset();
    while (game.state != PM_OVER)
    {
        for (int n = clock_steps(); n > 0 && game.state != PM_OVER; n--)
        {
            pm_step(&game, read_dir());
            play_sounds(game.events);
        }
        pd_game(&game, best);
        gfx_present();
    }

    if (!game.easy && game.score > best)
    {
        record = true;
        best = game.score;
        storage_set(STORAGE_BEST_PACMAN, best);
        buzzer_play(SND_WIN);
    }
    pd_game_over(&game, best, record);
    gfx_present();
    HAL_Delay(LOCK_MS);
    button_pressed = 0;
    b_was = true;
    while (!button_pressed)
    {
        HAL_Delay(5);   /* HAL_Delay : START reste actif */
        if (b_pressed())
            return false;
    }
    return true;
}

void menu_pacman(void)
{
    if (title_screen())
        while (play())
            ;
    button_pressed = 0;
}
