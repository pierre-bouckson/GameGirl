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
static const note_t SND_F_SUPER[] = {{784, 60}, {988, 60}, {1175, 60}, {1568, 60}, {1175, 60}, {1568, 60},
                                     {1976, 60}, {2349, 160}, {0, 0}};
/* rengaine qui tourne tant que l'étoile brille (quand aucun autre son ne joue) */
static const note_t SND_F_STARLOOP[] = {{1047, 70}, {0, 30}, {1319, 70}, {0, 30}, {1568, 70}, {0, 30},
                                        {1319, 70}, {0, 30}, {1175, 70}, {0, 30}, {1480, 70}, {0, 30},
                                        {1760, 70}, {0, 30}, {1480, 70}, {0, 30}, {0, 0}};
static const note_t SND_F_CANNON[] = {{110, 30}, {80, 50}, {0, 0}};
static const note_t SND_F_SWIM[] = {{196, 30}, {247, 40}, {0, 0}};
static const note_t SND_F_TRAMP[] = {{330, 25}, {440, 25}, {660, 25}, {990, 50}, {0, 0}};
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
    else if (ev & EV_SUPER)     buzzer_play(SND_F_SUPER);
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
    else if (ev & EV_TRAMP)     buzzer_play(SND_F_TRAMP);
    else if (ev & EV_CANNON)    buzzer_play(SND_F_CANNON);
    else if (ev & EV_SWIM)      buzzer_play(SND_F_SWIM);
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

/* Les mondes 8 (l'usine), 9 (les bonbons) et 10 (l'océan) ont été ajoutés avant
 * la nuit, qui reste le dernier monde. Dans la version à 8 mondes, les niveaux
 * de la nuit étaient 28..31 : ils gardent ce numéro pour les étoiles enregistrées,
 * et les nouveaux mondes prennent les numéros 32..43. */
#define OLD_NIGHT 28
#define NEW_LEVELS (3 * FL_PER_WORLD)

static int save_id(int level)
{
    if (level < OLD_NIGHT)
        return level;
    if (level < OLD_NIGHT + NEW_LEVELS)
        return level + FL_PER_WORLD;              /* usine, bonbons, océan : 32..43 */
    return level - NEW_LEVELS;                    /* nuit : 28..31 */
}

/* Mode test : tous les niveaux ouverts et au moins FILOU_TEST_GEMS diamants.
 * Remettre à 0 avant de livrer. */
#define FILOU_TEST      1
#define FILOU_TEST_GEMS 10000

static int unlocked_levels(void)
{
#if FILOU_TEST
    return FL_NB_LEVELS - 1;
#endif
    uint32_t u = storage_get(STORAGE_FILOU_PROGRESS2);
    if (u == STORAGE_EMPTY)
    {
        /* version à 8 mondes (ou avant, à 6 niveaux) : on reprend sa progression, une seule fois */
        u = storage_get(STORAGE_FILOU_PROGRESS);
        if (u == STORAGE_EMPTY)
        {
            static const uint8_t old_to_new[6] = {0, 1, 8, 12, 13, 28};
            uint32_t old = storage_get(STORAGE_FILOU_LEVEL);
            u = (old != STORAGE_EMPTY && old < 6) ? old_to_new[old] : 0;
        }
        if (u >= 32)
            u = 0;
        if (u >= OLD_NIGHT)
            u += NEW_LEVELS;   /* la nuit était débloquée : les mondes ajoutés avant elle aussi */
        if (u > 0)
            storage_set(STORAGE_FILOU_PROGRESS2, u);
    }
    if (u >= FL_NB_LEVELS)
        return 0;
    return (int)u;
}

/* Étoiles déjà trouvées d'un niveau : bit k = étoile k. Rangées inversées
 * dans des clés d'une étoile chacune (bit n = niveau numéro n, voir save_id) :
 * STARS1..3 pour les numéros 0..31, STARS4..6 pour 32..63. */
static const storage_key_t star_keys[2][FL_NB_STARS] = {
    {STORAGE_FILOU_STARS1, STORAGE_FILOU_STARS2, STORAGE_FILOU_STARS3},
    {STORAGE_FILOU_STARS4, STORAGE_FILOU_STARS5, STORAGE_FILOU_STARS6}};

static uint8_t level_stars(int level)
{
    int id = save_id(level);
    uint8_t m = 0;
    for (int k = 0; k < FL_NB_STARS; k++)
        if (!(storage_get(star_keys[id / 32][k]) & (1UL << (id % 32))))
            m |= (uint8_t)(1u << k);
    return m;
}

