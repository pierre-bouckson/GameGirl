/* Filou : rendu de la partie (fond en parallaxe, cases, entités, Filou,
 * particules, bandeau) et des écrans. Dessin seulement : pas de boutons ni de
 * temps réel, tout arrive en paramètres. */
#pragma GCC optimize("O3")

#include <math.h>
#include <stdio.h>
#include <string.h>
#include "filou_game.h"
#include "gfx.h"

#define C_WHITE  0xFFFF
#define C_LIGHT  RGB565(210, 216, 236)
#define C_DIM    RGB565(140, 146, 176)
#define C_OUT    RGB565(24, 16, 36)
#define C_PANEL  RGB565(18, 14, 40)
#define C_ACCENT RGB565(255, 200, 60)
#define C_EASY   RGB565(80, 220, 100)
#define C_FOX_T  RGB565(255, 214, 120)
#define C_FOX_B  RGB565(236, 96, 24)

#define KEY 0xF81F   /* couleur transparente du cache des cases */

static uint16_t tcache[TI_NB][FL_TILE * FL_TILE] CCM_BSS;
static uint8_t topaque[TI_NB];
static uint16_t sky[GFX_H];
static int cur_theme = -1;

/* ---- Préparation ---------------------------------------------------------------- */

static const uint16_t sky_top[TH_NB] = {
    RGB565(92, 170, 250), RGB565(16, 10, 30), RGB565(110, 64, 150), RGB565(8, 10, 36),
    RGB565(26, 64, 46), RGB565(110, 160, 226), RGB565(60, 136, 250), RGB565(30, 8, 14),
    RGB565(58, 36, 72), RGB565(150, 196, 255), RGB565(70, 170, 220)};
static const uint16_t sky_bottom[TH_NB] = {
    RGB565(206, 238, 255), RGB565(52, 34, 78), RGB565(255, 182, 110), RGB565(44, 42, 104),
    RGB565(150, 204, 140), RGB565(232, 242, 255), RGB565(255, 214, 236), RGB565(196, 72, 40),
    RGB565(255, 150, 90), RGB565(255, 214, 240), RGB565(10, 36, 90)};

void fd_level_init(int theme)
{
    cur_theme = theme;
    fa_set_theme(theme);
    for (int i = 0; i < TI_NB; i++)
    {
        const art_t *a = &fa_tiles[i];
        int opaque = 1;
        for (int j = 0; j < FL_TILE * FL_TILE; j++)
        {
            char c = a->pix[j];
            if (c == '.' || c == ' ')
            {
                tcache[i][j] = KEY;
                opaque = 0;
            }
            else
                tcache[i][j] = fa_lut[(uint8_t)c & 127];
        }
        topaque[i] = (uint8_t)opaque;
    }
    for (int y = 0; y < GFX_H; y++)
        sky[y] = gfx_blend(sky_bottom[theme], sky_top[theme], (uint32_t)(y * 32 / (GFX_H - 1)));
}

static void blit_tile(int img, int x, int y)
{
    const uint16_t *src = tcache[img];
    int x0 = x < 0 ? -x : 0, x1 = x + FL_TILE > GFX_W ? GFX_W - x : FL_TILE;
    int y0 = y < 0 ? -y : 0, y1 = y + FL_TILE > GFX_H ? GFX_H - y : FL_TILE;
    if (x0 >= x1 || y0 >= y1)
        return;
    for (int j = y0; j < y1; j++)
    {
        const uint16_t *s = src + j * FL_TILE + x0;
        uint16_t *d = &gfx_fb[y + j][x + x0];
        int n = x1 - x0;
        if (topaque[img])
            memcpy(d, s, (size_t)n * 2);
        else
            for (int i = 0; i < n; i++)
                if (s[i] != KEY)
                    d[i] = s[i];
    }
}

/* Dessin agrandi d'un nombre entier de fois (écrans titre et intro) */
static void draw_scaled(const art_t *a, int x, int y, int flip, int scale)
{
    for (int j = 0; j < a->h; j++)
        for (int i = 0; i < a->w; i++)
        {
            char c = a->pix[j * a->w + ((flip & 1) ? a->w - 1 - i : i)];
            if (c != '.' && c != ' ')
                gfx_fill(x + i * scale, y + j * scale, scale, scale, fa_lut[(uint8_t)c & 127]);
        }
}

/* ---- Fond ---------------------------------------------------------------------------- */

static uint32_t hash(uint32_t x)
{
    x ^= x >> 16; x *= 0x7feb352dU; x ^= x >> 15; x *= 0x846ca68bU; x ^= x >> 16;
    return x;
}

/* Colonne de couleur unie de y0 jusqu'au bas de l'écran, liseré clair en haut */
static void column(int x, int y0, uint16_t col, uint16_t edge)
{
    if (y0 < FL_HUD_H) y0 = FL_HUD_H;
    for (int y = y0; y < GFX_H; y++)
        gfx_fb[y][x] = (y < y0 + 2) ? edge : col;
}

static void cloud(int cx, int cy, int s, uint16_t col, uint16_t shade)
{
    gfx_disc(cx - 2 * s, cy + s / 2, s + 1, shade);
    gfx_disc(cx + 2 * s, cy + s / 2, s + 1, shade);
    gfx_fill(cx - 2 * s, cy + s / 2, 4 * s, s + 2, shade);
    gfx_disc(cx - 2 * s, cy + s / 2 - 1, s, col);
    gfx_disc(cx, cy - s / 2, s + s / 2, col);
    gfx_disc(cx + 2 * s, cy + s / 2 - 1, s, col);
    gfx_fill(cx - 2 * s, cy + s / 2 - 1, 4 * s, s, col);
}

