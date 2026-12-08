/* Turbo Kart : boucles des écrans (titre, circuit, pilote, course), commandes,
 * sons et records. La simulation est dans kart_sim.c, le rendu de la course
 * dans kart_draw.c, les écrans de menu dans kart_ui.c, le moteur graphique
 * dans Engine/ (gfx, mode7). */
#pragma GCC optimize("O2")

#include <math.h>
#include <string.h>
#include "main.h"
#include "kart.h"
#include "kart_game.h"
#include "gfx.h"
#include "input.h"
#include "buzzer.h"
#include "easy.h"
#include "storage.h"

extern volatile uint8_t button_pressed;   /* main.c : front montant de A */

static race_t race CCM_BSS;   /* remis à zéro par kr_init() */

/* ---- Sons -------------------------------------------------------------------- */

static const note_t SND_K_BEEP[]  = {{880, 160}, {0, 0}};
static const note_t SND_K_GO[]    = {{1760, 500}, {0, 0}};
static const note_t SND_K_LAP[]   = {{1568, 70}, {2093, 140}, {0, 0}};
static const note_t SND_K_FINAL[] = {{1568, 90}, {1568, 90}, {2093, 90}, {2637, 240}, {0, 0}};
static const note_t SND_K_BOOST[] = {{900, 25}, {1200, 25}, {1600, 25}, {2100, 45}, {0, 0}};
static const note_t SND_K_DRIFT[] = {{2600, 18}, {0, 0}};
static const note_t SND_K_HOP[]   = {{1300, 14}, {0, 0}};
static const note_t SND_K_WRONG[] = {{620, 140}, {440, 200}, {0, 0}};

static void race_sounds(uint32_t ev, int rank)
{
    /* du plus important au moins important ; les petits bruits ne coupent pas
     * une mélodie en cours */
    if (ev & EV_FINISH)          buzzer_play(rank <= 3 ? SND_WIN : SND_LOSE);
    else if (ev & EV_GO)         buzzer_play(SND_K_GO);
    else if (ev & EV_BEEP)       buzzer_play(SND_K_BEEP);
    else if (ev & EV_FINAL_LAP)  buzzer_play(SND_K_FINAL);
    else if (ev & EV_LAP)        buzzer_play(SND_K_LAP);
    else if (ev & EV_WRONG_WAY)  buzzer_play(SND_K_WRONG);
    else if (ev & EV_BOOST)      buzzer_play(SND_K_BOOST);
    else if (ev & EV_BUMP)       buzzer_play(SND_HIT);
    else if (buzzer_playing())   return;
    else if (ev & EV_DRIFT_LVL)  buzzer_play(SND_K_DRIFT);
    else if (ev & EV_HOP)        buzzer_play(SND_K_HOP);
}

/* ---- Commandes ----------------------------------------------------------------- */

/* Volant : axe Y du joystick (1 = droite), zone morte puis courbe douce */
static float steer_axis(void)
{
    float v = ((float)joy_raw_y() - JOY_CENTER) / (JOY_MAX - JOY_CENTER);
    const float dz = 0.12f;
    if (v > -dz && v < dz)
        return 0;
    v = (v > 0 ? v - dz : v + dz) / (1 - dz);
    if (v > 1) v = 1;
    if (v < -1) v = -1;
    return 0.45f * v + 0.55f * v * v * v;
}

static int stick_up(void)   { return joy_raw_x() > JOY_CENTER + 1000; }
static int stick_down(void) { return joy_raw_x() < JOY_CENTER - 1000; }

/* Appui sur A depuis le dernier appel (front relevé par l'EXTI0) */
static int press_a(void)
{
    if (!button_pressed)
        return 0;
    button_pressed = 0;
    return 1;
}

/* Front montant de B */
static int press_b(void)
{
    static int prev = 1;
    int b = button_b();
    int edge = b && !prev;
    prev = b;
    return edge;
}

/* ---- Horloge de la simulation ----------------------------------------------------
 * Pas fixes de 1/60 s rattrapés selon le temps réel : la course a la même
 * vitesse quel que soit le nombre d'images par seconde. */
static uint32_t clock_last, clock_acc;

static void clock_reset(void)
{
    clock_last = HAL_GetTick();
    clock_acc = 0;
}

/* Nombre de pas à faire maintenant (au plus 4, pour ne pas s'emballer) */
static int clock_steps(void)
{
    uint32_t now = HAL_GetTick();
    clock_acc += (now - clock_last) * 3;   /* en tiers de ms : 1 pas = 50 */
    clock_last = now;
    int n = 0;
    while (clock_acc >= 50 && n < 4) { clock_acc -= 50; n++; }
    if (clock_acc > 200) clock_acc = 0;
    return n;
}

/* Images par seconde en bas à droite (mise au point) */
#define KART_SHOW_FPS 0

static void present(void)
{
#if KART_SHOW_FPS
    static uint32_t t0, frames, fps;
    char buf[8];
    frames++;
    if (HAL_GetTick() - t0 >= 1000) { fps = frames; frames = 0; t0 = HAL_GetTick(); }
    buf[0] = '0' + fps / 10 % 10; buf[1] = '0' + fps % 10; buf[2] = 0;
    gfx_text(GFX_W - 20, GFX_H - 12, buf, 1, 0xFFFF, 0xFFFF, 0);
#endif
    gfx_present();
}