static void save_stars(int level, uint8_t got)
{
    int id = save_id(level);
    for (int k = 0; k < FL_NB_STARS; k++)
        if (got & (1u << k))
        {
            storage_key_t key = star_keys[id / 32][k];
            uint32_t v = storage_get(key);
            if (v & (1UL << (id % 32)))
                storage_set(key, v & ~(1UL << (id % 32)));
        }
}

/* ---- Diamants, boutique, costumes ---------------------------------------------------------- */

static uint32_t get0(storage_key_t key)
{
    uint32_t v = storage_get(key);
    return v == STORAGE_EMPTY ? 0 : v;
}

static uint32_t bank_get(void)
{
    uint32_t v = get0(STORAGE_FILOU_GEMS);
#if FILOU_TEST
    if (v < FILOU_TEST_GEMS)
        v = FILOU_TEST_GEMS;   /* remonte à 10000 à chaque fois qu'on revient au titre */
#endif
    return v;
}

static void bank_set(uint32_t v)
{
    storage_set(STORAGE_FILOU_GEMS, v > 999999 ? 999999 : v);
}

/* Diamants ramassés pendant la partie : mis en banque à chaque fin de niveau (réussi ou non) */
static void bank_gems(void)
{
    if (game.gems <= 0)
        return;
    game.bank += (uint32_t)game.gems;
    game.gems = 0;
    bank_set(game.bank);
}

/* Achats pour la prochaine partie : bits 0-3 vies en plus, bits 4-5 forme de départ */
static int extra_lives(void) { return (int)(get0(STORAGE_FILOU_START) & 15); }
static int start_form(void) { return (int)((get0(STORAGE_FILOU_START) >> 4) & 3); }
static void set_start(int lives, int form)
{
    storage_set(STORAGE_FILOU_START, (uint32_t)(lives & 15) | ((uint32_t)(form & 3) << 4));
}

/* Costumes : bits 0-7 possédés (le renard toujours), bits 8-11 porté */
static uint32_t skins_owned(void) { return (get0(STORAGE_FILOU_SKINS) & 0xFF) | (1u << SKIN_FOX); }
static int skin_worn(void)
{
    int s = (int)((get0(STORAGE_FILOU_SKINS) >> 8) & 15);
    return (s < SKIN_NB && (skins_owned() & (1u << s))) ? s : SKIN_FOX;
}
static void set_skins(uint32_t owned, int worn)
{
    storage_set(STORAGE_FILOU_SKINS, (owned & 0xFF) | ((uint32_t)worn << 8));
}

static void shop(void)
{
    static const uint32_t skin_price[SKIN_NB] = {0, FL_PRICE_LION, FL_PRICE_DINO, 0};
    int sel = 0;
    const char *msg = NULL;
    uint32_t msg_t = 0, t0 = HAL_GetTick();
    button_pressed = 0;
    new_selection();
    press_b();
    while (1)
    {
        uint32_t now = HAL_GetTick();
        if (msg && now - msg_t > 1300)
            msg = NULL;
        uint32_t bank = bank_get();
        fd_set_skin(skin_worn());
        fd_shop(sel, bank, extra_lives(), start_form(), skins_owned(), skin_worn(), msg, now - t0);
        gfx_present();
        if (new_selection())
        {
            int x = selection_joy().x;   /* 1 = haut */
            int ns = sel - x;
            if (x && ns >= 0 && ns < IT_NB)
            {
                sel = ns;
                buzzer_play(SND_MOVE);
            }
        }
        if (press_b())
        {
            buzzer_play(SND_BACK);
            return;
        }
        if (!press_a())
            continue;

        uint32_t price = 0;
        const char *done = "MERCI !";
        int lives = extra_lives(), form = start_form();
        uint32_t owned = skins_owned();
        int skin = -1;
        switch (sel)
        {
            case IT_LIFE:
                if (lives >= FL_MAX_EXTRA) { msg = "MAXIMUM !"; break; }
                price = FL_PRICE_LIFE;
                break;
            case IT_BERRY:
                if (form >= FORM_BIG) { msg = "DEJA PRETE !"; break; }
                price = FL_PRICE_BERRY;
                break;
            case IT_CHILI:
                if (form == FORM_FIRE) { msg = "DEJA PRET !"; break; }
                price = FL_PRICE_CHILI;
                break;
            default:
                skin = sel - IT_FOX;
                if (owned & (1u << skin))
                {
                    set_skins(owned, skin);   /* déjà à lui : il le met */
                    msg = "C'EST PARTI !";
                    skin = -2;
                }
                else if (skin == SKIN_GOLD)
                    msg = "FINIS LE JEU !";
                else
                {
                    price = skin_price[skin];
                    done = "NOUVEAU COSTUME !";
                }
                break;
        }
        if (price == 0)
        {
            if (msg)
            {
                msg_t = now;
                buzzer_play(skin == -2 ? SND_SELECT : SND_BACK);
            }
            continue;
        }
        if (bank < price)
        {
            msg = "PAS ASSEZ !";
            msg_t = now;
            buzzer_play(SND_LOSE);
            continue;
        }
        bank_set(bank - price);
        if (sel == IT_LIFE)
            set_start(lives + 1, form);
        else if (sel == IT_BERRY)
            set_start(lives, FORM_BIG);
        else if (sel == IT_CHILI)
            set_start(lives, FORM_FIRE);
        else
            set_skins(owned | (1u << skin), skin);
        msg = done;
        msg_t = now;
        buzzer_play(SND_WIN);
    }
}