void fd_background(int theme, float cam_x, uint32_t steps)
{
    if (theme != cur_theme)
        fd_level_init(theme);
    for (int y = 0; y < GFX_H; y++)
    {
        uint16_t c = sky[y];
        uint32_t cc = c | ((uint32_t)c << 16);
        uint32_t *p = (uint32_t *)gfx_fb[y];
        for (int x = 0; x < GFX_W / 2; x++)
            p[x] = cc;
    }

    switch (theme)
    {
        case TH_MEADOW:
        {
            /* nuages */
            for (int i = 0; i < 6; i++)
            {
                int span = GFX_W + 120;
                int cx = (int)(i * 97 + 40 - cam_x * 0.12f - steps * 0.05f);
                cx = ((cx % span) + span) % span - 60;
                int cy = 60 + (int)(hash(i) % 70);
                cloud(cx, cy, 6 + (int)(hash(i + 9) % 4), RGB565(255, 255, 255), RGB565(200, 224, 246));
            }
            for (int x = 0; x < GFX_W; x++)
            {
                float wx = x + cam_x * 0.25f;
                int h1 = 180 + (int)(28 * sinf(wx * 0.011f) + 14 * sinf(wx * 0.029f + 1.3f) + 6 * sinf(wx * 0.07f));
                column(x, h1, RGB565(120, 170, 210), RGB565(170, 210, 236));
                float wz = x + cam_x * 0.5f;
                int h2 = 236 + (int)(18 * sinf(wz * 0.018f + 0.5f) + 9 * sinf(wz * 0.047f));
                column(x, h2, RGB565(92, 176, 96), RGB565(150, 220, 120));
            }
            /* arbres ronds sur la colline proche */
            for (int i = -1; i < 6; i++)
            {
                float base = floorf(cam_x * 0.5f / 64.0f) + i;
                if (hash((uint32_t)(int)base) % 3 == 0)
                    continue;
                int wx = (int)(base * 64 + (hash((uint32_t)(int)base + 77) % 40));
                int x = (int)(wx - cam_x * 0.5f);
                float wz = (float)wx;
                int h2 = 236 + (int)(18 * sinf(wz * 0.018f + 0.5f) + 9 * sinf(wz * 0.047f));
                gfx_fill(x - 1, h2 - 10, 3, 12, RGB565(110, 80, 60));
                gfx_disc(x, h2 - 16, 9, RGB565(60, 150, 70));
                gfx_disc(x - 2, h2 - 19, 5, RGB565(100, 190, 90));
            }
            break;
        }
        case TH_CAVE:
        {
            for (int x = 0; x < GFX_W; x++)
            {
                float wx = x + cam_x * 0.3f;
                /* stalactites : pointes en haut */
                float s1 = fabsf(sinf(wx * 0.045f)) * fabsf(sinf(wx * 0.013f + 2.0f));
                int hs = FL_HUD_H + 20 + (int)(70 * s1 * s1);
                for (int y = FL_HUD_H; y < hs && y < GFX_H; y++)
                    gfx_fb[y][x] = (y > hs - 3) ? RGB565(70, 54, 98) : RGB565(44, 32, 66);
                int hb = 200 + (int)(40 * fabsf(sinf(wx * 0.021f + 0.7f)) - 30 * fabsf(sinf(wx * 0.06f)));
                column(x, hb, RGB565(40, 30, 62), RGB565(70, 54, 98));
            }
            /* cristaux qui scintillent */
            for (int i = 0; i < 14; i++)
            {
                uint32_t h = hash(i * 31 + 5);
                int span = GFX_W + 40;
                int x = (int)((h % 400) - cam_x * 0.3f);
                x = ((x % span) + span) % span - 20;
                int y = FL_HUD_H + 60 + (int)((h >> 9) % 150);
                int tw = (int)((steps / 6 + h) % 24);
                uint16_t c = tw < 3 ? C_WHITE : ((h >> 4) & 1 ? RGB565(120, 230, 255) : RGB565(230, 130, 255));
                gfx_fill(x, y - 2, 1, 5, c);
                gfx_fill(x - 2, y, 5, 1, c);
            }
            break;
        }
        case TH_DESERT:
        {
            int sx = (int)(170 - cam_x * 0.04f);
            sx = ((sx % 400) + 400) % 400 - 80;
            gfx_disc(sx, 120, 34, RGB565(255, 214, 140));
            gfx_disc(sx, 120, 28, RGB565(255, 240, 180));
            for (int x = 0; x < GFX_W; x++)
            {
                float wx = x + cam_x * 0.2f;
                /* mesas : plateaux à bords raides */
                float m = sinf(wx * 0.012f) + 0.5f * sinf(wx * 0.031f + 1.0f);
                int h1 = m > 0.35f ? 160 + (int)(10 * sinf(wx * 0.05f)) : 214;
                if (m > 0.25f && m <= 0.35f)
                    h1 = 160 + (int)((0.35f - m) * 540);
                column(x, h1, RGB565(196, 104, 92), RGB565(236, 150, 120));
                float wz = x + cam_x * 0.5f;
                int h2 = 238 + (int)(14 * sinf(wz * 0.016f) + 7 * sinf(wz * 0.043f + 2.0f));
                column(x, h2, RGB565(236, 178, 104), RGB565(255, 214, 150));
            }
            break;
        }
        case TH_FOREST:
        {
            for (int x = 0; x < GFX_W; x++)
            {
                /* troncs lointains sous un feuillage continu */
                float wx = x + cam_x * 0.15f;
                int a = ((int)wx) % 70;
                if (a < 0) a += 70;
                int canopy = FL_HUD_H + 50 + (int)(16 * sinf(wx * 0.05f) + 8 * sinf(wx * 0.13f));
                for (int y = FL_HUD_H; y < canopy; y++)
                    gfx_fb[y][x] = (y > canopy - 3) ? RGB565(90, 160, 100) : RGB565(56, 116, 76);
                if (a < 9)
                    column(x, canopy, RGB565(84, 128, 94), RGB565(84, 128, 94));
                /* gros troncs proches */
                float wz = x + cam_x * 0.4f;
                int b = ((int)wz) % 120;
                if (b < 0) b += 120;
                if (b < 18)
                    column(x, FL_HUD_H, b < 3 || b > 14 ? RGB565(44, 30, 24) : RGB565(78, 56, 40), RGB565(78, 56, 40));
                int h3 = 252 + (int)(8 * sinf(wz * 0.04f) + 5 * sinf(wz * 0.11f));
                column(x, h3, RGB565(40, 92, 52), RGB565(80, 150, 80));
            }
            /* feuillage des gros troncs */
            for (int i = -1; i < 4; i++)
            {
                float base = floorf(cam_x * 0.4f / 120.0f) + i;
                int cx = (int)(base * 120 + 9 - cam_x * 0.4f);
                gfx_disc(cx, FL_HUD_H + 18, 34, RGB565(38, 96, 54));
                gfx_disc(cx - 22, FL_HUD_H + 34, 20, RGB565(46, 112, 62));
                gfx_disc(cx + 24, FL_HUD_H + 30, 22, RGB565(46, 112, 62));
            }
            /* lucioles */
            for (int i = 0; i < 12; i++)
            {
                uint32_t h = hash(i * 17 + 3);
                int span = GFX_W + 20;
                int x = (int)((h % 400) - cam_x * 0.3f + 10 * sinf(steps * 0.02f + i));
                x = ((x % span) + span) % span - 10;
                int y = 120 + (int)((h >> 9) % 120) + (int)(6 * sinf(steps * 0.03f + i * 2));
                if (((steps / 8 + h) % 16) < 11)
                    gfx_fill(x, y, 2, 2, RGB565(230, 255, 140));
            }
            break;
        }
        case TH_SNOW:
        {
            for (int x = 0; x < GFX_W; x++)
            {
                /* montagnes enneigées en dents de scie */
                float wx = x + cam_x * 0.12f;
                float t = fmodf(wx, 160.0f) / 80.0f;
                if (t < 0) t += 2.0f;
                float tri = 1.0f - fabsf(t - 1.0f);
                int h1 = 210 - (int)(90 * tri) + (int)(6 * sinf(wx * 0.09f));
                for (int y = h1 < FL_HUD_H ? FL_HUD_H : h1; y < GFX_H; y++)
                    gfx_fb[y][x] = (y < h1 + 14 + (int)(5 * sinf(wx * 0.3f))) ? RGB565(250, 252, 255) : RGB565(140, 166, 210);
                float wz = x + cam_x * 0.4f;
                int h2 = 240 + (int)(14 * sinf(wz * 0.017f) + 6 * sinf(wz * 0.05f));
                column(x, h2, RGB565(220, 234, 250), RGB565(255, 255, 255));
            }
            /* sapins sur les collines */
            for (int i = -1; i < 6; i++)
            {
                float base = floorf(cam_x * 0.4f / 56.0f) + i;
                if (hash((uint32_t)(int)base) % 3 == 0)
                    continue;
                int wx = (int)(base * 56 + (hash((uint32_t)(int)base + 5) % 30));
                int x = (int)(wx - cam_x * 0.4f);
                int h2 = 240 + (int)(14 * sinf(wx * 0.017f) + 6 * sinf(wx * 0.05f));
                for (int j = 0; j < 26; j++)
                    gfx_fill(x - j / 3, h2 - 30 + j, 2 * (j / 3) + 1, 1, (j % 9) < 2 ? RGB565(240, 248, 255) : RGB565(40, 96, 80));
                gfx_fill(x - 1, h2 - 4, 3, 6, RGB565(100, 70, 50));
            }
            /* flocons */
            for (int i = 0; i < 40; i++)
            {
                uint32_t h = hash(i * 29 + 11);
                int span = GFX_W + 8;
                int x = (int)((h % 500) - cam_x * 0.5f + 8 * sinf(steps * 0.03f + i));
                x = ((x % span) + span) % span - 4;
                int sp = GFX_H - FL_HUD_H;
                int y = FL_HUD_H + (int)(((h >> 8) % sp + steps * (0.4f + (h & 3) * 0.15f))) % sp;
                gfx_fill(x, y, (h & 4) ? 2 : 1, (h & 4) ? 2 : 1, C_WHITE);
            }
            break;
        }
        case TH_SKY:
        {
            int sx = (int)(60 - cam_x * 0.03f);
            sx = ((sx % 400) + 400) % 400 - 80;
            gfx_disc(sx, 100, 26, RGB565(255, 246, 200));
            gfx_disc(sx, 100, 21, RGB565(255, 255, 236));
            for (int layer = 0; layer < 2; layer++)
            {
                float par = layer ? 0.3f : 0.1f;
                for (int i = 0; i < 6; i++)
                {
                    int span = GFX_W + 140;
                    int cx = (int)(i * 89 + layer * 41 - cam_x * par - steps * (0.03f + layer * 0.03f));
                    cx = ((cx % span) + span) % span - 70;
                    int cy = (layer ? 150 : 70) + (int)(hash(i + layer * 7) % 60);
                    int sz = (layer ? 8 : 5) + (int)(hash(i + 31) % 3);
                    cloud(cx, cy, sz, layer ? RGB565(255, 255, 255) : RGB565(246, 236, 250),
                          layer ? RGB565(214, 218, 246) : RGB565(226, 214, 240));
                }
            }
            for (int x = 0; x < GFX_W; x++)
            {
                /* mer de nuages en bas */
                float wz = x + cam_x * 0.5f;
                int h = 268 + (int)(8 * fabsf(sinf(wz * 0.045f)) + 5 * sinf(wz * 0.11f));
                column(x, h, RGB565(250, 244, 255), RGB565(255, 255, 255));
            }
            break;
        }
        case TH_VOLCANO:
        {
            int vx = (int)(150 - cam_x * 0.06f);
            vx = ((vx % 480) + 480) % 480 - 120;
            for (int x = 0; x < GFX_W; x++)
            {
                /* volcan lointain */
                int d = x - vx;
                if (d < 0) d = -d;
                int h1 = d < 22 ? 130 : 130 + (int)((d - 22) * 1.1f);
                if (h1 < GFX_H)
                    column(x, h1, RGB565(66, 22, 28), d < 22 ? RGB565(255, 120, 40) : RGB565(110, 36, 36));
                /* rochers déchiquetés proches */
                float wz = x + cam_x * 0.35f;
                int h2 = 236 + (int)(22 * fabsf(sinf(wz * 0.04f)) - 12 * fabsf(sinf(wz * 0.13f)));
                column(x, h2, RGB565(36, 14, 20), RGB565(90, 30, 30));
            }
            /* fumée et lueur du cratère */
            for (int i = 0; i < 5; i++)
            {
                int t = (int)((steps / 2 + i * 40) % 200);
                gfx_disc(vx + (int)(t * 0.15f) + i * 3, 124 - t / 2, 8 + t / 14, RGB565(80, 52, 56));
            }
            gfx_fill_blend(vx - 20, 128, 40, 6, RGB565(255, 200, 80), 16);
            /* braises qui montent */
            for (int i = 0; i < 30; i++)
            {
                uint32_t h = hash(i * 23 + 7);
                int span = GFX_W + 8;
                int x = (int)((h % 500) - cam_x * 0.4f + 6 * sinf(steps * 0.05f + i));
                x = ((x % span) + span) % span - 4;
                int sp = GFX_H - FL_HUD_H;
                int y = GFX_H - 1 - (int)(((h >> 8) % sp + steps * (0.5f + (h & 3) * 0.2f))) % sp;
                gfx_fill(x, y, 1, 2, (h & 8) ? RGB565(255, 220, 90) : RGB565(255, 120, 40));
            }
            break;
        }
        case TH_FACTORY:
        {
            /* soleil couchant voilé */
            int sx = (int)(180 - cam_x * 0.03f);
            sx = ((sx % 420) + 420) % 420 - 90;
            gfx_disc(sx, 150, 30, RGB565(255, 190, 110));
            gfx_disc(sx, 150, 24, RGB565(255, 220, 150));
            /* cheminées et leur fumée, derrière les ateliers */
            for (int i = -1; i < 4; i++)
            {
                float base = floorf(cam_x * 0.2f / 90.0f) + i;
                uint32_t h = hash((uint32_t)(int)base * 3 + 1);
                int x = (int)(base * 90 + 30 + h % 30 - cam_x * 0.2f);
                int top = 96 + (int)(h % 40);
                gfx_fill(x - 4, top, 9, GFX_H - top, RGB565(74, 42, 60));
                gfx_fill(x - 5, top, 11, 4, RGB565(110, 60, 70));
                gfx_fill(x - 4, top + 8, 9, 3, RGB565(200, 70, 60));
                for (int k = 0; k < 4; k++)
                {
                    int t = (int)((steps / 2 + k * 30 + h % 30) % 120);
                    gfx_disc(x + t / 5 + (int)(3 * sinf((t + k * 40) * 0.08f)), top - 6 - t / 2, 4 + t / 16,
                             RGB565(150, 110, 120));
                }
            }
            for (int x = 0; x < GFX_W; x++)
            {
                /* ateliers aux toits en dents de scie */
                int wx = (int)(x + cam_x * 0.2f);
                int block = wx >= 0 ? wx / 64 : (wx - 63) / 64;
                int in = wx - block * 64;
                int base = 176 + (int)(hash((uint32_t)block * 5 + 2) % 30);
                int top = base - (in % 16) / 2;
                column(x, top, RGB565(90, 50, 72), RGB565(130, 74, 96));
                /* fenêtres allumées */
                if ((in % 16) >= 6 && (in % 16) < 10 && (hash((uint32_t)block * 11 + (uint32_t)(in / 16)) & 1))
                    gfx_fill(x, base + 14, 1, 6, RGB565(255, 200, 100));
                /* poutrelles proches */
                float wz = x + cam_x * 0.45f;
                int h2 = 246 + (int)(10 * sinf(wz * 0.02f) + 5 * sinf(wz * 0.07f));
                column(x, h2, RGB565(50, 34, 48), RGB565(84, 58, 74));
                int gz = ((int)wz) % 48;
                if (gz < 0) gz += 48;
                if (gz < 3)
                    for (int y = h2 - 34; y < h2; y++)
                        gfx_fb[y][x] = RGB565(60, 40, 56);
            }
            break;
        }
        case TH_CANDY:
        {
            /* petits nuages qui passent */
            for (int i = 0; i < 5; i++)
            {
                int span = GFX_W + 120;
                int cx = (int)(i * 103 + 20 - cam_x * 0.1f - steps * 0.06f);
                cx = ((cx % span) + span) % span - 60;
                int cy = 56 + (int)(hash(i + 3) % 60);
                cloud(cx, cy, 5 + (int)(hash(i + 13) % 3), RGB565(255, 255, 255), RGB565(246, 214, 240));
            }
            for (int x = 0; x < GFX_W; x++)
            {
                /* collines rayées comme des sucres d'orge */
                float wx = x + cam_x * 0.2f;
                int h1 = 186 + (int)(24 * sinf(wx * 0.014f) + 10 * sinf(wx * 0.037f + 0.8f));
                if (h1 < FL_HUD_H) h1 = FL_HUD_H;
                int iw = (int)wx;
                for (int y = h1; y < GFX_H; y++)
                    gfx_fb[y][x] = y < h1 + 2 ? RGB565(255, 250, 252)
                                 : (((iw + y) / 9) & 1) ? RGB565(255, 176, 214) : RGB565(255, 232, 244);
                float wz = x + cam_x * 0.45f;
                int h2 = 248 + (int)(10 * sinf(wz * 0.022f + 1.0f) + 5 * sinf(wz * 0.06f));
                column(x, h2, RGB565(140, 222, 190), RGB565(200, 255, 230));
            }
            /* sucettes sur la colline proche */
            for (int i = -1; i < 5; i++)
            {
                float base = floorf(cam_x * 0.45f / 72.0f) + i;
                uint32_t h = hash((uint32_t)(int)base + 41);
                if (h % 3 == 0)
                    continue;
                int wx = (int)(base * 72 + h % 36);
                int x = (int)(wx - cam_x * 0.45f);
                int h2 = 248 + (int)(10 * sinf(wx * 0.022f + 1.0f) + 5 * sinf(wx * 0.06f));
                int top = h2 - 34 - (int)(h % 12);
                gfx_fill(x - 1, top, 3, h2 - top, RGB565(255, 255, 255));
                static const uint16_t swirl[3][2] = {
                    {RGB565(255, 80, 140), RGB565(255, 200, 220)},
                    {RGB565(120, 200, 255), RGB565(230, 246, 255)},
                    {RGB565(255, 190, 60), RGB565(255, 240, 180)}};
                const uint16_t *sc = swirl[(h >> 4) % 3];
                for (int r = 11; r > 0; r -= 3)
                    gfx_disc(x, top - 8, r, ((r / 3) & 1) ? sc[0] : sc[1]);
            }
            break;
        }
        case TH_WATER:
        {
            /* rayons de lumière qui descendent de la surface */
            for (int i = 0; i < 6; i++)
            {
                int bx = (int)(i * 53 - cam_x * 0.08f + 10 * sinf(steps * 0.01f + i));
                bx = ((bx % 320) + 320) % 320 - 40;
                for (int y = FL_HUD_H; y < GFX_H; y += 2)
                {
                    int x0 = bx + (y - FL_HUD_H) / 3;
                    gfx_fill_blend(x0, y, 14 + (i & 1) * 8, 2, RGB565(200, 240, 255), 4);
                }
            }
            for (int x = 0; x < GFX_W; x++)
            {
                /* rochers lointains, puis récif proche */
                float wx = x + cam_x * 0.2f;
                int h1 = 200 + (int)(26 * sinf(wx * 0.012f) + 12 * sinf(wx * 0.041f + 0.5f));
                column(x, h1, RGB565(30, 76, 120), RGB565(22, 60, 100));
                float wz = x + cam_x * 0.45f;
                int h2 = 256 + (int)(12 * sinf(wz * 0.02f + 1.3f) + 6 * sinf(wz * 0.07f));
                column(x, h2, RGB565(40, 96, 110), RGB565(26, 70, 86));
            }
            /* algues qui ondulent sur le récif proche */
            for (int i = -1; i < 9; i++)
            {
                float base = floorf(cam_x * 0.45f / 30.0f) + i;
                uint32_t h = hash((uint32_t)(int)base + 77);
                if (h % 3 == 0)
                    continue;
                int wx = (int)(base * 30 + h % 20);
                int x = (int)(wx - cam_x * 0.45f);
                int h2 = 256 + (int)(12 * sinf(wx * 0.02f + 1.3f) + 6 * sinf(wx * 0.07f));
                int len = 20 + (int)(h % 26);
                for (int k = 0; k < len; k += 2)
                {
                    int sx = x + (int)(3.0f * sinf(steps * 0.05f + k * 0.25f + i) * k / len);
                    gfx_fill(sx, h2 - k, 2, 2, (k / 6) & 1 ? RGB565(60, 170, 90) : RGB565(40, 130, 70));
                }
            }
            /* bulles qui montent */
            for (int i = 0; i < 18; i++)
            {
                uint32_t h = hash(i * 31 + 5);
                int sp = GFX_H - FL_HUD_H;
                int y = GFX_H - (int)((h % sp) + steps * (0.5f + (h & 3) * 0.2f)) % sp;
                int x = (int)((h >> 8) % 260) - 10 + (int)(3 * sinf(steps * 0.07f + i)) - (int)(cam_x * 0.3f) % 260;
                x = ((x % 260) + 260) % 260 - 10;
                gfx_disc(x, y, 1 + (int)(h & 1), RGB565(190, 230, 255));
            }
            break;
        }
        case TH_NIGHT:
        default:
        {
            for (int i = 0; i < 70; i++)
            {
                uint32_t h = hash(i * 13 + 1);
                int span = GFX_W + 8;
                int x = (int)((h % 600) - cam_x * 0.05f);
                x = ((x % span) + span) % span - 4;
                int y = FL_HUD_H + (int)((h >> 10) % 170);
                int tw = (int)((steps / 5 + (h >> 3)) % 40);
                uint16_t c = tw < 4 ? RGB565(120, 120, 160) : (((h >> 6) & 3) == 0 ? C_WHITE : RGB565(200, 200, 240));
                if (x >= 0 && x < GFX_W)
                    gfx_fb[y][x] = c;
            }
            int mx = (int)(60 - cam_x * 0.03f);
            mx = ((mx % 360) + 360) % 360 - 60;
            gfx_disc(mx, 92, 22, RGB565(246, 244, 214));
            gfx_disc(mx + 8, 86, 18, sky[86]);   /* croissant */
            for (int x = 0; x < GFX_W; x++)
            {
                /* château lointain : tours crénelées */
                int wx = (int)(x + cam_x * 0.3f);
                int block = wx / 48;
                uint32_t h = hash((uint32_t)block * 7 + 3);
                int top = 150 + (int)(h % 60);
                int in = wx % 48;
                if (in < 0) in += 48;
                if (in < 8 || in > 40) top += 30;
                else if ((in / 4) & 1) top += 4;
                column(x, top, RGB565(30, 28, 70), RGB565(50, 46, 100));
                /* fenêtres allumées */
                if (in >= 18 && in < 22 && (h >> 8) % 3 == 0)
                {
                    int wy = top + 20 + (int)((h >> 12) % 20);
                    if (wy + 6 < GFX_H)
                        gfx_fill(x, wy, 1, 6, RGB565(255, 220, 120));
                }
                float wz = x + cam_x * 0.5f;
                int h2 = 246 + (int)(12 * sinf(wz * 0.02f) + 6 * sinf(wz * 0.05f));
                column(x, h2, RGB565(20, 44, 54), RGB565(34, 70, 76));
            }
            break;
        }
    }
}

