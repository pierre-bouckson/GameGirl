/* Filou : boucles des écrans (titre, choix du niveau, partie, fin), commandes,
 * sons, records et niveaux débloqués. La simulation est dans filou_sim.c, le
 * rendu dans filou_draw.c, les dessins dans filou_art.c, les niveaux dans
 * filou_levels.c. */
#pragma GCC optimize("O2")

#include <string.h>
#include "main.h"
#include "filou.h"
#include "filou_game.h"
#include "gfx.h"
#include "input.h"
#include "buzzer.h"
#include "easy.h"
#include "storage.h"

extern volatile uint8_t button_pressed;   /* main.c : front montant de A */

static game_t game CCM_BSS;   /* remis à zéro par fs_new_game() */

/* ---- Sons ------------------------------------------------------------------------- */

static const note_t SND_F_JUMP[]  = {{620, 18}, {820, 18}, {1040, 26}, {0, 0}};
static const note_t SND_F_GEM[]   = {{1760, 40}, {2349, 90}, {0, 0}};
static const note_t SND_F_STOMP[] = {{520, 30}, {780, 40}, {0, 0}};
static const note_t SND_F_BUMP[]  = {{180, 40}, {0, 0}};
static const note_t SND_F_BREAK[] = {{300, 20}, {160, 20}, {240, 20}, {120, 40}, {0, 0}};
static const note_t SND_F_ITEM[]  = {{392, 40}, {494, 40}, {587, 40}, {784, 60}, {0, 0}};
static const note_t SND_F_GROW[]  = {{523, 50}, {659, 50}, {784, 50}, {1047, 50}, {784, 50}, {1047, 50}, {1319, 120}, {0, 0}};
static const note_t SND_F_FIRE[]  = {{1400, 15}, {900, 25}, {0, 0}};
static const note_t SND_F_HURT[]  = {{880, 60}, {660, 60}, {440, 60}, {330, 120}, {0, 0}};
static const note_t SND_F_DIE[]   = {{784, 120}, {740, 120}, {698, 120}, {659, 160}, {0, 50},
                                     {494, 140}, {392, 140}, {262, 360}, {0, 0}};
static const note_t SND_F_LIFE[]  = {{1047, 70}, {1319, 70}, {1568, 70}, {2093, 70}, {1568, 70}, {2093, 160}, {0, 0}};
static const note_t SND_F_CLEAR[] = {{523, 110}, {659, 110}, {784, 110}, {1047, 220}, {0, 60},
                                     {880, 110}, {1047, 110}, {1319, 380}, {0, 0}};
static const note_t SND_F_CHECK[] = {{988, 60}, {1480, 60}, {1976, 140}, {0, 0}};
static const note_t SND_F_SPRING[] = {{300, 25}, {500, 25}, {800, 25}, {1200, 25}, {1700, 40}, {0, 0}};
static const note_t SND_F_KICK[]  = {{1200, 20}, {500, 40}, {0, 0}};
static const note_t SND_F_TICK[]  = {{2200, 12}, {0, 0}};
static const note_t SND_F_HURRY[] = {{1319, 80}, {0, 40}, {1319, 80}, {0, 40}, {1319, 80}, {0, 0}};
static const note_t SND_F_POUND[] = {{220, 25}, {110, 60}, {0, 0}};
static const note_t SND_F_WARP[]  = {{880, 40}, {660, 40}, {440, 40}, {330, 40}, {220, 80}, {0, 0}};
static const note_t SND_F_STAR[]  = {{1319, 60}, {1760, 60}, {2093, 60}, {2637, 180}, {0, 0}};
static const note_t SND_F_SWITCH[] = {{600, 30}, {0, 20}, {900, 30}, {0, 20}, {1200, 60}, {0, 0}};
static const note_t SND_F_GIANT[] = {{196, 80}, {262, 80}, {330, 80}, {392, 80}, {523, 80}, {659, 80}, {784, 240}, {0, 0}};
static const note_t SND_F_BOSSHIT[] = {{330, 50}, {220, 50}, {330, 50}, {165, 120}, {0, 0}};
static const note_t SND_F_BOSSWIN[] = {{523, 100}, {659, 100}, {784, 100}, {1047, 100}, {0, 40},
                                       {1047, 100}, {1319, 100}, {1568, 360}, {0, 0}};