/* Toutes les étoiles d'un monde : gros bonus de diamants, une seule fois */
static void world_bonus(int level)
{
    int world = level / FL_PER_WORLD;
    uint32_t done = get0(STORAGE_FILOU_WBONUS);
    if (done & (1u << world))
        return;
    for (int i = 0; i < FL_PER_WORLD; i++)
        if (level_stars(world * FL_PER_WORLD + i) != (1u << FL_NB_STARS) - 1)
            return;
    storage_set(STORAGE_FILOU_WBONUS, done | (1u << world));
    game.bank += FL_WORLD_BONUS;
    bank_set(game.bank);
    buzzer_play(SND_F_BOSSWIN);
    uint32_t t0 = HAL_GetTick();
    while (HAL_GetTick() - t0 < 3000)
    {
        fd_world_bonus(world, FL_WORLD_BONUS, HAL_GetTick() - t0);
        gfx_present();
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

/* Écran titre : renvoie 0 pour jouer, 1 pour la boutique */
static int title_screen(void)
{
    static int choice = 0;
    uint32_t t0 = HAL_GetTick();
    button_pressed = 0;
    new_selection();
    while (1)
    {
        fd_set_skin(skin_worn());
        fd_title(HAL_GetTick() - t0, best_score(), easy_mode(), choice, bank_get());
        gfx_present();
        if (new_selection())
        {
            int x = selection_joy().x;
            if ((x < 0 && choice == 0) || (x > 0 && choice == 1))
            {
                choice = !choice;
                buzzer_play(SND_MOVE);
            }
        }
        if (press_a())
        {
            buzzer_play(SND_SELECT);
            return choice;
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

static void wait_a_screen(int ending, uint32_t score, int record, int gold_new)
{
    uint32_t t0 = HAL_GetTick();
    button_pressed = 0;
    while (1)
    {
        uint32_t ms = HAL_GetTick() - t0;
        if (ending)
            fd_ending(score, best_score(), record, game.easy, ms, gold_new);
        else
            fd_game_over(score, best_score(), record, game.easy, ms);
        (void)gold_new;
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
        if (game.p.star > 0 && game.state == GS_PLAY && !buzzer_playing())
            buzzer_play(SND_F_STARLOOP);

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
    game.skin = skin_worn();
    fd_set_skin(game.skin);
    game.bank = bank_get();
    /* achats de la boutique : vies en plus et forme de départ, pour cette partie */
    int lives = extra_lives(), form = start_form();
    if (lives || form)
    {
        game.lives += lives;
        if (form)
            game.p.form = (uint8_t)form;
        set_start(0, 0);
    }
    load_level(level, 0);
    while (1)
    {
        level_intro();
        int r = play_level();
        bank_gems();
        if (r == LEVEL_CLEAR)
        {
            save_stars(level, game.stars_got);
            world_bonus(level);
            level++;
            if (level > unlocked_levels() && level < FL_NB_LEVELS)
                storage_set(STORAGE_FILOU_PROGRESS2, (uint32_t)level);
            if (level >= FL_NB_LEVELS)
            {
                buzzer_play(SND_F_ENDING);
                int rec = save_record(game.score);
                /* jeu fini : le dino d'or est débloqué */
                uint32_t owned = skins_owned();
                int gold_new = !(owned & (1u << SKIN_GOLD));
                if (gold_new)
                    set_skins(owned | (1u << SKIN_GOLD), skin_worn());
                wait_a_screen(1, game.score, rec, gold_new);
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
                wait_a_screen(0, game.score, rec, 0);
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
        if (title_screen() == 1)
        {
            shop();
            continue;
        }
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