/* ---- Cases --------------------------------------------------------------------------- */

static int is_ground(const game_t *g, int c, int r)
{
    if (r < 0)
        return 1;
    return fs_tile(g, c, r) == T_GROUND;
}

static void draw_door(int x, int y, uint32_t steps)
{
    /* arche de pierre de 2 cases de haut, tourbillon de couleurs dedans */
    int h = 2 * FL_TILE;
    for (int j = 0; j < h; j++)
    {
        int yy = y + j;
        if (yy < FL_HUD_H || yy >= GFX_H)
            continue;
        for (int i = 0; i < FL_TILE; i++)
        {
            int xx = x + i;
            if (xx < 0 || xx >= GFX_W)
                continue;
            float dx = i - 7.5f, dy = j - 8.0f;
            float r = j < 8 ? sqrtf(dx * dx + dy * dy) : fabsf(dx);
            if (r > 8.0f)
                continue;
            if (r > 6.0f)
            {
                gfx_fb[yy][xx] = r > 7.3f ? fa_lut['0'] : fa_lut['s'];
                continue;
            }
            float a = atan2f(dy, dx) * 2 + r * 0.9f - steps * 0.15f;
            float v = 0.5f + 0.5f * sinf(a);
            gfx_fb[yy][xx] = gfx_blend(RGB565(255, 240, 160), RGB565(160, 60, 240), (uint32_t)(v * 32));
        }
    }
}

/* ordonnée à l'écran du haut de la carte (HUD moins la caméra verticale) */
static int wy0 = FL_HUD_H;

