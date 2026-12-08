/* Turbo Kart : écrans des menus et des résultats. Dessin seulement (pas de
 * boutons ni de temps réel : tout arrive en paramètres), pour pouvoir les
 * vérifier hors de la console. */
#pragma GCC optimize("O2")

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "kart_game.h"
#include "gfx.h"

#define C_WHITE  0xFFFF
#define C_LIGHT  RGB565(200, 210, 230)
#define C_DIM    RGB565(130, 140, 170)
#define C_OUT    RGB565(20, 16, 40)
#define C_PANEL  RGB565(16, 14, 40)
#define C_ACCENT RGB565(255, 200, 60)
#define C_EASY   RGB565(80, 220, 100)

void ku_format_record(char *buf, uint32_t ms)
{
    if (ms == 0xFFFFFFFFUL)
        strcpy(buf, "--'--\"--");
    else
        kd_format_time(buf, ms * KART_HZ / 1000);
}

void ku_title(uint32_t ms, int easy)
{
    gfx_fill_blend(0, 22, GFX_W, 112, C_PANEL, 14);
    gfx_text_center(GFX_W / 2, 30, "TURBO", 5, RGB565(255, 230, 120), RGB565(240, 90, 20), C_OUT);
    gfx_text_center(GFX_W / 2, 76, "KART", 6, RGB565(255, 140, 200), RGB565(170, 40, 200), C_OUT);
    if ((ms / 500) & 1)
        gfx_text_center(GFX_W / 2, 262, "APPUIE SUR A", 2, C_WHITE, C_ACCENT, C_OUT);
    if (easy)
        gfx_text_center(GFX_W / 2, 290, "MODE FACILE", 1, C_EASY, C_EASY, C_OUT);
}

void ku_track_select(int track, uint32_t best, int easy, uint32_t ms)
{
    char buf[24];
    const ktrack_t *t = &kart_tracks[track];
    gfx_fill_blend(14, 18, GFX_W - 28, 278, C_PANEL, 20);
    gfx_frame(14, 18, GFX_W - 28, 278, RGB565(90, 90, 150));
    gfx_text_center(GFX_W / 2, 26, "CIRCUIT", 1, C_DIM, C_DIM, GFX_NONE);
    gfx_text_center(GFX_W / 2, 40, t->name, 2, C_WHITE, C_ACCENT, C_OUT);
    kd_minimap(t, NULL, GFX_W / 2 - KT_MINI_N, 66, 2);
    if (easy)
        gfx_text_center(GFX_W / 2, 240, "FACILE", 2, C_EASY, C_EASY, C_OUT);
    else
    {
        ku_format_record(buf, best);
        gfx_text_center(GFX_W / 2, 234, "RECORD", 1, C_DIM, C_DIM, GFX_NONE);
        gfx_text_center(GFX_W / 2, 246, buf, 2, C_WHITE, RGB565(150, 220, 255), C_OUT);
    }
    uint16_t c = ((ms / 300) & 1) ? C_ACCENT : C_WHITE;
    gfx_text(20, 138, "<", 3, c, C_ACCENT, C_OUT);
    gfx_text(GFX_W - 20 - gfx_text_width(">", 3), 138, ">", 3, c, C_ACCENT, C_OUT);
    gfx_text_center(GFX_W / 2, 278, "A : CHOISIR   B : RETOUR", 1, C_LIGHT, C_LIGHT, C_OUT);
}

static void stat_bar(int x, int y, const char *label, int value, uint16_t col)
{
    gfx_text(x, y, label, 1, C_LIGHT, C_LIGHT, GFX_NONE);
    for (int i = 0; i < 5; i++)
        gfx_fill(x + 104 + i * 18, y, 15, 7, i < value ? col : RGB565(50, 50, 80));
}