static const note_t SND_F_WALLJ[] = {{700, 15}, {1000, 25}, {0, 0}};
static const note_t SND_F_START[] = {{659, 90}, {784, 90}, {988, 90}, {1319, 200}, {0, 0}};
static const note_t SND_F_ENDING[] = {{784, 140}, {988, 140}, {1175, 140}, {1568, 280}, {0, 60},
                                      {1319, 140}, {1568, 140}, {2093, 520}, {0, 0}};

static void game_sounds(uint32_t ev)
{
    /* du plus important au moins important ; les petits bruits ne coupent pas
     * une mélodie en cours */
    if (ev & EV_DIE)            buzzer_play(SND_F_DIE);
    else if (ev & EV_CLEAR)     buzzer_play(SND_F_CLEAR);
    else if (ev & EV_BOSSWIN)   buzzer_play(SND_F_BOSSWIN);
    else if (ev & EV_LIFE)      buzzer_play(SND_F_LIFE);
    else if (ev & EV_GIANT)     buzzer_play(SND_F_GIANT);
    else if (ev & EV_GROW)      buzzer_play(SND_F_GROW);
    else if (ev & EV_STAR)      buzzer_play(SND_F_STAR);
    else if (ev & EV_BOSSHIT)   buzzer_play(SND_F_BOSSHIT);
    else if (ev & EV_WARP)      buzzer_play(SND_F_WARP);
    else if (ev & EV_SWITCH)    buzzer_play(SND_F_SWITCH);
    else if (ev & EV_HURT)      buzzer_play(SND_F_HURT);
    else if (ev & EV_HURRY)     buzzer_play(SND_F_HURRY);
    else if (ev & EV_CHECK)     buzzer_play(SND_F_CHECK);
    else if (ev & EV_ITEM)      buzzer_play(SND_F_ITEM);
    else if (ev & EV_BREAK)     buzzer_play(SND_F_BREAK);
    else if (ev & EV_STOMP)     buzzer_play(SND_F_STOMP);
    else if (ev & EV_POUND)     buzzer_play(SND_F_POUND);
    else if (ev & EV_SPRING)    buzzer_play(SND_F_SPRING);
    else if (ev & EV_KICK)      buzzer_play(SND_F_KICK);
    else if (ev & EV_GEM)       buzzer_play(SND_F_GEM);
    else if (buzzer_playing())  return;
    else if (ev & EV_FIRE)      buzzer_play(SND_F_FIRE);
    else if (ev & EV_JUMP)      buzzer_play(SND_F_JUMP);
    else if (ev & EV_WALLJ)     buzzer_play(SND_F_WALLJ);
    else if (ev & EV_BUMP)      buzzer_play(SND_F_BUMP);
    else if (ev & EV_TICK)      buzzer_play(SND_F_TICK);
}

/* ---- Commandes ------------------------------------------------------------------------- */

/* Marche : axe Y du joystick (1 = droite), zone morte */
static float move_axis(void)
{
    float v = ((float)joy_raw_y() - JOY_CENTER) / (JOY_MAX - JOY_CENTER);
    const float dz = 0.15f;
    if (v > -dz && v < dz)
        return 0;
    if ((v > 0 ? 1 : -1) == joy_rebound_y())
        return 0;   /* le stick relâché dépasse le centre : pas un demi-tour */
    v = (v > 0 ? v - dz : v + dz) / (1 - dz);
    if (v > 1) v = 1;
    if (v < -1) v = -1;
    return v;
}