static void draw_tiles(const game_t *g)
{
    int cam = (int)floorf(g->cam_x);
    int c0 = cam / FL_TILE, c1 = (cam + FL_VIEW_W) / FL_TILE;
    int qframe = (g->steps / 10) % 4;
    static const uint8_t qimg[4] = {TI_Q0, TI_Q1, TI_Q2, TI_Q1};
    int lava = (g->steps / 20) & 1;

    int r0 = (int)floorf(g->cam_y) / FL_TILE;
    for (int r = r0; r <= r0 + FL_VIEW_H / FL_TILE && r < g->h; r++)
    {
        int y = wy0 + r * FL_TILE;
        for (int c = c0; c <= c1; c++)
        {
            tile_t t = fs_tile(g, c, r);
            if (t == T_EMPTY || c < 0 || c >= g->w)
                continue;
            int x = c * FL_TILE - cam;
            int yo = y;
            for (int i = 0; i < FL_NB_BUMP; i++)
                if (g->bumps[i].timer > 0 && g->bumps[i].col == c && g->bumps[i].row == r)
                    yo -= (int)(6 * sinf(3.14159f * (10 - g->bumps[i].timer) / 10.0f));
            int img = -1;
            switch (t)
            {
                case T_GROUND:
                {
                    int air_l = !is_ground(g, c - 1, r) && !fs_solid(g, c - 1, r);
                    int air_r = !is_ground(g, c + 1, r) && !fs_solid(g, c + 1, r);
                    if (!is_ground(g, c, r - 1))
                        img = air_l ? TI_GRASS_L : (air_r ? TI_GRASS_R : TI_GRASS);
                    else
                    {
                        img = TI_DIRT;
                        blit_tile(img, x, yo);
                        if (air_l) gfx_fill(x, yo, 1, FL_TILE, fa_lut['0']);
                        if (air_r) gfx_fill(x + FL_TILE - 1, yo, 1, FL_TILE, fa_lut['0']);
                        img = -1;
                    }
                    if (img == TI_GRASS_L && air_r)
                    {
                        blit_tile(img, x, yo);
                        gfx_fill(x + FL_TILE - 1, yo, 1, FL_TILE, fa_lut['0']);
                        img = -1;
                    }
                    break;
                }
                case T_STONE:    img = TI_STONE; break;
                case T_BRICK:
                case T_QMULTI:   img = TI_BRICK; break;
                case T_QGEM:
                case T_QPOWER:
                case T_QLIFE:
                case T_QSTAR:    img = qimg[qframe]; break;
                case T_USED:     img = TI_USED; break;
                case T_PLANK:    img = TI_PLANK; break;
                case T_SPIKE:    img = TI_SPIKE; break;
                case T_SPRING:
                    img = (g->spring_anim > 0 && g->spring_col == c && g->spring_row == r) ? TI_SPRING_DOWN : TI_SPRING;
                    break;
                case T_COL_TOP:  img = TI_COL_TOP; break;
                case T_COL:      img = TI_COL; break;
                case T_LAVA_TOP: img = lava ? TI_LAVA_TOP1 : TI_LAVA_TOP0; break;
                case T_LAVA:     img = TI_LAVA; break;
                case T_CHECK:    img = TI_CHECK; break;
                case T_CHECK_ON: img = TI_CHECK_ON; break;
                case T_DECO_BUSH: img = TI_BUSH; break;
                case T_DECO_TUFT: img = TI_TUFT; break;
                case T_DECO_SIGN: img = TI_SIGN; break;
                case T_QGIANT:   img = TI_QGIANT; break;
                case T_SWITCH:   img = TI_SWITCH; break;
                case T_RED_ON:   img = TI_RED_ON; break;
                case T_RED_OFF:  img = TI_RED_OFF; break;
                case T_BLUE_ON:  img = TI_BLUE_ON; break;
                case T_BLUE_OFF: img = TI_BLUE_OFF; break;
                case T_WARP:     img = TI_WARP; break;
                case T_GATE:     img = TI_GATE; break;
                case T_PIPE_TL:  img = TI_PIPE_TL; break;
                case T_PIPE_TR:  img = TI_PIPE_TR; break;
                case T_PIPE_L:   img = TI_PIPE_L; break;
                case T_PIPE_R:   img = TI_PIPE_R; break;
                case T_CANNON:   img = TI_CANNON; break;
                case T_TRAMP:
                {
                    /* une suite de 'j' forme une seule toile, qui s'enfonce toute entière */
                    int lt = fs_tile(g, c - 1, r) == T_TRAMP, rt = fs_tile(g, c + 1, r) == T_TRAMP;
                    int down = 0;
                    if (g->tramp_anim > 0 && g->tramp_row == r)
                    {
                        int a = c < g->tramp_col ? c : g->tramp_col, b = c < g->tramp_col ? g->tramp_col : c;
                        down = 1;
                        for (int k = a; k <= b; k++)
                            if (fs_tile(g, k, r) != T_TRAMP)
                                down = 0;
                    }
                    if (!lt && !rt)
                        img = down ? TI_TRAMP_DOWN : TI_TRAMP;
                    else
                        img = (!lt ? TI_TRAMP_L : !rt ? TI_TRAMP_R : TI_TRAMP_M) + down;
                }
                    break;
                case T_CLOUD:
                    blit_tile(TI_CLOUD, x, yo + (int)(1.5f * sinf(g->steps * 0.05f + c * 0.7f)));
                    break;
                case T_FCLOUD:
                {
                    /* tremble quand il va se dissiper */
                    int shake = 0;
                    for (int i = 0; i < FL_NB_FCLOUD; i++)
                        if (g->fcloud[i].timer > 0 && g->fcloud[i].col == c && g->fcloud[i].row == r)
                            shake = ((g->steps / 2) & 1) ? 1 : -1;
                    blit_tile(TI_FCLOUD, x + shake, yo + (int)(1.5f * sinf(g->steps * 0.05f + c * 0.7f)));
                    break;
                }
                case T_CRUMBLE:
                {
                    /* tremble avant de s'effondrer */
                    int shake = 0;
                    for (int i = 0; i < FL_NB_FCLOUD; i++)
                        if (g->fcloud[i].timer > 0 && g->fcloud[i].col == c && g->fcloud[i].row == r)
                            shake = ((g->steps / 2) & 1) ? 1 : -1;
                    blit_tile(TI_CRUMBLE, x + shake, yo);
                    break;
                }
                case T_FAN:
                {
                    img = ((g->steps / 3) & 1) ? TI_FAN1 : TI_FAN0;
                    /* filets de vent qui montent */
                    for (int k = 0; k < 4; k++)
                    {
                        int wy = yo - (int)((g->steps * 2 + k * 23) % (FL_TILE * 6));
                        if (wy > FL_HUD_H)
                            gfx_fill(x + 2 + k * 4, wy, 1, 5, RGB565(230, 240, 255));
                    }
                    break;
                }
                case T_CONV_R:
                case T_CONV_L:
                {
                    int f = (int)((g->steps / 4) & 3);
                    img = TI_CONV0 + (t == T_CONV_R ? 3 - f : f);
                    break;
                }
                case T_SPIKE_T:
                {
                    uint32_t ph = FL_SPIKE_PHASE(g->steps, c);
                    img = ph < 70 ? TI_SPIKE : (ph < 80 || ph >= 150) ? TI_SPIKE_HALF : TI_SPIKE_IN;
                    break;
                }
                case T_BLINK_A:
                case T_BLINK_B:
                    /* clignote juste avant de disparaître */
                    if (FL_BLINK_WARN(FL_BLINK_PH(g->steps), t == T_BLINK_A) && ((g->steps / 4) & 1))
                        img = t == T_BLINK_A ? TI_BLINK_A_OFF : TI_BLINK_B_OFF;
                    else
                        img = t == T_BLINK_A ? TI_BLINK_A : TI_BLINK_B;
                    break;
                case T_BLINK_A_OFF: img = TI_BLINK_A_OFF; break;
                case T_BLINK_B_OFF: img = TI_BLINK_B_OFF; break;
                case T_FCLOUD_OFF:
                    /* pointillés : il va revenir */
                    for (int i = 1; i < FL_TILE; i += 4)
                        gfx_fill(x + i, yo + 4, 2, 1, RGB565(255, 200, 230));
                    break;
                case T_STAR:
                {
                    int bob = (int)(2 * sinf(g->steps * 0.06f + c));
                    int saved = 0;
                    for (int k = 0; k < g->nb_star; k++)
                        if (g->star[k].col == c && g->star[k].row == r && (g->stars_saved & (1u << k)))
                            saved = 1;
                    if (saved)   /* déjà trouvée une autre fois : en creux */
                        fa_draw_flat(&fa_star, x, y + bob, 0, RGB565(150, 160, 210));
                    else
                    {
                        fa_draw(&fa_star, x, y + bob, 0);
                        if (((g->steps + c * 7) % 50) < 4)
                            gfx_fill(x + 4, y + bob + 5, 2, 2, C_WHITE);
                    }
                    break;
                }
                case T_GEM:
                    fa_draw(&fa_gem[(g->steps / 8) % 4], x, y + (int)(2 * sinf(g->steps * 0.08f + c)), 0);
                    break;
                case T_DOOR:
                    draw_door(x, y - FL_TILE, g->steps);
                    break;
                default: break;
            }
            if (img >= 0)
                blit_tile(img, x, yo);
            /* lueur de la lanterne allumée */
            if (t == T_CHECK_ON && ((g->steps / 4) & 7) < 6)
                gfx_fill_blend(x + 3, yo - 2, 10, 12, RGB565(255, 220, 120), 6);
        }
    }
}

/* ---- Entités --------------------------------------------------------------------------- */

static void ent_sprite(const ent_t *e, const art_t *a, int cam, int flip)
{
    int x = (int)floorf(e->x) + e->w / 2 - a->w / 2 - cam;
    int y = (int)floorf(e->y) + e->h - a->h + wy0;
    fa_draw(a, x, y, flip);
}

