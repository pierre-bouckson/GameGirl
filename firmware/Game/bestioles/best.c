/* Bestioles : point d'entrée, écran titre, nouvelle partie et sauvegarde.
 *
 * Un RPG de capture de créatures original : 84 bestioles générées, 12 types,
 * 8 dojos, la Ligue et 4 légendaires. La partie est sauvegardée dans le
 * secteur de stockage (clés STORAGE_BEST_FIRST..STORAGE_BEST_LAST, un mot de
 * 32 bits chacune) ; seuls les mots modifiés sont réécrits. */

#include <string.h>
#include "best.h"
#include "bestioles.h"
#include "buzzer.h"
#include "storage.h"
#include "main.h"

save_t S;

const char *const player_names[8] = { "Lou", "Max", "Nina", "Tom", "Zoe", "Hugo", "Lina", "Leo" };

/* ---- Sauvegarde ---------------------------------------------------------- */

#define SAVE_WORDS ((sizeof(save_t) + 3) / 4)
_Static_assert(SAVE_WORDS <= STORAGE_BEST_LAST - STORAGE_BEST_FIRST + 1, "sauvegarde trop grande");

void save_write(void)
{
    uint32_t w[SAVE_WORDS];
    memset(w, 0, sizeof w);
    S.magic = SAVE_MAGIC;
    memcpy(w, &S, sizeof S);
    for (unsigned i = 0; i < SAVE_WORDS; i++)
        storage_set((storage_key_t)(STORAGE_BEST_FIRST + i), w[i]);
}

bool save_exists(void)
{
    return storage_get(STORAGE_BEST_FIRST) == SAVE_MAGIC;
}

bool save_load(void)
{
    if (!save_exists())
        return false;
    uint32_t w[SAVE_WORDS];
    for (unsigned i = 0; i < SAVE_WORDS; i++)
        w[i] = storage_get((storage_key_t)(STORAGE_BEST_FIRST + i));
    memcpy(&S, w, sizeof S);
    /* garde-fous contre une sauvegarde abîmée */
    if (S.map >= MAP_COUNT) { S.map = MAP_BOURG; S.x = 4; S.y = 5; S.var = 0; }
    if (S.party_n > PARTY_MAX) S.party_n = PARTY_MAX;
    if (S.box_n > BOX_MAX) S.box_n = BOX_MAX;
    if (S.inn_map >= MAP_COUNT) { S.inn_map = MAP_BOURG; S.inn_x = 4; S.inn_y = 5; }
    if (S.dir > DIR_RIGHT) S.dir = DIR_DOWN;
    return true;
}

/* ---- Écran titre --------------------------------------------------------- */

static const uint8_t title_mons[] = { SP_AURORAX, SP_BRINDILLE, SP_BRAISOU, SP_GOUTTIN, SP_ZEPHYRION,
                                      SP_TECTONOR, SP_NOCTALIS };
static int title_sel;
static bool title_has_save;

static void title_scene(void)
{
    uint32_t t = ui_ticks;
    gfx_vgradient(0, 0, GFX_W, 200, RGB565(40, 90, 180), RGB565(250, 190, 120));
    /* collines */
    for (int x = 0; x < GFX_W; x += 2)
    {
        int h1 = 170 + ((x * 7 + 40) % 60 < 30 ? (x * 7 + 40) % 30 : 30 - (x * 7 + 40) % 30) / 2;
        gfx_fill(x, h1, 2, 200 - h1, RGB565(90, 150, 90));
    }
    gfx_fill(0, 200, GFX_W, 120, RGB565(110, 180, 90));
    for (int i = 0; i < 30; i++)
    {
        int x = (int)((i * 83 + t / 3) % GFX_W), y = 205 + (i * 37) % 110;
        gfx_fill(x, y, 2, 4, RGB565(70, 140, 70));
    }
    /* étoiles */
    for (int i = 0; i < 20; i++)
        if ((t / 8 + i) % 5)
            gfx_fill((i * 53) % GFX_W, (i * 29) % 90, 1, 1, RGB565(255, 250, 220));

    gfx_text_center(GFX_W / 2, 28, "BESTIOLES", 3, RGB565(255, 230, 90), RGB565(240, 120, 40), RGB565(60, 20, 30));
    gfx_text_center(GFX_W / 2, 66, "Les Legendes du Val d'Ambre", 1, COLOR_WHITE, RGB565(220, 230, 255), RGB565(30, 30, 70));

    /* la bestiole vedette change toutes les 4 s */
    int k = (int)((t / 240) % sizeof title_mons);
    int phase = (int)(t % 240);
    int bob = (int)((t / 12) % 2);
    gfx_shadow(GFX_W / 2, 196, 54, 10, 12);
    int fog = phase < 16 ? 32 - phase * 2 : phase > 224 ? (phase - 224) * 2 : 0;
    mon_draw(title_mons[k], 0, GFX_W / 2, 196 - bob, 120, 0, COLOR_WHITE, fog);
    /* deux petites bestioles qui défilent */
    int sx = (int)((t * 2) % (GFX_W + 80)) - 40;
    mon_draw(1 + (int)((t / 300) % (SP_COUNT - 1)), 0, sx, 300 - (int)((t / 6) % 2) * 2, 40, 1, 0, 0);

    if (title_has_save)
    {
        static const char *const opts[] = { "CONTINUER", "NOUVELLE PARTIE" };
        for (int i = 0; i < 2; i++)
        {
            int y = 226 + i * 22;
            uint16_t c = i == title_sel ? RGB565(255, 240, 120) : COLOR_WHITE;
            gfx_text_center(GFX_W / 2, y, opts[i], 1, c, c, RGB565(20, 40, 20));
            if (i == title_sel)
            {
                int w = ui_text_w(opts[i]);
                gfx_text(GFX_W / 2 - w / 2 - 14, y, ">", 1, c, c, RGB565(20, 40, 20));
            }
        }
    }
    else if ((t / 30) % 2)
        gfx_text_center(GFX_W / 2, 236, "APPUIE SUR A", 1, COLOR_WHITE, COLOR_WHITE, RGB565(20, 40, 20));
}