/* Bas, sauf le rebond d'un stick relâché vers le haut (attaque piquée imprévue) */
static int stick_down(void) { return joy_raw_x() < JOY_CENTER - 1100 && joy_rebound_x() != -1; }

/* Appui sur A depuis le dernier appel (front relevé par l'EXTI0) */
static int press_a(void)
{
    if (!button_pressed)
        return 0;
    button_pressed = 0;
    return 1;
}

/* Front montant de B */
static int b_prev = 1;
static int press_b(void)
{
    int b = button_b();
    int edge = b && !b_prev;
    b_prev = b;
    return edge;
}

/* ---- Horloge de la simulation ------------------------------------------------------------
 * Pas fixes de 1/60 s rattrapés selon le temps réel : le jeu a la même vitesse
 * quel que soit le nombre d'images par seconde. */
static uint32_t clock_last, clock_acc;

static void clock_reset(void)
{
    clock_last = HAL_GetTick();
    clock_acc = 0;
}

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

/* ---- Records et progression -------------------------------------------------------------- */

static uint32_t best_score(void)
{
    uint32_t b = storage_get(STORAGE_BEST_FILOU);
    return b == STORAGE_EMPTY ? 0 : b;
}

static int unlocked_levels(void)
{
    uint32_t u = storage_get(STORAGE_FILOU_PROGRESS);
    if (u == STORAGE_EMPTY)
    {
        /* version à 6 niveaux : on reprend sa progression, une seule fois */
        static const uint8_t old_to_new[6] = {0, 1, 8, 12, 13, 28};
        uint32_t old = storage_get(STORAGE_FILOU_LEVEL);
        u = (old != STORAGE_EMPTY && old < 6) ? old_to_new[old] : 0;
        if (u > 0)
            storage_set(STORAGE_FILOU_PROGRESS, u);
    }
    if (u >= FL_NB_LEVELS)
        return 0;
    return (int)u;
}

/* Étoiles déjà trouvées d'un niveau : bit k = étoile k. Rangées inversées
 * dans 3 clés (une par étoile, bit n = niveau n). */
static const storage_key_t star_keys[FL_NB_STARS] = {
    STORAGE_FILOU_STARS1, STORAGE_FILOU_STARS2, STORAGE_FILOU_STARS3};

static uint8_t level_stars(int level)
{
    uint8_t m = 0;
    for (int k = 0; k < FL_NB_STARS; k++)
        if (!(storage_get(star_keys[k]) & (1UL << level)))
            m |= (uint8_t)(1u << k);
    return m;
}

static void save_stars(int level, uint8_t got)
{
    for (int k = 0; k < FL_NB_STARS; k++)
        if (got & (1u << k))
        {
            uint32_t v = storage_get(star_keys[k]);
            if (v & (1UL << level))
                storage_set(star_keys[k], v & ~(1UL << level));
        }
}

/* Enregistre le score s'il bat le record (jamais en mode facile) */
static int save_record(uint32_t score)
{
    if (game.easy || score <= best_score())
        return 0;
    storage_set(STORAGE_BEST_FILOU, score);
    return 1;
}

/* ---- Écrans ---------------------------------------------------------------------------------- */

static void title_screen(void)
{
    uint32_t t0 = HAL_GetTick();
    button_pressed = 0;
    while (1)
    {
        fd_title(HAL_GetTick() - t0, best_score(), easy_mode());
        gfx_present();
        if (press_a())
        {
            buzzer_play(SND_SELECT);
            return;
        }
    }
}

static int level_select(int level)
{
    int unlocked = unlocked_levels();
    if (level > unlocked)
        level = unlocked;
    uint32_t t0 = HAL_GetTick();
    button_pressed = 0;
    new_selection();
    press_b();
    while (1)
    {
        fd_level_select(level, unlocked, easy_mode(), HAL_GetTick() - t0, level_stars(level));
        gfx_present();
        if (new_selection())
        {
            int y = selection_joy().y;
            int nl = level + y;
            if (y && nl >= 0 && nl <= unlocked)
            {
                level = nl;
                buzzer_play(SND_MOVE);
            }
        }
        if (press_a())
        {
            buzzer_play(SND_SELECT);
            return level;
        }
        if (press_b())
        {
            buzzer_play(SND_BACK);
            return -1;
        }
    }
}