static void draw_ent(const game_t *g, const ent_t *e, int cam)
{
    int flip = e->dir > 0 ? 0 : 1;
    int f2 = (g->steps / 10) & 1;
    if (e->state == ES_FALLING)
        flip |= 2;
    switch (e->type)
    {
        case E_SLIME:
            ent_sprite(e, &fa_slime[e->state == ES_SQUASHED ? 2 : !e->on_ground && e->state == ES_ALIVE ? 3 : f2], cam, flip);
            break;
        case E_HEDGEHOG:
            ent_sprite(e, &fa_hedgehog[f2], cam, flip);
            break;
        case E_BEETLE:
        {
            int shell = e->state == ES_SHELL || e->state == ES_SHELL_SLIDE ||
                        (e->state == ES_FALLING && e->timer >= 0 && e->vx == 0);
            if (shell)
            {
                /* elle tremble avant de ressortir */
                int wob = (e->state == ES_SHELL && e->timer > 360 && ((g->steps / 3) & 1)) ? 1 : 0;
                ent_t tmp = *e;
                tmp.x += wob;
                ent_sprite(&tmp, &fa_beetle[2], cam, flip);
            }
            else
                ent_sprite(e, &fa_beetle[f2], cam, flip);
            break;
        }
        case E_BIRD:
            ent_sprite(e, &fa_bird[(g->steps / 8) & 1], cam, flip);
            break;
        case E_BAT:
            ent_sprite(e, e->state == ES_WAIT ? &fa_bat[0] : &fa_bat[1 + ((g->steps / 6) & 1)], cam, flip);
            break;
        case E_BERRY:
            ent_sprite(e, &fa_berry, cam, 0);
            break;
        case E_CHILI:
            ent_sprite(e, &fa_chili, cam, (g->steps / 16) & 1);
            break;
        case E_HEART:
            ent_sprite(e, &fa_heart, cam, 0);
            break;
        case E_ACORN:
            ent_sprite(e, &fa_acorn, cam, 0);
            break;
        case E_CRUSHER:
            ent_sprite(e, &fa_crusher[e->state == ES_SWOOP || e->state == ES_SHELL], cam, 0);
            break;
        case E_FIREBAR:
            for (int k = 1; k <= 4; k++)
            {
                int fx = (int)floorf(e->x + cosf(e->vx) * (k * 8 - 2)) - cam;
                int fy = (int)floorf(e->y + sinf(e->vx) * (k * 8 - 2)) + wy0;
                fa_draw(&fa_flame[((g->steps / 4) + k) & 1], fx - 4, fy - 4, 0);
            }
            break;
        case E_LAVABALL:
            if (e->state != ES_WAIT)
            {
                ent_sprite(e, &fa_lavaball[(g->steps / 5) & 1], cam, e->vy > 0 ? 2 : 0);
                if (e->vy < 0 && (g->steps & 2))   /* traînée */
                    gfx_fill((int)floorf(e->x) + 4 - cam, (int)floorf(e->y) + e->h + wy0, 4, 3, RGB565(255, 150, 40));
            }
            break;
        case E_GHOST:
        {
            ent_t tmp = *e;
            tmp.y += 2.0f * sinf(g->steps * 0.08f);
            ent_sprite(&tmp, &fa_ghost[e->state == ES_WAIT], cam, (e->dir > 0 ? 1 : 0) | (flip & 2));
            break;
        }
        case E_FROG:
            ent_sprite(e, &fa_frog[!e->on_ground], cam, (e->dir > 0 ? 1 : 0) | (flip & 2));
            break;
        case E_FISH:
            ent_sprite(e, &fa_fish[(g->steps / 10) & 1], cam, (e->dir > 0 ? 1 : 0) | (flip & 2));
            break;
        case E_JELLY:
            /* se contracte en montant */
            ent_sprite(e, &fa_jelly[cosf(e->timer * 0.035f) > 0.3f], cam, flip & 2);
            break;
        case E_STORM:
            ent_sprite(e, &fa_storm[e->state == ES_WAIT && ((g->steps / 3) & 1)], cam, flip & 2);
            break;
        case E_BOLT:
            if ((g->steps / 2) & 1)
                ent_sprite(e, &fa_bolt, cam, 0);
            else
                ent_sprite(e, &fa_bolt, cam, 1);
            break;
        case E_ROCKET:
        {
            ent_sprite(e, &fa_rocket, cam, flip);
            if (e->state != ES_FALLING)
            {
                /* flamme du réacteur */
                int fx = e->dir > 0 ? (int)floorf(e->x) - 4 - cam : (int)floorf(e->x) + e->w + 1 - cam;
                int fy = (int)floorf(e->y) + wy0 + 3;
                int len = 3 + (int)((g->steps / 2) & 1);
                gfx_fill(e->dir > 0 ? fx - len + 4 : fx, fy, len, 4, RGB565(255, 150, 40));
                gfx_fill(e->dir > 0 ? fx + 2 : fx, fy + 1, 2, 2, RGB565(255, 240, 160));
            }
            break;
        }
        case E_PLANT:
        {
            /* tournée vers Filou, bouche qui claque ; le tuyau la cache en partie */
            const art_t *a = &fa_plant[(g->steps / 12) & 1];
            int pflip = (g->p.x + g->p.w / 2 < e->x + e->w / 2) ? 1 : 0;
            if (e->state == ES_FALLING)
                pflip |= 2;
            fa_draw(a, (int)floorf(e->x) + e->w / 2 - 8 - cam, (int)floorf(e->y) + wy0, pflip);
            break;
        }
        case E_SUPER:
        {
            /* étoile arc-en-ciel : ses couleurs tournent */
            uint16_t sy = fa_lut['Y'], sq = fa_lut['q'], sQ = fa_lut['Q'];
            int hue = (int)(g->steps * 18);
            fa_lut['Y'] = fa_hue(hue, 110, 255);
            fa_lut['q'] = fa_hue(hue, 40, 190);
            fa_lut['Q'] = fa_hue(hue, 200, 255);
            ent_sprite(e, &fa_star, cam, 0);
            fa_lut['Y'] = sy;
            fa_lut['q'] = sq;
            fa_lut['Q'] = sQ;
            break;
        }
        case E_BOSS:
        {
            if (e->state == ES_WAIT && ((g->steps / 3) & 1))
            {
                /* sonné : clignote en blanc */
                int x = (int)floorf(e->x) + e->w / 2 - 16 - cam;
                int y = (int)floorf(e->y) + e->h - 32 + wy0;
                fa_draw_flat(&fa_boss[2], x, y, flip, C_WHITE);
            }
            else if (e->state == ES_WAIT || e->state == ES_FALLING)
                ent_sprite(e, &fa_boss[2], cam, flip);
            else
                ent_sprite(e, &fa_boss[e->on_ground ? (g->steps / 12) & 1 : 0], cam, flip);
            if (e->state != ES_FALLING)
            {
                /* points de vie au-dessus de sa tête */
                int bx = (int)floorf(e->x) + e->w / 2 - cam - g->boss_max * 4;
                int by = (int)floorf(e->y) + wy0 - 14;
                for (int i = 0; i < g->boss_max; i++)
                    gfx_fill(bx + i * 8, by, 6, 4, i < g->boss_hp ? RGB565(255, 80, 80) : RGB565(70, 50, 70));
            }
            break;
        }
        case E_FIREBALL:
            ent_sprite(e, &fa_fireball[(g->steps / 4) & 1], cam, ((g->steps / 8) & 1) ? 3 : 0);
            break;
        case E_PLAT_H:
        case E_PLAT_V:
            for (int i = 0; i < 3; i++)
                fa_draw(&fa_plat, (int)floorf(e->x) + i * 16 - cam, (int)floorf(e->y) + wy0, 0);
            break;
        default:
            break;
    }
}

/* ---- Filou ---------------------------------------------------------------------------- */

static const art_t *player_art(const game_t *g, int *form_out)
{
    const player_t *p = &g->p;
    int form = p->form;
    /* changement de forme : alterne les deux tailles */
    if (p->grow > 0 && ((p->grow / 4) & 1))
        form = form == FORM_SMALL ? FORM_BIG : FORM_SMALL;
    *form_out = form;
    const art_t *set = fa_player(g->skin, form != FORM_SMALL);

    if (g->state == GS_DYING)
        return &fa_player(g->skin, 0)[PF_DEAD];
    if (p->pound == 2)
        return &set[form == FORM_SMALL ? PF_JUMP : PF_CROUCH];
    if (p->pound == 1 || p->wall)
        return &set[PF_SKID];
    if (p->crouch && form != FORM_SMALL)
        return &set[PF_CROUCH];
    if (p->throw_anim > 0 && form != FORM_SMALL)
        return &set[PF_THROW];
    if (!p->on_ground)
        return &set[PF_JUMP];
    if (p->vx * p->dir < -0.3f)
        return &set[PF_SKID];
    if (fabsf(p->vx) > 0.05f || (g->state == GS_CLEAR && p->run_anim > 0))
    {
        static const uint8_t cycle[4] = {PF_RUN1, PF_RUN2, PF_RUN3, PF_RUN2};
        return &set[cycle[(int)p->run_anim & 3]];
    }
    return &set[PF_STAND];
}

/* Dessin agrandi d'un facteur num / den (plus proche voisin), retourné si flip */
static void draw_frac(const art_t *a, int x, int y, int flip, int num, int den)
{
    int dw = a->w * num / den, dh = a->h * num / den;
    for (int j = 0; j < dh; j++)
    {
        int yy = y + j;
        if (yy < 0 || yy >= GFX_H)
            continue;
        int sj = (j * den + den / 2) / num;
        if (flip & 2)
            sj = a->h - 1 - sj;
        const char *row = a->pix + sj * a->w;
        uint16_t *dst = gfx_fb[yy];
        for (int i = 0; i < dw; i++)
        {
            int xx = x + i;
            if (xx < 0 || xx >= GFX_W)
                continue;
            int si = (i * den + den / 2) / num;
            char c = row[(flip & 1) ? a->w - 1 - si : si];
            if (c != '.' && c != ' ')
                dst[xx] = fa_lut[(uint8_t)c & 127];
        }
    }
}

/* Petite étincelle en croix de rayon s */
static void sparkle(int x, int y, int s, uint16_t c)
{
    gfx_fill(x - s, y, 2 * s + 1, 1, c);
    gfx_fill(x, y - s, 1, 2 * s + 1, c);
    if (s >= 2)
        gfx_fill(x - 1, y - 1, 3, 3, c);
}

#define PLAYER_NUM 5   /* Filou est dessiné à 5/4 de la taille de ses dessins */
#define PLAYER_DEN 4