void ku_driver_select(int sel, float t)
{
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(30, 20, 70), RGB565(70, 44, 130));
    /* bande à damier qui défile sous les karts */
    for (int y = 196; y < 210; y++)
        for (int x = 0; x < GFX_W; x++)
            gfx_fb[y][x] = (((x + (int)(t * 30)) / 7 + (y - 196) / 7) & 1) ? RGB565(230, 230, 240) : RGB565(30, 30, 40);

    gfx_text_center(GFX_W / 2, 8, "TON PILOTE", 2, C_WHITE, C_ACCENT, C_OUT);
    for (int i = 0; i < KART_NB_DRIVERS; i++)
    {
        int c = i % 3, r = i / 3;
        int cx = 40 + c * 80, by = 86 + r * 92;
        uint16_t body = kart_driver_ramps[i][0][9];
        if (i == sel)
        {
            gfx_fill_blend(cx - 38, by - 56, 76, 74, body, 9);
            gfx_frame(cx - 38, by - 56, 76, 74, body);
            /* le kart choisi tourne sur lui-même */
            float a = fmodf(t * 2.2f, 6.2831853f) - 3.14159265f;
            int frame = (int)(fabsf(a) / 0.3926991f + 0.5f);
            if (frame > 8) frame = 8;
            kd_kart_sprite(i, frame, a < 0, cx, by - 2, 1.0f, 0);
        }
        else
            kd_kart_sprite(i, 6, 0, cx, by - 4, 0.8f, 0);
        gfx_text_center(cx, by + 6, kart_drivers[i].name, 1, i == sel ? C_WHITE : C_DIM, i == sel ? C_WHITE : C_DIM,
                        i == sel ? (uint32_t)C_OUT : GFX_NONE);
    }

    const kdriver_t *d = &kart_drivers[sel];
    uint16_t body = kart_driver_ramps[sel][0][10];
    gfx_fill_blend(8, 216, GFX_W - 16, 96, C_PANEL, 22);
    gfx_text_center(GFX_W / 2, 222, d->name, 3, C_WHITE, body, C_OUT);
    stat_bar(18, 256, "VITESSE", d->speed, body);
    stat_bar(18, 272, "ACCELERATION", d->accel, body);
    stat_bar(18, 288, "VIRAGE", d->handling, body);
}

/* Temps final, estimé pour ceux qui n'ont pas fini quand on affiche les résultats */
static uint32_t final_steps(const race_t *r, const kart_t *k)
{
    if (k->finish_steps)
        return k->finish_steps;
    float left = (KART_LAPS * r->n - k->progress) * KT_CENTER_STEP;
    if (left < 0) left = 0;
    return r->race_steps + (uint32_t)(left / 150.0f * KART_HZ);
}

void ku_results(const race_t *r, int record, uint32_t ms)
{
    char buf[24];
    gfx_fill_blend(12, 40, GFX_W - 24, 240, C_PANEL, 24);
    gfx_frame(12, 40, GFX_W - 24, 240, RGB565(90, 90, 150));
    gfx_text_center(GFX_W / 2, 50, "RESULTATS", 2, C_WHITE, C_ACCENT, C_OUT);
    for (int rk = 1; rk <= KART_NB_DRIVERS; rk++)
        for (int i = 0; i < KART_NB_DRIVERS; i++)
        {
            const kart_t *k = &r->k[i];
            if (k->rank != rk)
                continue;
            int y = 56 + rk * 26;
            if (k->human)
                gfx_fill_blend(18, y - 5, GFX_W - 36, 22, C_ACCENT, 9);
            snprintf(buf, sizeof buf, "%d", rk);
            gfx_text(26, y, buf, 2, C_WHITE, rk <= 3 ? C_ACCENT : C_LIGHT, C_OUT);
            kd_kart_sprite(k->driver, 6, 0, 62, y + 13, 0.36f, 0);
            uint16_t body = kart_driver_ramps[k->driver][0][11];
            gfx_text(80, y + 4, kart_drivers[k->driver].name, 1, body, body, C_OUT);
            kd_format_time(buf, final_steps(r, k));
            gfx_text(GFX_W - 24 - gfx_text_width(buf, 1), y + 4, buf, 1, C_WHITE, C_WHITE, GFX_NONE);
        }
    if (record && ((ms / 400) & 1))
    {
        const char *txt = "NOUVEAU RECORD !";
        int sc = gfx_text_width(txt, 2) <= GFX_W - 40 ? 2 : 1;
        gfx_text_center(GFX_W / 2, sc == 2 ? 242 : 246, sc == 2 ? txt : "RECORD !", 2, RGB565(255, 250, 160),
                        RGB565(255, 120, 40), C_OUT);
    }
    gfx_text_center(GFX_W / 2, 266, "A : CONTINUER", 1, C_LIGHT, C_LIGHT, C_OUT);
}
