/* Rocket Space : boucles du jeu, entrées, sons et record. Adapté du projet
 * exam2_stm32 (route de caractères qui défilait dans un terminal) : même
 * principe, voir rocket_game.h pour l'organisation du code. */

#include "main.h"
#include "buzzer.h"
#include "easy.h"
#include "gfx.h"
#include "input.h"
#include "storage.h"
#include "rocket.h"
#include "rocket_game.h"

extern volatile uint8_t button_pressed;   /* main.c : front montant de A */

#define STEER_DEADZONE 350    /* zone morte autour du centre (valeur ADC) */
#define STEPS_MAX      5      /* pas rattrapés au plus par image */
#define DEAD_STEPS     75     /* explosion avant l'écran de fin */
#define LOCK_STEPS     30     /* A tenu pour le boost ne passe pas l'écran de fin */

static rk_game_t game CCM_BSS;   /* remis à zéro par rk_start() */

static const note_t SND_BOOST[]  = {{900, 25}, {1200, 25}, {1600, 25}, {2100, 35}, {0, 0}};
static const note_t SND_SHIELD[] = {{1568, 60}, {2093, 60}, {3136, 110}, {0, 0}};
static const note_t SND_SHOCK[]  = {{900, 40}, {600, 50}, {400, 80}, {0, 0}};
static const note_t SND_SECTOR[] = {{1319, 70}, {1760, 70}, {2217, 70}, {2637, 160}, {0, 0}};
static const note_t SND_CRASH[]  = {{1400, 40}, {1000, 50}, {700, 60}, {500, 80}, {350, 120}, {250, 260}, {0, 0}};

/* ---- Entrées ------------------------------------------------------------- */

/* Inclinaison du stick, -1..1. Courbe quadratique : les petits gestes donnent
 * des corrections fines. */
static float read_steer(void)
{
    int v = (int)joy_raw_y() - JOY_CENTER;
    int dir = v > 0 ? 1 : -1;
    int mag = v > 0 ? v : -v;

    /* rebond du ressort au relâchement : ignoré, comme le demande input.h */
    if (mag <= STEER_DEADZONE || dir == joy_rebound_y())
        return 0.0f;
    float half = (v > 0) ? (JOY_MAX - JOY_CENTER) : JOY_CENTER;
    float n = (float)(mag - STEER_DEADZONE) / (half - STEER_DEADZONE);
    if (n > 1.0f)
        n = 1.0f;
    return dir * n * n;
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
    uint32_t v = storage_get(STORAGE_BEST_ROCKET);
    return v == STORAGE_EMPTY ? 0 : v;
}

/* ---- Écrans -------------------------------------------------------------- */

static void play_sounds(uint32_t ev)
{
    if (ev & RK_EV_DEAD)
        buzzer_play(SND_CRASH);
    else if (ev & RK_EV_HIT)
        buzzer_play(SND_SHOCK);
    else if (ev & RK_EV_SHIELD)
        buzzer_play(SND_SHIELD);
    else if (ev & RK_EV_SECTOR)
        buzzer_play(SND_SECTOR);
    else if (ev & RK_EV_CRYSTAL)
        buzzer_tone(1800 + 180 * game.chain, 35);   /* monte avec la série */
    else if (ev & RK_EV_BOOST)
        buzzer_play(SND_BOOST);
}

/* Vrai : jouer ; faux : retour au menu */
static bool title_screen(void)
{
    uint32_t best = best_read();
    rk_start(&game, easy_mode(), true);
    button_pressed = 0;
    b_was = true;   /* B déjà tenu en arrivant : ignoré */
    clock_reset();
    while (1)
    {
        for (int n = clock_steps(); n > 0; n--)
            rk_step(&game, 0.0f, false);
        rd_title(&game, best);
        gfx_present();
        if (b_pressed())
            return false;
        if (button_pressed)
        {
            buzzer_play(SND_SELECT);
            return true;
        }
    }
}

/* Une partie et son écran de fin. Vrai : rejouer */
static bool play(void)
{
    uint32_t best = best_read();
    bool record = false, over = false;
    bool armed = false;   /* A a servi à lancer la partie : boost après l'avoir lâché */

    rk_start(&game, easy_mode(), false);
    clock_reset();
    while (1)
    {
        if (!button_a())
            armed = true;
        for (int n = clock_steps(); n > 0; n--)
        {
            rk_step(&game, read_steer(), armed && button_a());
            play_sounds(game.events);
        }

        if (game.state == RK_DEAD && game.state_t >= DEAD_STEPS && !over)
        {
            over = true;
            uint32_t score = rk_score(&game);
            record = !game.easy && score > best;
            if (record)
            {
                best = score;
                storage_set(STORAGE_BEST_ROCKET, score);
                buzzer_play(SND_WIN);
            }
        }
        if (over)
            rd_game_over(&game, best, record);
        else
            rd_game(&game, best);
        gfx_present();

        bool b = b_pressed();
        if (game.state != RK_DEAD || game.state_t < DEAD_STEPS + LOCK_STEPS)
        {
            button_pressed = 0;
            continue;
        }
        if (b)
            return false;
        if (button_pressed)
        {
            buzzer_play(SND_SELECT);
            return true;
        }
    }
}

void menu_rocket(void)
{
    rd_init();
    if (title_screen())
        while (play())
            ;
    buzzer_play(SND_BACK);
    button_pressed = 0;
}