static void level_intro(void)
{
    uint32_t t0 = HAL_GetTick();
    buzzer_play(SND_F_START);
    while (HAL_GetTick() - t0 < 2200)
    {
        fd_level_intro(&game);
        gfx_present();
    }
}

static void wait_a_screen(int ending, uint32_t score, int record)
{
    uint32_t t0 = HAL_GetTick();
    button_pressed = 0;
    while (1)
    {
        uint32_t ms = HAL_GetTick() - t0;
        if (ending)
            fd_ending(score, best_score(), record, game.easy, ms);
        else
            fd_game_over(score, best_score(), record, game.easy, ms);
        gfx_present();
        if (ms < 800)
            button_pressed = 0;   /* un saut de la partie ne passe pas l'écran */
        else if (press_a())
        {
            buzzer_play(SND_SELECT);
            return;
        }
    }
}

enum { LEVEL_CLEAR, LEVEL_DEAD };

static int play_level(void)
{
    fd_level_init(game.theme);
    clock_reset();
    press_b();
    int done_at = 0;
    while (1)
    {
        finput_t in = {0};
        in.move = move_axis();
        in.jump = button_a();
        in.run = button_b();
        in.fire = press_b();
        in.down = stick_down();
        button_pressed = 0;   /* A sert à sauter pendant la partie */

        int n = clock_steps();
        for (int i = 0; i < n; i++)
        {
            fs_step(&game, &in);
            in.fire = 0;   /* un appui = une boule de feu */
            game_sounds(game.events);
            game.events = 0;
        }

        fd_scene(&game);
        fd_hud(&game);
        if (game.state == GS_CLEAR && game.state_steps > 60)
            fd_clear_banner(&game);
        gfx_present();

        if (game.state == GS_DYING && game.state_steps > 170)
            return LEVEL_DEAD;
        if (game.state == GS_CLEAR && game.state_steps > 60 && game.bonus_left == 0)
        {
            if (!done_at)
                done_at = game.state_steps;
            else if (game.state_steps > done_at + 110)
                return LEVEL_CLEAR;
        }
    }
}

static void load_level(int level, int keep_checkpoint)
{
    fs_load_level(&game, level, keep_checkpoint);
    game.stars_saved = level_stars(level);
}

static void play_game(int level)
{
    fs_new_game(&game, easy_mode());
    load_level(level, 0);
    while (1)
    {
        level_intro();
        int r = play_level();
        if (r == LEVEL_CLEAR)
        {
            save_stars(level, game.stars_got);
            level++;
            if (level > unlocked_levels() && level < FL_NB_LEVELS)
                storage_set(STORAGE_FILOU_PROGRESS, (uint32_t)level);
            if (level >= FL_NB_LEVELS)
            {
                buzzer_play(SND_F_ENDING);
                int rec = save_record(game.score);
                wait_a_screen(1, game.score, rec);
                return;
            }
            load_level(level, 0);
        }
        else
        {
            if (game.lives <= 0)
            {
                int rec = save_record(game.score);
                buzzer_play(rec ? SND_WIN : SND_LOSE);
                wait_a_screen(0, game.score, rec);
                return;
            }
            game.p.form = FORM_SMALL;   /* on repart petit (grand en mode facile) */
            load_level(level, 1);
        }
    }
}

void menu_filou(void)
{
    int level = 0;
    while (1)
    {
        title_screen();
        level = unlocked_levels();   /* propose le dernier niveau débloqué */
        while (1)
        {
            int l = level_select(level);
            if (l < 0)
                break;
            level = l;
            play_game(level);
        }
    }
}