/* 0 = continuer, 1 = nouvelle partie */
static int title_screen(void)
{
    title_has_save = save_exists();
    title_sel = 0;
    ui_scene = title_scene;
    music_play(MUS_TITLE);
    for (;;)
    {
        title_scene();
        ui_frame();
        if (title_has_save && (in.dir == DIR_UP || in.dir == DIR_DOWN))
        {
            title_sel ^= 1;
            buzzer_play(SND_MOVE);
        }
        if (in.a)
        {
            buzzer_play(SND_SELECT);
            if (!title_has_save)
                return 1;
            if (title_sel == 1 && !ui_yesno("Effacer la partie sauvegardee ?"))
                continue;
            return title_sel;
        }
    }
}

/* ---- Nouvelle partie ----------------------------------------------------- */

static int intro_look = -1;
static int intro_mon;

static void intro_scene(void)
{
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(30, 40, 70), RGB565(80, 60, 110));
    gfx_shadow(GFX_W / 2, 210, 50, 10, 12);
    if (intro_look >= 0)
        art_person_big(intro_look, GFX_W / 2 - 24, 160, 3);
    else
    {
        art_person_big(LOOK_PROF, GFX_W / 2 - 60, 120, 4);
        if (intro_mon)
        {
            gfx_shadow(GFX_W / 2 + 60, 200, 30, 6, 12);
            mon_draw(intro_mon, 0, GFX_W / 2 + 60, 200 - (int)((ui_ticks / 12) % 2), 64, 1, 0, 0);
        }
    }
}

static void new_game(void)
{
    memset(&S, 0, sizeof S);
    S.magic = SAVE_MAGIC;
    rnd_seed(HAL_GetTick() * 2654435761UL + 1);

    intro_look = -1;
    intro_mon = 0;
    ui_scene = intro_scene;
    music_play(MUS_TOWN);
    ui_flash(COLOR_BLACK, 10);
    ui_msg("Bonjour ! Bienvenue dans le Val d'Ambre !");
    ui_msg("Je suis le Pr. Tilleul. Tout le monde m'appelle le professeur des bestioles.");
    intro_mon = SP_LAPINOU;
    ui_msg("Les bestioles sont des creatures qui vivent partout : dans les herbes, les grottes, l'eau et meme les nuages !");
    ui_msg("Certains les etudient, d'autres les entrainent pour des combats amicaux. Moi, je les etudie.");
    intro_mon = 0;
    ui_msg("Mais parle-moi de toi. Es-tu un garcon ou une fille ?");
    static const char *const looks[] = { "GARCON", "FILLE" };
    int lk = 0;
    for (;;)
    {
        intro_look = lk == 0 ? LOOK_PLAYER : LOOK_PLAYER2;
        int k = ui_menu(150, 140, 86, looks, 2, lk);
        if (k < 0)
            continue;
        if (k != lk)
        {
            lk = k;
            intro_look = lk == 0 ? LOOK_PLAYER : LOOK_PLAYER2;
        }
        if (ui_yesno("C'est bien toi ?"))
            break;
        lk ^= 1;
    }
    S.look = intro_look;
    ui_msg("Et comment t'appelles-tu ?");
    int nm = lk == 0 ? 1 : 0;
    for (;;)
    {
        int k = ui_menu(150, 40, 86, player_names, 8, nm);
        if (k < 0)
            continue;
        nm = k;
        if (ui_yesno("Tu t'appelles %s ?", player_names[k]))
            break;
    }
    S.name_id = nm;
    intro_look = -1;
    ui_msg("%s ! Quel joli nom !", PLAYER_NAME);
    ui_msg("Mon petit-fils Basile part aussi a l'aventure aujourd'hui. Vous serez rivaux, j'en suis sur !");
    intro_look = S.look;
    ui_msg("%s, ton aventure commence ! Viens me voir au labo, j'ai une surprise pour toi !", PLAYER_NAME);
    ui_fade_out();

    S.map = MAP_HOME;
    S.x = 8;
    S.y = 3;
    S.dir = DIR_DOWN;
    S.ret_map = MAP_BOURG;
    S.ret_x = 4;
    S.ret_y = 5;
    S.inn_map = MAP_BOURG;
    S.inn_x = 4;
    S.inn_y = 5;
    S.money = 3000;
    bag_add(IT_TISANE, 1);
    save_write();
}

/* ---- Entrée -------------------------------------------------------------- */

void menu_bestioles(void)
{
    ui_reset();
    art_init();
    rnd_seed(HAL_GetTick() + 0x9E3779B9UL);
    for (;;)
    {
        int c = title_screen();
        ui_fade_out();
        if (c == 0 && save_load())
            rnd_seed(HAL_GetTick() ^ S.seconds ^ 0xA5A5F00DUL);
        else
            new_game();
        world_run();
        music_play(MUS_NONE);
        ui_fade_out();
    }
}