/* ---- Records ------------------------------------------------------------------------ */

static uint32_t best_ms(int track)
{
    return storage_get(track ? STORAGE_BEST_KART_T2 : STORAGE_BEST_KART_T1);
}

/* ---- Course de démonstration en fond des menus --------------------------------------- */

static int demo_track = -1;

static void demo_start(int track)
{
    demo_track = track;
    kd_init(track);
    kr_init(&race, track, -1, 0);
    clock_reset();
}

static void demo_frame(void)
{
    kinput_t none = {0};
    int n = clock_steps();
    for (int i = 0; i < n; i++)
    {
        kr_step(&race, &none);
        /* la caméra change de kart toutes les 7 s */
        if (race.state_steps % (7 * KART_HZ) == 0)
            race.focus = (race.focus + 1) % KART_NB_DRIVERS;
    }
    m7_cam_t cam;
    kr_camera(&race, &cam);
    kd_scene(&race, &cam);
}

/* ---- Écrans -------------------------------------------------------------------------- */

static void title_screen(void)
{
    if (demo_track < 0)
        demo_start(0);
    uint32_t t0 = HAL_GetTick();
    button_pressed = 0;
    while (1)
    {
        demo_frame();
        uint32_t t = HAL_GetTick() - t0;
        if (t > 24000)   /* alterne les circuits en fond */
        {
            demo_start(demo_track ^ 1);
            t0 = HAL_GetTick();
        }
        ku_title(t, easy_mode());
        present();
        if (press_a())
        {
            buzzer_play(SND_SELECT);
            return;
        }
    }
}

static int track_select(int track)
{
    if (demo_track != track)
        demo_start(track);
    button_pressed = 0;
    new_selection();
    while (1)
    {
        demo_frame();
        ku_track_select(track, best_ms(track), easy_mode(), HAL_GetTick());
        present();

        if (new_selection() && selection_joy().y != 0)
        {
            track = (track + 1) % KART_NB_TRACKS;
            demo_start(track);
            buzzer_play(SND_MOVE);
        }
        if (press_a())
        {
            buzzer_play(SND_SELECT);
            return track;
        }
        if (press_b())
        {
            buzzer_play(SND_BACK);
            return -1;
        }
    }
}

static int driver_select(int sel)
{
    button_pressed = 0;
    new_selection();
    uint32_t t0 = HAL_GetTick();
    while (1)
    {
        ku_driver_select(sel, (HAL_GetTick() - t0) / 1000.0f);
        present();

        if (new_selection())
        {
            joy_mv_t j = selection_joy();
            int c = sel % 3, r = sel / 3;
            if (j.y) c = (c + j.y + 3) % 3;
            if (j.x) r ^= 1;
            sel = r * 3 + c;
            buzzer_play(SND_MOVE);
        }
        if (press_a())
        {
            buzzer_play(SND_SELECT);
            return sel;
        }
        if (press_b())
        {
            buzzer_play(SND_BACK);
            return -1;
        }
    }
}

static void race_loop(int track, int driver)
{
    int easy = easy_mode();
    kd_init(track);
    kr_init(&race, track, driver, easy);
    demo_track = -1;   /* la démo sera relancée au retour dans les menus */
    clock_reset();
    int record = 0, saved = 0;

    while (1)
    {
        kinput_t in = {0};
        in.steer = steer_axis();
        in.brake = stick_down();
        in.accel = !in.brake && (button_a() || stick_up() || easy);   /* facile : accélère tout seul */
        in.drift = button_b();

        int n = clock_steps();
        for (int i = 0; i < n; i++)
        {
            kr_step(&race, &in);
            race_sounds(race.events, race.k[race.player].rank);
        }

        const kart_t *p = &race.k[race.player];
        if (race.state == RS_FINISH && !saved)
        {
            saved = 1;
            uint32_t ms = p->finish_steps * 1000 / KART_HZ;
            if (!easy && ms < best_ms(track))
            {
                storage_set(track ? STORAGE_BEST_KART_T2 : STORAGE_BEST_KART_T1, ms);
                record = 1;
            }
            clock_reset();   /* l'écriture en flash a pu prendre du temps */
        }

        m7_cam_t cam;
        kr_camera(&race, &cam);
        kd_scene(&race, &cam);
        int show_results = race.state == RS_FINISH && race.state_steps > 3 * KART_HZ;
        if (show_results)
            ku_results(&race, record, HAL_GetTick());
        else
            kd_hud(&race);
        present();

        if (!show_results)
            button_pressed = 0;   /* A sert d'accélérateur pendant la course */
        else if (press_a())
        {
            buzzer_play(SND_SELECT);
            return;
        }
    }
}

void menu_kart(void)
{
    int track = 0, driver = 0;
    demo_track = -1;
    while (1)
    {
        title_screen();
        while (1)
        {
            int t = track_select(track);
            if (t < 0)
                break;
            track = t;
            int d = driver_select(driver);
            if (d < 0)
                continue;
            driver = d;
            race_loop(track, driver);
        }
    }
}