static void draw_player(const game_t *g, int cam)
{
    const player_t *p = &g->p;
    if (p->inv > 0 && ((p->inv / 3) & 1) && g->state == GS_PLAY)
        return;   /* clignote */
    if (g->state == GS_CLEAR && g->state_steps > 40)
        return;   /* entré dans le portail */
    int form;
    const art_t *a = player_art(g, &form);
    int flip = p->dir < 0 ? 1 : 0;
    int colors = p->form;
    if (g->state == GS_DYING)
    {
        flip |= 2;
        form = colors = FORM_SMALL;
    }
    if (p->pound == 1)
        flip ^= (p->pound_t / 3) & 1;   /* tourne sur lui-même */
    else if (p->wall)
        flip = p->wall > 0 ? 1 : 0;     /* dos au mur */
    uint32_t t = g->steps;
    int star = p->star > 0 && g->state != GS_DYING;
    fa_set_player_colors(colors, g->skin);
    if (star && (p->star > 120 || ((p->star / 8) & 1)))
        fa_set_player_rainbow((int)(t * (p->star > 120 ? 24 : 8)));   /* ralentit avant la fin */
    else if (colors == FORM_FIRE)
    {
        /* écharpe de flammes qui vacille */
        static const uint16_t flame[4] = {
            RGB565(255, 120, 20), RGB565(255, 180, 40), RGB565(255, 90, 20), RGB565(255, 220, 90)};
        fa_lut['b'] = flame[(t / 3) & 3];
        fa_lut['B'] = ((t / 5) & 1) ? RGB565(200, 30, 20) : RGB565(230, 60, 20);
    }

    int cx = (int)floorf(p->x) + p->w / 2 - cam;
    int feet = (int)floorf(p->y) + p->h + wy0;
    int top;   /* haut du dessin, pour les effets */
    /* géant : dessin doublé ; il clignote en petit avant de rétrécir */
    if (p->giant > 0 && !(p->giant < 120 && ((p->giant / 6) & 1)))
    {
        if (a >= fa_player(g->skin, 0) && a < fa_player(g->skin, 0) + PF_NB)
            a = &fa_player(g->skin, 1)[a - fa_player(g->skin, 0)];
        draw_scaled(a, cx - a->w, feet - a->h * 2, flip & 1, 2);
        top = feet - a->h * 2;
    }
    else
    {
        int dw = a->w * PLAYER_NUM / PLAYER_DEN, dh = a->h * PLAYER_NUM / PLAYER_DEN;
        draw_frac(a, cx - dw / 2, feet - dh, flip, PLAYER_NUM, PLAYER_DEN);
        top = feet - dh;
    }
    fa_set_player_colors(FORM_SMALL, SKIN_FOX);
    if (g->state == GS_DYING)
        return;
    int mid = (top + feet) / 2, half = (feet - top) / 2;

    /* étoile : étincelles arc-en-ciel qui tournent autour de lui */
    if (star)
    {
        int n = p->star > 120 ? 4 : 2;
        for (int k = 0; k < n; k++)
        {
            float ang = t * 0.16f + k * (6.2831853f / n);
            int sx = cx + (int)((half + 6) * cosf(ang));
            int sy = mid + (int)((half + 4) * sinf(ang));
            sparkle(sx, sy, ((t + k * 5) / 4) & 1 ? 2 : 1, fa_hue((int)(t * 12 + k * 90), 150, 255));
        }
        /* traînée de paillettes derrière lui */
        if (fabsf(p->vx) > 0.5f || !p->on_ground)
            for (int k = 1; k <= 3; k++)
            {
                uint32_t h = hash((t / 2) * 7 + k);
                int px = cx - (int)(p->vx * k * 4) + (int)(h % 9) - 4;
                int py = mid - (int)(p->vy * k * 3) + (int)((h >> 8) % (2 * half + 1)) - half;
                gfx_fill(px, py, 2, 2, fa_hue((int)(t * 12 + k * 60), 180, 255));
            }
    }
    /* feu : braises qui s'élèvent de sa fourrure */
    else if (p->form == FORM_FIRE)
    {
        for (int k = 0; k < 3; k++)
        {
            uint32_t life = (t + k * 13) % 36;
            uint32_t h = hash((t + k * 13) / 36 * 3 + k);
            int ex = cx + (int)(h % 15) - 7 + (int)(2 * sinf((t + k * 20) * 0.25f));
            int ey = mid - (int)life;
            uint16_t c = life < 12 ? RGB565(255, 230, 120) : life < 24 ? RGB565(255, 140, 30) : RGB565(200, 40, 20);
            int sz = life < 18 ? 2 : 1;
            gfx_fill(ex, ey, sz, sz, c);
        }
    }
    /* dino d'or : il scintille sans cesse */
    else if (g->skin == SKIN_GOLD && (t % 30) < 8)
    {
        uint32_t h = hash(t / 30 + 7);
        int sx = cx + (int)(h % 13) - 6, sy = top + 4 + (int)((h >> 8) % (2 * half - 6 > 1 ? 2 * half - 6 : 1));
        sparkle(sx, sy, (t % 30) < 4 ? 1 : 2, RGB565(255, 255, 220));
    }
    /* grand : un éclat brille de temps en temps sur sa fourrure */
    else if (p->form == FORM_BIG && (t % 90) < 8)
    {
        uint32_t h = hash(t / 90);
        int sx = cx + (int)(h % 11) - 5, sy = top + 6 + (int)((h >> 8) % (2 * half - 8 > 1 ? 2 * half - 8 : 1));
        sparkle(sx, sy, (t % 90) < 4 ? 1 : 2, C_WHITE);
    }

    /* transformation (baie, piment, étoile, gland) : anneau d'étincelles */
    int ring = p->grow > 0 ? p->grow : (p->star > FL_STAR_STEPS - 40 ? p->star - (FL_STAR_STEPS - 40) : 0);
    if (ring > 0 && p->inv == 0)
    {
        int r = (40 - ring) + half / 2;
        uint16_t c = star ? fa_hue((int)(t * 20), 150, 255)
                   : p->giant ? RGB565(255, 230, 90)
                   : p->form == FORM_FIRE ? RGB565(255, 150, 40)
                   : RGB565(255, 110, 160);
        for (int k = 0; k < 8; k++)
        {
            float ang = k * 0.785398f + ring * 0.05f;
            sparkle(cx + (int)(r * cosf(ang)), mid + (int)(r * sinf(ang)), ring > 20 ? 2 : 1,
                    (k & 1) ? C_WHITE : c);
        }
    }
}

static int menu_skin = SKIN_FOX;

void fd_set_skin(int skin)
{
    menu_skin = skin;
}

void fd_player_sprite(int x, int y, int form, int dir, int frame, int scale)
{
    const art_t *a = &fa_player(menu_skin, form != FORM_SMALL)[frame];
    fa_set_player_colors(form, menu_skin);
    if (scale <= 1)
        fa_draw(a, x - a->w / 2, y - a->h, dir < 0);
    else
        draw_scaled(a, x - a->w * scale / 2, y - a->h * scale, dir < 0, scale);
    fa_set_player_colors(FORM_SMALL, SKIN_FOX);
}

/* ---- Particules ----------------------------------------------------------------------- */

static void draw_parts(const game_t *g, int cam)
{
    for (int i = 0; i < FL_NB_PART; i++)
    {
        const part_t *q = &g->parts[i];
        int x = (int)q->x - cam, y = (int)q->y + wy0;
        switch (q->type)
        {
            case P_DEBRIS:
                fa_draw(&fa_debris, x, y, (q->frame / 4) & 3);
                break;
            case P_SPARK:
            {
                int s = 2 + (14 - q->life) / 2;
                uint16_t c = q->life > 6 ? C_WHITE : RGB565(255, 230, 120);
                gfx_fill(x - s, y, 2 * s + 1, 1, c);
                gfx_fill(x, y - s, 1, 2 * s + 1, c);
                gfx_fill(x - s / 2, y - s / 2, 1, 1, c);
                gfx_fill(x + s / 2, y + s / 2, 1, 1, c);
                gfx_fill(x + s / 2, y - s / 2, 1, 1, c);
                gfx_fill(x - s / 2, y + s / 2, 1, 1, c);
                break;
            }
            case P_GEM:
                fa_draw(&fa_gem[(q->life / 3) % 4], x, y, 0);
                break;
            case P_SCORE:
            {
                char buf[8];
                if (fl_score_values[q->frame] == 0)
                    strcpy(buf, "1UP");
                else
                    snprintf(buf, sizeof buf, "%u", fl_score_values[q->frame]);
                gfx_text(x, y, buf, 1, C_WHITE, fl_score_values[q->frame] == 0 ? C_EASY : C_ACCENT, C_OUT);
                break;
            }
            case P_DUST:
                gfx_disc(x, y, 1 + (16 - q->life) / 5, RGB565(230, 226, 214));
                break;
            default:
                break;
        }
    }
}

/* ---- Scène et bandeau -------------------------------------------------------------------- */

/* Cases d'eau : voile bleu par-dessus tout ce qui est dedans, surface claire qui ondule */
static void draw_water(const game_t *g, int cam)
{
    int c0 = cam / FL_TILE, c1 = (cam + FL_VIEW_W) / FL_TILE;
    int r0 = (int)floorf(g->cam_y) / FL_TILE;
    for (int r = r0; r <= r0 + FL_VIEW_H / FL_TILE && r < g->h; r++)
        for (int c = c0; c <= c1; c++)
        {
            if (fs_tile(g, c, r) != T_WATER)
                continue;
            int x = c * FL_TILE - cam, y = wy0 + r * FL_TILE;
            int top = y < FL_HUD_H ? FL_HUD_H : y;
            gfx_fill_blend(x, top, FL_TILE, y + FL_TILE - top, RGB565(40, 130, 230), 12);
            if (fs_tile(g, c, r - 1) != T_WATER && y >= FL_HUD_H)
                for (int i = 0; i < FL_TILE; i++)
                {
                    int wy = y + (int)(1.5f + 1.5f * sinf((c * FL_TILE + i) * 0.4f + g->steps * 0.12f));
                    gfx_fill_blend(x + i, wy, 1, 2, RGB565(220, 245, 255), 20);
                }
        }
}

void fd_scene(const game_t *g)
{
    int cam = (int)floorf(g->cam_x);
    wy0 = FL_HUD_H - (int)floorf(g->cam_y);
    fd_background(g->theme, g->cam_x, g->steps);
    if (g->h > FL_MAP_H)
    {
        /* niveau vertical : le décor descend quand Filou monte (le haut du ciel s'étire) */
        int k = (int)((g->h * FL_TILE - FL_VIEW_H - g->cam_y) * 0.2f);
        if (k > GFX_H - FL_HUD_H - 40)
            k = GFX_H - FL_HUD_H - 40;
        if (k > 0)
        {
            memmove(gfx_fb[FL_HUD_H + k], gfx_fb[FL_HUD_H], sizeof gfx_fb[0] * (size_t)(GFX_H - FL_HUD_H - k));
            for (int y = FL_HUD_H + 1; y < FL_HUD_H + k; y++)
                memcpy(gfx_fb[y], gfx_fb[FL_HUD_H], sizeof gfx_fb[0]);
        }
    }

    /* les bonus qui sortent d'un bloc passent derrière lui */
    for (int i = 0; i < g->nb_ent; i++)
        if (g->e[i].type != E_NONE && (g->e[i].state == ES_EMERGE || g->e[i].type == E_PLANT))
            draw_ent(g, &g->e[i], cam);
    if (g->state == GS_WARP)
        draw_player(g, cam);   /* il s'enfonce dans le terrier : derrière la case */
    draw_tiles(g);
    for (int i = 0; i < g->nb_ent; i++)
    {
        const ent_t *e = &g->e[i];
        if (e->type == E_NONE || e->state == ES_EMERGE || e->type == E_PLANT)
            continue;
        if (e->x + e->w < cam - 16 || e->x > cam + FL_VIEW_W + 16)
            continue;
        draw_ent(g, e, cam);
    }
    if (g->state != GS_WARP)
        draw_player(g, cam);
    draw_parts(g, cam);
    if (!(g->flags & LF_WATER))
        draw_water(g, cam);
}

static void hud_value(int x, int y, const char *label, const char *value, uint16_t col)
{
    gfx_text(x, y, label, 1, C_DIM, C_DIM, GFX_NONE);
    gfx_text(x, y + 11, value, 2, C_WHITE, col, C_OUT);
}

void fd_hud(const game_t *g)
{
    char buf[16];
    gfx_vgradient(0, 0, GFX_W, FL_HUD_H, RGB565(30, 24, 60), RGB565(14, 10, 30));
    gfx_fill(0, FL_HUD_H - 1, GFX_W, 1, RGB565(90, 80, 150));

    snprintf(buf, sizeof buf, "%06lu", (unsigned long)g->score);
    hud_value(6, 3, "SCORE", buf, C_ACCENT);

    fa_draw(&fa_gem[0], 100, 12, 0);
    unsigned long total = (unsigned long)g->bank + (unsigned long)(g->gems > 0 ? g->gems : 0);
    snprintf(buf, sizeof buf, "%02lu", total);
    for (int k = 0; k < FL_NB_STARS; k++)
    {
        int sx = 104 + k * 11;
        if (g->stars_got & (1u << k))
            fa_draw(&fa_star_small, sx, 2, 0);
        else
            fa_draw_flat(&fa_star_small, sx, 2, 0, (g->stars_saved & (1u << k)) ? RGB565(150, 160, 210) : RGB565(60, 54, 96));
    }
    gfx_text(118, total >= 1000 ? 18 : 14, buf, total >= 1000 ? 1 : 2, C_WHITE, RGB565(130, 236, 255), C_OUT);

    snprintf(buf, sizeof buf, "%d", g->lives);
    hud_value(160, 3, "VIES", buf, RGB565(255, 150, 190));

    if (g->time_left < 0)
        strcpy(buf, "--");
    else
        snprintf(buf, sizeof buf, "%d", g->time_left);
    uint16_t tc = (g->time_left >= 0 && g->time_left <= 60 && ((g->steps / 15) & 1)) ? RGB565(255, 80, 80) : C_LIGHT;
    int tw = gfx_text_width(buf, 2);
    gfx_text(GFX_W - 6 - gfx_text_width("TEMPS", 1), 3, "TEMPS", 1, C_DIM, C_DIM, GFX_NONE);
    gfx_text(GFX_W - 6 - tw, 14, buf, 2, C_WHITE, tc, C_OUT);
}

/* ---- Écrans ------------------------------------------------------------------------------- */

static void ground_strip(int theme, float cam_x)
{
    (void)theme;
    int off = (int)cam_x % FL_TILE;
    for (int x = -off; x < GFX_W; x += FL_TILE)
    {
        blit_tile(TI_GRASS, x, GFX_H - 3 * FL_TILE);
        blit_tile(TI_DIRT, x, GFX_H - 2 * FL_TILE);
        blit_tile(TI_DIRT, x, GFX_H - FL_TILE);
    }
}

void fd_title(uint32_t ms, uint32_t best, int easy, int choice, uint32_t bank)
{
    char buf[24];
    float cam = ms * 0.06f;
    fd_background(TH_MEADOW, cam, ms * 60 / 1000);
    ground_strip(TH_MEADOW, cam);

    gfx_fill_blend(0, 34, GFX_W, 104, C_PANEL, 12);
    gfx_text_center(GFX_W / 2, 44, "FILOU", 6, C_FOX_T, C_FOX_B, C_OUT);
    gfx_text_center(GFX_W / 2, 104, "LE RENARD", 2, C_WHITE, RGB565(150, 220, 255), C_OUT);

    /* Filou court sur place, avec son costume */
    static const uint8_t cycle[4] = {PF_RUN1, PF_RUN2, PF_RUN3, PF_RUN2};
    int frame = cycle[(ms / 90) & 3];
    fd_player_sprite(GFX_W / 2, GFX_H - 3 * FL_TILE, FORM_BIG, 1, frame, 3);

    /* menu : jouer / boutique */
    static const char *const items[2] = {"JOUER", "BOUTIQUE"};
    for (int i = 0; i < 2; i++)
    {
        int y = 142 + i * 24;
        if (i == choice)
        {
            gfx_fill_blend(48, y - 4, GFX_W - 96, 24, C_PANEL, 20);
            gfx_frame(48, y - 4, GFX_W - 96, 24, ((ms / 300) & 1) ? C_ACCENT : C_WHITE);
            gfx_text_center(GFX_W / 2, y, items[i], 2, C_WHITE, C_ACCENT, C_OUT);
        }
        else
            gfx_text_center(GFX_W / 2, y, items[i], 2, C_LIGHT, C_DIM, C_OUT);
    }
    /* diamants en banque en haut à gauche */
    fa_draw(&fa_gem[(ms / 150) % 4], 4, 6, 0);
    snprintf(buf, sizeof buf, "%lu", (unsigned long)bank);
    gfx_text(22, 6, buf, 2, C_WHITE, RGB565(130, 236, 255), C_OUT);
    if (easy)
        gfx_text_center(GFX_W / 2, 190, "FACILE", 1, C_EASY, C_EASY, C_OUT);
    else
    {
        snprintf(buf, sizeof buf, "RECORD %06lu", (unsigned long)(best == 0xFFFFFFFFUL ? 0 : best));
        gfx_text_center(GFX_W / 2, 190, buf, 1, C_WHITE, C_LIGHT, C_OUT);
    }
}

void fd_shop(int sel, uint32_t bank, int extra_lives, int start_form, uint32_t owned, int worn,
             const char *msg, uint32_t ms)
{
    static const char *const names[IT_NB] = {
        "VIE +1", "FRAISE", "PIMENT", "RENARD", "LION", "DINO", "DINO D'OR"};
    static const uint32_t prices[IT_NB] = {
        FL_PRICE_LIFE, FL_PRICE_BERRY, FL_PRICE_CHILI, 0, FL_PRICE_LION, FL_PRICE_DINO, 0};
    char buf[24];
    fa_set_theme(TH_MEADOW);   /* couleurs fixes des icônes */
    cur_theme = -1;            /* fa_lut a pu changer : refaire le cache au prochain fond */
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(40, 26, 70), RGB565(16, 10, 34));
    gfx_text(10, 10, "BOUTIQUE", 3, C_FOX_T, C_FOX_B, C_OUT);
    fa_draw(&fa_gem[(ms / 150) % 4], 10, 40, 0);
    snprintf(buf, sizeof buf, "%lu", (unsigned long)bank);
    gfx_text(30, 40, buf, 2, C_WHITE, RGB565(130, 236, 255), C_OUT);

    /* aperçu en haut à droite : le costume choisi, ou ce que l'article donne */
    int pskin = sel >= IT_FOX ? sel - IT_FOX : worn;
    int pform = sel == IT_BERRY ? FORM_BIG : sel == IT_CHILI ? FORM_FIRE : FORM_BIG;
    static const uint8_t cycle[4] = {PF_RUN1, PF_RUN2, PF_RUN3, PF_RUN2};
    int saved = menu_skin;
    menu_skin = pskin;
    gfx_fill_blend(176, 4, 60, 60, C_PANEL, 18);
    fd_player_sprite(206, 60, pform, 1, cycle[(ms / 100) & 3], 2);
    menu_skin = saved;

    for (int i = 0; i < IT_NB; i++)
    {
        int y = 74 + i * 28;
        int on = i == sel;
        if (on)
        {
            gfx_fill_blend(4, y - 5, GFX_W - 8, 26, RGB565(90, 70, 170), 20);
            gfx_frame(4, y - 5, GFX_W - 8, 26, ((ms / 300) & 1) ? C_ACCENT : C_WHITE);
        }
        /* icône */
        if (i == IT_LIFE)       fa_draw(&fa_heart, 10, y - 1, 0);
        else if (i == IT_BERRY) fa_draw(&fa_berry, 10, y - 1, 0);
        else if (i == IT_CHILI) fa_draw(&fa_chili, 10, y - 1, 0);
        else
        {
            int sk = i - IT_FOX;
            fa_set_player_colors(FORM_SMALL, sk);
            fa_draw(&fa_player(sk, 0)[PF_STAND], 10, y - 4, 0);
            fa_set_player_colors(FORM_SMALL, SKIN_FOX);
        }
        gfx_text(34, y, names[i], 2, C_WHITE, on ? C_ACCENT : C_LIGHT, C_OUT);

        /* à droite : prix ou état */
        const char *state = NULL;
        uint16_t sc = C_EASY;
        if (i == IT_LIFE && extra_lives > 0)
        {
            snprintf(buf, sizeof buf, "x%d", extra_lives);
            gfx_text(34 + gfx_text_width(names[i], 2) + 6, y + 4, buf, 1, C_EASY, C_EASY, C_OUT);
        }
        if (i == IT_BERRY && start_form == 1)          state = "PRETE";
        else if (i == IT_CHILI && start_form == 2)     state = "PRET";
        else if (i >= IT_FOX)
        {
            int sk = i - IT_FOX;
            if (sk == worn)                           state = "PORTE";
            else if (owned & (1u << sk))              { state = "CHOISIR"; sc = C_WHITE; }
            else if (sk == SKIN_GOLD)                 { state = "BLOQUE"; sc = C_DIM; }
        }
        if (state)
            gfx_text(GFX_W - 10 - gfx_text_width(state, 1), y + 4, state, 1, sc, sc, C_OUT);
        else if (prices[i])
        {
            snprintf(buf, sizeof buf, "%lu", (unsigned long)prices[i]);
            int w = gfx_text_width(buf, 1);
            uint16_t pc = bank >= prices[i] ? RGB565(130, 236, 255) : RGB565(255, 110, 110);
            gfx_text(GFX_W - 10 - w, y + 4, buf, 1, C_WHITE, pc, C_OUT);
            fa_draw(&fa_gem[0], GFX_W - 28 - w, y - 1, 0);
        }
    }
    if (msg)
        gfx_text_center(GFX_W / 2, 274, msg, 2, C_WHITE, C_ACCENT, C_OUT);
    gfx_text_center(GFX_W / 2, 302, "A : ACHETER   B : RETOUR", 1, C_WHITE, C_LIGHT, C_OUT);
}

void fd_world_bonus(int world, int amount, uint32_t ms)
{
    char buf[24];
    fd_background(fl_levels[world * FL_PER_WORLD].theme, ms * 0.04f, ms * 60 / 1000);
    gfx_fill_blend(0, 70, GFX_W, 150, C_PANEL, 18);
    snprintf(buf, sizeof buf, "MONDE %d", world + 1);
    gfx_text_center(GFX_W / 2, 82, buf, 2, C_WHITE, C_LIGHT, C_OUT);
    gfx_text_center(GFX_W / 2, 108, "TOUTES LES", 2, C_FOX_T, C_FOX_B, C_OUT);
    gfx_text_center(GFX_W / 2, 130, "ETOILES !", 3, C_FOX_T, C_FOX_B, C_OUT);
    snprintf(buf, sizeof buf, "+%d", amount);
    int w = gfx_text_width(buf, 3) + 20;
    fa_draw(&fa_gem[(ms / 120) % 4], GFX_W / 2 - w / 2, 176, 0);
    gfx_text(GFX_W / 2 - w / 2 + 20, 172, buf, 3, C_WHITE, RGB565(130, 236, 255), C_OUT);
    /* pluie de diamants */
    for (int i = 0; i < 14; i++)
    {
        int x = (int)((i * 61 + 13) % GFX_W);
        int y = (int)((ms / 8 + i * 47) % (GFX_H + 20)) - 20;
        fa_draw(&fa_gem[(ms / 120 + i) % 4], x, y, 0);
    }
}

void fd_level_label(int level, char *buf)
{
    int w = level / FL_PER_WORLD + 1, n = 0;
    if (w >= 10)
        buf[n++] = (char)('0' + w / 10);
    buf[n++] = (char)('0' + w % 10);
    buf[n++] = '-';
    buf[n++] = (char)('1' + level % FL_PER_WORLD);
    buf[n] = 0;
}

static void star_row(int cx, int y, uint8_t stars)
{
    for (int k = 0; k < FL_NB_STARS; k++)
    {
        int x = cx - 28 + k * 20;
        if (stars & (1u << k))
            fa_draw(&fa_star, x, y, 0);
        else
            fa_draw_flat(&fa_star, x, y, 0, RGB565(96, 92, 140));
    }
}

void fd_level_select(int level, int unlocked, int easy, uint32_t ms, uint8_t stars)
{
    char buf[24];
    const level_t *lv = &fl_levels[level];
    int world = level / FL_PER_WORLD;
    fd_background(lv->theme, ms * 0.04f, ms * 60 / 1000);
    ground_strip(lv->theme, ms * 0.04f);

    gfx_fill_blend(16, 44, GFX_W - 32, 184, C_PANEL, 22);
    gfx_frame(16, 44, GFX_W - 32, 184, RGB565(100, 90, 170));
    snprintf(buf, sizeof buf, "MONDE %d", world + 1);
    gfx_text_center(GFX_W / 2, 52, buf, 1, C_DIM, C_DIM, GFX_NONE);
    gfx_text_center(GFX_W / 2, 64, fl_world_names[world], 2, C_WHITE, RGB565(150, 220, 255), C_OUT);
    fd_level_label(level, buf);
    gfx_text_center(GFX_W / 2, 88, buf, 5, C_FOX_T, C_FOX_B, C_OUT);
    gfx_text_center(GFX_W / 2, 138, lv->name, gfx_text_width(lv->name, 2) > GFX_W - 40 ? 1 : 2,
                    C_WHITE, C_ACCENT, C_OUT);
    star_row(GFX_W / 2, 158, stars);

    /* pastilles des niveaux du monde : pleins = débloqués, le boss en carré */
    int x0 = GFX_W / 2 - FL_PER_WORLD * 16 / 2;
    for (int i = 0; i < FL_PER_WORLD; i++)
    {
        int l = world * FL_PER_WORLD + i;
        uint16_t c = l == level ? C_ACCENT : (l <= unlocked ? C_LIGHT : RGB565(60, 56, 90));
        int cx = x0 + i * 16 + 8;
        if (i == FL_PER_WORLD - 1)
            gfx_fill(cx - 4, 186, 9, 9, c);
        else
            gfx_disc(cx, 190, l == level ? 5 : 4, c);
    }
    uint16_t ac = ((ms / 300) & 1) ? C_ACCENT : C_WHITE;
    if (level > 0)
        gfx_text(26, 98, "<", 3, ac, C_ACCENT, C_OUT);
    if (level < unlocked)
        gfx_text(GFX_W - 26 - gfx_text_width(">", 3), 98, ">", 3, ac, C_ACCENT, C_OUT);
    if (easy)
        gfx_text_center(GFX_W / 2, 206, "FACILE", 1, C_EASY, C_EASY, C_OUT);
    gfx_text_center(GFX_W / 2, 236, "A : JOUER   B : RETOUR", 1, C_WHITE, C_LIGHT, C_OUT);
}

void fd_level_intro(const game_t *g)
{
    char buf[24], lab[8];
    gfx_clear(RGB565(10, 8, 24));
    fd_level_label(g->level, lab);
    snprintf(buf, sizeof buf, "MONDE %s", lab);
    gfx_text_center(GFX_W / 2, 92, buf, 3, C_FOX_T, C_FOX_B, C_OUT);
    const char *name = fl_levels[g->level].name;
    gfx_text_center(GFX_W / 2, 128, name, gfx_text_width(name, 2) > GFX_W - 16 ? 1 : 2, C_WHITE, C_ACCENT, C_OUT);
    fa_set_theme(g->theme);
    star_row(GFX_W / 2, 152, g->stars_saved | g->stars_got);
    fd_player_sprite(GFX_W / 2 - 24, 234, g->p.form == FORM_SMALL && g->easy ? FORM_BIG : g->p.form, 1, PF_STAND, 2);
    snprintf(buf, sizeof buf, "x %d", g->lives);
    gfx_text(GFX_W / 2 + 4, 210, buf, 2, C_WHITE, RGB565(255, 150, 190), C_OUT);
    cur_theme = -1;   /* fa_lut a pu changer : refaire le cache au prochain fond */
}

void fd_clear_banner(const game_t *g)
{
    char buf[24];
    gfx_fill_blend(0, 110, GFX_W, 70, C_PANEL, 20);
    gfx_text_center(GFX_W / 2, 118, "BRAVO !", 3, C_FOX_T, C_FOX_B, C_OUT);
    if (g->time_left >= 0)
    {
        snprintf(buf, sizeof buf, "TEMPS  %d", g->time_left > 0 ? g->time_left : 0);
        gfx_text_center(GFX_W / 2, 154, buf, 2, C_WHITE, C_LIGHT, C_OUT);
    }
}

static void final_screen(const char *title, uint16_t t, uint16_t b, uint32_t score, uint32_t best,
                         int record, int easy, uint32_t ms)
{
    char buf[24];
    gfx_text_center(GFX_W / 2, 70, title, 4, t, b, C_OUT);
    gfx_text_center(GFX_W / 2, 130, "SCORE", 1, C_DIM, C_DIM, GFX_NONE);
    snprintf(buf, sizeof buf, "%06lu", (unsigned long)score);
    gfx_text_center(GFX_W / 2, 142, buf, 3, C_WHITE, C_ACCENT, C_OUT);
    if (easy)
        gfx_text_center(GFX_W / 2, 182, "FACILE", 2, C_EASY, C_EASY, C_OUT);
    else if (record)
    {
        if ((ms / 250) & 1)
            gfx_text_center(GFX_W / 2, 182, "NOUVEAU RECORD !", 2, C_WHITE, C_EASY, C_OUT);
    }
    else
    {
        snprintf(buf, sizeof buf, "RECORD %06lu", (unsigned long)(best == 0xFFFFFFFFUL ? 0 : best));
        gfx_text_center(GFX_W / 2, 186, buf, 1, C_WHITE, C_LIGHT, C_OUT);
    }
    if ((ms / 500) & 1)
        gfx_text_center(GFX_W / 2, 260, "APPUIE SUR A", 2, C_WHITE, C_ACCENT, C_OUT);
}

void fd_game_over(uint32_t score, uint32_t best, int record, int easy, uint32_t ms)
{
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(30, 10, 30), RGB565(70, 20, 50));
    final_screen("PERDU", RGB565(255, 140, 140), RGB565(200, 30, 50), score, best, record, easy, ms);
    fd_player_sprite(GFX_W / 2, 250, FORM_SMALL, 1, PF_STAND, 2);
}

void fd_ending(uint32_t score, uint32_t best, int record, int easy, uint32_t ms, int gold_new)
{
    float cam = ms * 0.03f;
    fd_background(TH_NIGHT, cam, ms * 60 / 1000);
    gfx_fill_blend(0, 50, GFX_W, 170, C_PANEL, 16);
    final_screen("BRAVO !", C_FOX_T, C_FOX_B, score, best, record, easy, ms);
    gfx_text_center(GFX_W / 2, 112, "LE BARON EST VAINCU !", 1, C_WHITE, C_LIGHT, C_OUT);
    /* gemmes qui tombent */
    for (int i = 0; i < 10; i++)
    {
        int x = (int)((i * 53 + 17) % GFX_W);
        int y = (int)((ms / 12 + i * 41) % (GFX_H + 20)) - 20;
        fa_draw(&fa_gem[(ms / 120 + i) % 4], x, y, 0);
    }
    if (gold_new)
    {
        /* le dino d'or vient d'être gagné : on le montre */
        if ((ms / 300) & 1)
            gfx_text_center(GFX_W / 2, 206, "DINO D'OR DEBLOQUE !", 1, C_WHITE, C_ACCENT, C_OUT);
        int saved = menu_skin;
        menu_skin = SKIN_GOLD;
        fd_player_sprite(GFX_W / 2, 300, FORM_BIG, 1, ((ms / 400) & 1) ? PF_JUMP : PF_STAND, 2);
        menu_skin = saved;
    }
    else
        fd_player_sprite(GFX_W / 2, 300, FORM_FIRE, 1, ((ms / 400) & 1) ? PF_JUMP : PF_STAND, 2);
}
