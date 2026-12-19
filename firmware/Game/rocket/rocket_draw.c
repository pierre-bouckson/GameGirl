/* Dessin de Rocket Space dans gfx_fb (voir rocket_game.h) : fond étoilé,
 * parois texturées, obstacles, fusée, textes */
#pragma GCC optimize("O3")

#include <stdio.h>
#include <math.h>
#include "rocket_game.h"
#include "gfx.h"
#include "easy.h"   /* EASY_COLOR */

#define C(r, g, b) RGB565(r, g, b)

/* ---- Thèmes -------------------------------------------------------------- */

typedef struct {
    uint8_t wall[4][3];    /* dégradé de la paroi, du creux à la lumière */
    uint8_t bg[3][3];      /* dégradé du fond */
    uint8_t rock[3][3];    /* dégradé des astéroïdes */
    uint16_t rim;          /* liseré lumineux du bord de la route */
    uint16_t beam;         /* lasers et portes */
} theme_t;

static const theme_t themes[RK_SECTORS] = {
    {   /* Nébuleuse */
        {{26, 14, 52}, {62, 36, 104}, {104, 66, 158}, {176, 136, 226}},
        {{4, 4, 18}, {24, 12, 58}, {74, 28, 104}},
        {{48, 42, 66}, {120, 108, 142}, {214, 204, 232}},
        C(214, 130, 255), C(90, 240, 255),
    },
    {   /* Canyon */
        {{54, 18, 14}, {122, 46, 26}, {186, 88, 42}, {246, 168, 92}},
        {{12, 4, 10}, {46, 14, 18}, {98, 36, 26}},
        {{70, 34, 26}, {150, 88, 58}, {240, 184, 132}},
        C(255, 190, 90), C(120, 255, 150),
    },
    {   /* Glace */
        {{12, 40, 74}, {34, 92, 142}, {92, 166, 208}, {214, 246, 255}},
        {{2, 8, 22}, {6, 30, 56}, {16, 74, 98}},
        {{44, 96, 140}, {128, 194, 226}, {240, 254, 255}},
        C(170, 245, 255), C(255, 110, 220),
    },
    {   /* Station */
        {{20, 26, 34}, {50, 60, 74}, {84, 98, 116}, {158, 174, 190}},
        {{4, 8, 12}, {8, 22, 30}, {14, 44, 52}},
        {{50, 56, 64}, {120, 130, 140}, {220, 228, 236}},
        C(70, 255, 200), C(255, 70, 90),
    },
    {   /* Fournaise */
        {{22, 12, 14}, {56, 28, 28}, {96, 48, 40}, {150, 84, 60}},
        {{14, 2, 4}, {54, 8, 6}, {128, 34, 8}},
        {{110, 24, 10}, {240, 110, 20}, {255, 240, 150}},
        C(255, 130, 30), C(255, 240, 90),
    },
};

/* ---- Textures, générées au lancement du jeu ------------------------------ */

#define TEX   64            /* parois : TEX x TEX, indices 0..15 */
#define BG_W  128           /* nébuleuse du fond */
#define BG_H  64
#define ROCK  28            /* astéroïdes : 3 modèles, 0 = transparent */
#define NB_ROCK 3

/* Deux textures de paroi : le secteur en cours et le suivant, qui apparaît
 * en haut de l'écran pendant que le premier est encore visible */
static uint8_t wall_tex[2][TEX][TEX] CCM_BSS;
static uint8_t bg_tex[BG_H][BG_W] CCM_BSS;
static uint8_t rock_tex[NB_ROCK][ROCK * ROCK] CCM_BSS;

typedef struct {
    int sector;               /* secteur préparé dans cette case, -1 = aucun */
    uint16_t wall[4][16];     /* 4 niveaux d'ombre, du fond (0) au bord (3) */
    uint16_t bg[16];
    uint16_t rock[16];
} slot_t;
static slot_t slots[2];

static uint32_t hash2(uint32_t x, uint32_t y, uint32_t s)
{
    uint32_t h = x * 374761393u + y * 668265263u + s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

/* Bruit lisse 0..255, périodique de période (pw, ph) mailles de 2^sh px */
static int noise(int x, int y, int sh, int pw, int ph, uint32_t seed)
{
    int c = 1 << sh, ix = x >> sh, iy = y >> sh;
    int fx = (x & (c - 1)) * 256 / c, fy = (y & (c - 1)) * 256 / c;
    fx = fx * fx * (768 - 2 * fx) >> 16;
    fy = fy * fy * (768 - 2 * fy) >> 16;
    int x1 = (ix + 1) % pw, y1 = (iy + 1) % ph;
    ix %= pw;
    iy %= ph;
    int a = hash2(ix, iy, seed) & 255, b = hash2(x1, iy, seed) & 255;
    int d = hash2(ix, y1, seed) & 255, e = hash2(x1, y1, seed) & 255;
    int top = a + ((b - a) * fx >> 8), bot = d + ((e - d) * fx >> 8);
    return top + ((bot - top) * fy >> 8);
}

/* Relief rocheux 0..255 */
static int relief(int x, int y, uint32_t seed)
{
    x &= TEX - 1;
    y &= TEX - 1;
    return (noise(x, y, 4, 4, 4, seed) * 4 + noise(x, y, 3, 8, 8, seed + 1) * 3 +
            noise(x, y, 2, 16, 16, seed + 2) * 2) / 9;
}

/* Cellules (facettes de glace, dalles de lave) : numéro de la plus proche, et
 * écart entre les deux plus proches distances (petit = près d'une fissure) */
static int cells(int x, int y, uint32_t seed, float *crack)
{
    float d1 = 1e9f, d2 = 1e9f;
    int id = 0;
    for (int j = -1; j <= 1; j++)
        for (int i = -1; i <= 1; i++)
        {
            int gx = (x >> 4) + i, gy = (y >> 4) + j;
            uint32_t h = hash2(gx & 3, gy & 3, seed);
            float dx = (float)(gx * 16 + (int)(h & 15) - x);
            float dy = (float)(gy * 16 + (int)((h >> 4) & 15) - y);
            float d = sqrtf(dx * dx + dy * dy);
            if (d < d1)
            {
                d2 = d1;
                d1 = d;
                id = (int)((h >> 8) & 255);
            }
            else if (d < d2)
                d2 = d;
        }
    *crack = d2 - d1;
    return id;
}

static int clampi(int v, int lo, int hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static int wall_texel(int theme, int x, int y)
{
    /* relief éclairé d'en haut à gauche */
    int h = relief(x, y, 10u * (uint32_t)theme);
    int light = h - relief(x - 1, y - 1, 10u * (uint32_t)theme);
    int grain = (int)(hash2(x, y, 5) & 1);
    float crack;
    int id;

    switch (theme)
    {
        case 1:   /* strates horizontales ondulées */
        {
            int band = (y + noise(x, y, 4, 4, 4, 77) / 24) & 63;
            static const int8_t strata[16] = {0, 2, 2, 3, 0, -2, -1, 1, 3, 3, 0, -3, -2, 0, 1, -1};
            int edge = (band & 3) == 0 ? -2 : 0;
            return clampi(6 + strata[band / 4] + edge + light / 8 + grain, 0, 13);
        }
        case 2:   /* facettes, arêtes claires */
            id = cells(x, y, 31, &crack);
            if (crack < 1.2f)
                return 14;
            return clampi(3 + id % 7 + ((x + y) & 15) / 6 + grain, 0, 12);
        case 3:   /* panneaux de métal */
        {
            int px = x & 31, py = y & 31, id3 = (x >> 5) + 2 * (y >> 5);
            if (px == 0 || py == 0) return 1;
            if (px == 1 || py == 1) return 11;
            if (px == 31 || py == 31) return 3;
            if ((px == 4 || px == 28) && (py == 4 || py == 28)) return 13;   /* rivets */
            if (id3 == 1 && px > 8 && px < 25 && py > 8 && py < 25)
                return (py & 3) < 2 ? 2 : 8;                                 /* aération */
            if (id3 == 2 && py > 12 && py < 19 && px > 7 && px < 26)
                return py == 13 ? 1 : (px / 3 & 1) ? 12 : 4;                 /* voyants */
            return 6 + (id3 & 1) + ((hash2(x / 5, y, 8) & 3) == 0);
        }
        case 4:   /* dalles de basalte, fissures de lave (indices 14 et 15) */
            id = cells(x, y, 57, &crack);
            if (crack < 1.1f) return 15;
            if (crack < 2.6f) return 14;
            return clampi(5 + id % 4 + light / 6 + grain, 0, 12);
        default:  /* roche */
            return clampi(h / 24 + 2 + light / 5 + grain, 0, 15);
    }
}

/* Dégradé de n couleurs clés sur 16 cases */
static void ramp(uint16_t out[16], const uint8_t (*key)[3], int n, int light)
{
    for (int i = 0; i < 16; i++)
    {
        int p = i * (n - 1) * 16 / 15, k = p / 16, f = p % 16;
        if (k >= n - 1)
        {
            k = n - 2;
            f = 16;
        }
        int c[3];
        for (int j = 0; j < 3; j++)
            c[j] = clampi((key[k][j] * (16 - f) + key[k + 1][j] * f) / 16 * light / 100, 0, 255);
        out[i] = RGB565(c[0], c[1], c[2]);
    }
}

static const slot_t *slot_for(int sector)
{
    slot_t *s = &slots[sector & 1];
    if (s->sector == sector)
        return s;

    int th = rk_theme(sector);
    const theme_t *t = &themes[th];
    static const uint8_t light[4] = {46, 66, 92, 124};
    for (int l = 0; l < 4; l++)
    {
        ramp(s->wall[l], t->wall, 4, light[l]);
        if (th == 4)
        {
            s->wall[l][14] = C(200, 50, 10);
            s->wall[l][15] = C(255, 170, 40);
        }
    }
    ramp(s->bg, t->bg, 3, 100);
    ramp(s->rock, t->rock, 3, 100);
    s->rock[1] = gfx_blend(s->rock[1], 0, 14);   /* contour sombre */
    for (int y = 0; y < TEX; y++)
        for (int x = 0; x < TEX; x++)
            wall_tex[sector & 1][y][x] = (uint8_t)wall_texel(th, x, y);
    s->sector = sector;
    return s;
}

static void make_rock(int n)
{
    const float R = ROCK / 2.0f;
    for (int y = 0; y < ROCK; y++)
        for (int x = 0; x < ROCK; x++)
        {
            float dx = (x + 0.5f - R) / R, dy = (y + 0.5f - R) / R;
            float r = sqrtf(dx * dx + dy * dy);
            float a = atan2f(dy, dx) + n * 1.3f;
            float edge = 0.90f + 0.05f * sinf(3.0f * a) + 0.05f * sinf(5.0f * a + n);
            uint8_t *out = &rock_tex[n][y * ROCK + x];
            *out = 0;
            if (r > edge)
                continue;
            if (r > edge - 0.09f)
            {
                *out = 1;
                continue;
            }
            /* sphère éclairée d'en haut à gauche, bosselée, avec 3 cratères */
            float z = sqrtf(1.0f - r * r);
            float l = 2.0f + 11.0f * (0.62f * z - 0.50f * dx - 0.60f * dy);
            l += (float)(relief(x * 2, y * 2, 90u + n) - relief(x * 2 - 2, y * 2 - 2, 90u + n)) / 12.0f;
            for (int k = 0; k < 3; k++)
            {
                uint32_t h = hash2(k, n, 3);
                float cx = ((int)(h & 15) - 7.5f) / 13.0f, cy = ((int)((h >> 4) & 15) - 7.5f) / 13.0f;
                float cr = 0.16f + (float)((h >> 8) & 7) * 0.02f;
                float cd = sqrtf((dx - cx) * (dx - cx) + (dy - cy) * (dy - cy));
                if (cd < cr)
                    l += (dx - cx + dy - cy) / cr * 4.0f - 2.0f;   /* creux : lumière inversée */
            }
            *out = (uint8_t)clampi((int)l, 2, 15);
        }
}

void rd_init(void)
{
    for (int y = 0; y < BG_H; y++)
        for (int x = 0; x < BG_W; x++)
        {
            int n = (noise(x, y, 5, 4, 2, 200) * 5 + noise(x, y, 4, 8, 4, 201) * 3 +
                     noise(x, y, 3, 16, 8, 202)) / 9;
            /* le tramage cache les paliers entre les 16 couleurs */
            static const int8_t bayer[4] = {0, 8, 12, 4};
            n = (n - 70) * 3 / 2 + bayer[(x & 1) + 2 * (y & 1)];
            bg_tex[y][x] = (uint8_t)clampi(n / 16, 0, 15);
        }
    for (int i = 0; i < NB_ROCK; i++)
        make_rock(i);
    slots[0].sector = slots[1].sector = -1;
}

/* ---- Décor --------------------------------------------------------------- */

/* Route de chaque ligne de l'écran, calculée une fois par image */
static rk_row_t line[RK_H];

static inline int in_road(int x, int y)
{
    const rk_row_t *r = &line[y];
    return x > r->l && x < r->r && !(r->ir > r->il && x >= r->il && x <= r->ir);
}

/* Pixel mélangé, seulement au-dessus de la route */
static inline void glow_px(int x, int y, uint16_t color, uint32_t alpha)
{
    if (x >= 0 && x < RK_W && y >= 0 && y < RK_H && in_road(x, y))
        gfx_fb[y][x] = gfx_blend(color, gfx_fb[y][x], alpha);
}

static inline void wall_run(uint16_t *p, int x0, int x1, const uint8_t *tex, const uint16_t *pal)
{
    if (x0 < 0) x0 = 0;
    if (x1 > RK_W) x1 = RK_W;
    for (int x = x0; x < x1; x++)
        p[x] = pal[tex[x & (TEX - 1)]];
}

/* Paroi de x0 à x1 ; le bord de la route est en x1 (side = 1) ou en x0 (-1).
 * Plus on s'éloigne de la route, plus la paroi est sombre. */
static void wall(uint16_t *p, int x0, int x1, int side, const uint8_t *tex, const slot_t *s, uint16_t rim)
{
    static const uint8_t depth[4] = {2, 7, 17, 34};
    if (x1 <= x0)
        return;
    int w = x1 - x0, from = 0;
    for (int k = 0; k < 4; k++)
    {
        int to = depth[k] < w ? depth[k] : w;
        int a = side > 0 ? x1 - to : x0 + from, b = side > 0 ? x1 - from : x0 + to;
        if (k == 0)
            for (int x = a; x < b; x++)
                p[clampi(x, 0, RK_W - 1)] = rim;
        else
            wall_run(p, a, b, tex, s->wall[4 - k]);
        from = to;
    }
    if (from < w)
        wall_run(p, side > 0 ? x0 : x0 + from, side > 0 ? x1 - from : x1, tex, s->wall[0]);
}

static void draw_world(const rk_game_t *g)
{
    static const uint8_t halo[6] = {15, 11, 8, 5, 3, 2};

    for (int y = 0; y < RK_H; y++)
    {
        int32_t d = g->d + RK_SHIP_Y - y;
        line[y] = rk_road(g, d);
        const rk_row_t *r = &line[y];
        const slot_t *s = slot_for(r->sector);
        uint16_t rim = themes[rk_theme(r->sector)].rim;
        uint16_t *p = gfx_fb[y];

        /* fond : défile deux fois moins vite que la route */
        const uint8_t *bg = bg_tex[(uint32_t)(y - g->d / 2) & (BG_H - 1)];
        for (int x = r->l; x < r->r; x++)
            p[x] = s->bg[bg[x & (BG_W - 1)]];

        const uint8_t *tex = wall_tex[r->sector & 1][(uint32_t)-d & (TEX - 1)];
        wall(p, 0, r->l + 1, 1, tex, s, rim);
        wall(p, r->r, RK_W, -1, tex, s, rim);
        int ir = r->ir > r->il;
        if (ir)
        {
            int mid = (r->il + r->ir) / 2;
            wall(p, r->il, mid, -1, tex, s, rim);
            wall(p, mid, r->ir + 1, 1, tex, s, rim);
        }
        /* lueur du liseré sur le vide */
        for (int k = 0; k < 6; k++)
        {
            glow_px(r->l + 1 + k, y, rim, halo[k]);
            glow_px(r->r - 1 - k, y, rim, halo[k]);
            if (ir)
            {
                glow_px(r->il - 1 - k, y, rim, halo[k]);
                glow_px(r->ir + 1 + k, y, rim, halo[k]);
            }
        }
    }

    /* étoiles sur 3 plans, étirées par la vitesse */
    for (uint32_t i = 0; i < 54; i++)
    {
        uint32_t h = hash2(i, 7, 7), plane = i % 3;
        int x = (int)(h % RK_W);
        int y = (int)(((h >> 8) + (uint32_t)g->d * (plane + 2) / 4) % RK_H);
        int len = 1 + (int)(g->speed * (plane + 1) * (g->boost ? 1.1f : 0.35f));
        for (int k = 0; k < len; k++)
            glow_px(x, y - k, COLOR_WHITE, (uint32_t)((10 + plane * 9) * (len - k) / len));
    }
}

/* ---- Objets -------------------------------------------------------------- */

static void draw_beam(const rk_game_t *g, int x0, int x1, int y, uint16_t color)
{
    uint32_t pulse = (g->t >> 2) & 1 ? 4 : 0;
    for (int x = x0; x < x1; x++)
    {
        static const uint8_t a[8] = {32, 30, 20, 13, 9, 6, 3, 2};
        for (int k = 0; k < 8; k++)
        {
            uint32_t al = a[k] > pulse ? a[k] - (k > 1 ? pulse / 2 : 0) : a[k];
            uint16_t c = k == 0 ? COLOR_WHITE : color;
            glow_px(x, y - k, c, al);
            if (k)
                glow_px(x, y + k, c, al);
        }
    }
}

static void draw_emitter(int x, int y, uint16_t color)
{
    gfx_fill(x - 4, y - 7, 9, 15, C(24, 28, 38));
    gfx_fill(x - 3, y - 6, 7, 13, C(120, 130, 148));
    gfx_fill(x - 3, y - 6, 2, 13, C(196, 206, 220));
    gfx_fill(x + 2, y - 6, 2, 13, C(72, 80, 96));
    gfx_fill(x - 1, y - 2, 3, 5, color);
    gfx_fill(x, y - 1, 1, 3, COLOR_WHITE);
}

/* Hélice laser : deux bras lumineux et un moyeu de métal */
static void draw_spin(const rk_game_t *g, const rk_obst_t *o, int x, int y, uint16_t color)
{
    float a = rk_spin_angle(o, g->t), c = cosf(a), s = sinf(a);
    int R = o->size + 6;
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++)
        {
            float along = i * c + j * s, off = fabsf(j * c - i * s);
            float over = fabsf(along) - o->size;
            if (over > 0.0f)
                off += over;
            if (off < 1.0f)
                glow_px(x + i, y + j, COLOR_WHITE, 32);
            else if (off < 6.0f)
                glow_px(x + i, y + j, color, (uint32_t)((6.0f - off) * 5.5f));
        }
    gfx_disc(x, y, 7, C(24, 28, 38));
    gfx_disc(x, y, 6, C(130, 140, 160));
    gfx_disc(x - 1, y - 1, 3, C(205, 214, 228));
    gfx_disc(x, y, 2, color);
}

/* Orbe d'énergie : cœur clair, bord net à la taille qui touche la fusée */
static void draw_pulse(const rk_game_t *g, const rk_obst_t *o, int x, int y, uint16_t color)
{
    float r = rk_obst_size(o, g->t);
    int R = (int)r + 5;
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++)
        {
            float q = sqrtf((float)(i * i + j * j));
            if (q < 5.0f)
                glow_px(x + i, y + j, COLOR_WHITE, 32);
            else if (q < r - 2.0f)
                glow_px(x + i, y + j, color, (uint32_t)(10.0f + 14.0f * (1.0f - q / r)));
            else if (q < r)
                glow_px(x + i, y + j, gfx_blend(COLOR_WHITE, color, 14), 32);
            else if (q < r + 5.0f)
                glow_px(x + i, y + j, color, (uint32_t)((r + 5.0f - q) * 2.5f));
        }
}

/* Trou noir : disque noir, anneau brûlant, spirale qui tourne sur la portée */
static void draw_hole(const rk_game_t *g, const rk_obst_t *o, int x, int y)
{
    enum { R = 46 };
    static float ck[R + 1], sk[R + 1];   /* rotation de la spirale selon le rayon */
    for (int q = 0; q <= R; q++)
    {
        float k = (float)(g->t % 126) * 0.0997f + q * 0.16f;
        ck[q] = cosf(k);
        sk[q] = sinf(k);
    }
    for (int j = -R; j <= R; j++)
        for (int i = -R; i <= R; i++)
        {
            int q2 = i * i + j * j;
            if (q2 > R * R || !((unsigned)(y + j) < RK_H))
                continue;
            float q = sqrtf((float)q2);
            if (q < o->size)
                glow_px(x + i, y + j, 0, 32);
            else if (q < o->size + 3)
                glow_px(x + i, y + j, C(255, 226, 160), 30);
            else
            {
                /* cos(2 x angle - rotation) : les deux bras de la spirale */
                float arm = ((float)(i * i - j * j) * ck[(int)q] + (float)(2 * i * j) * sk[(int)q]) / (float)q2;
                float fade = 1.0f - q / R;
                glow_px(x + i, y + j, arm > 0.3f ? C(255, 150, 70) : C(20, 6, 40),
                        (uint32_t)(fade * (arm > 0.3f ? 24.0f : 20.0f)));
            }
        }
}

static void draw_comet(const rk_game_t *g, const rk_obst_t *o, int x, int y, const slot_t *s)
{
    for (int k = 46; k > 0; k--)
    {
        int w = 8 * (46 - k) / 46 + (int)(hash2((uint32_t)k, g->t / 2, 4) & 1);
        for (int i = -w; i <= w; i++)
            glow_px(x + i, y - k, i > -w / 2 && i < w / 2 ? C(255, 240, 170) : C(255, 120, 40),
                    (uint32_t)(26 * (46 - k) / 46));
    }
    gfx_sprite(rock_tex[o->look % NB_ROCK], ROCK, ROCK, x - o->size, y - o->size, 2 * o->size, 2 * o->size,
               0, s->rock, C(255, 150, 50), 10);
}

/* Panneau clignotant en haut de l'écran : une comète arrive sur cette ligne */
static void draw_warning(const rk_game_t *g, int x)
{
    if ((g->t >> 3) & 1)
        return;
    for (int j = 0; j < 16; j++)
        gfx_fill(x - j / 2 - 1, 31 + j, 2 * (j / 2) + 3, 1, j == 15 || j == 0 ? C(60, 20, 0) : C(255, 190, 40));
    gfx_fill(x - 1, 36, 2, 6, C(60, 20, 0));
    gfx_fill(x - 1, 43, 2, 2, C(60, 20, 0));
}

static void draw_obstacles(const rk_game_t *g)
{
    for (int i = 0; i < RK_NB_OBST; i++)
    {
        const rk_obst_t *o = &g->obst[i];
        int y = RK_SHIP_Y - (int)(o->d - g->d);
        int x = (int)rk_obst_x(o, g->t);
        if (o->kind == RK_COMET && y < 18 && o->d - g->d < RK_COMET_RANGE)
            draw_warning(g, x);
        if (!o->kind || y < -50 || y >= RK_H + 50)
            continue;
        int yc = clampi(y, 0, RK_H - 1);
        const rk_row_t *r = &line[yc];
        const slot_t *s = slot_for(r->sector);

        uint16_t color = themes[rk_theme(r->sector)].beam;

        if (o->kind == RK_SPIN)
        {
            draw_spin(g, o, x, y, color);
            continue;
        }
        if (o->kind == RK_PULSE)
        {
            draw_pulse(g, o, x, y, color);
            continue;
        }
        if (o->kind == RK_HOLE)
        {
            draw_hole(g, o, x, y);
            continue;
        }
        if (o->kind == RK_COMET)
        {
            draw_comet(g, o, x, y, s);
            continue;
        }
        if (o->kind == RK_ROCKS || o->kind == RK_DRIFT)
        {
            int sz = 2 * o->size;
            if (rk_theme(r->sector) == 4)   /* boules de feu : halo */
                for (int j = -sz; j <= sz; j++)
                    for (int k = -sz; k <= sz; k++)
                    {
                        int q = sz * sz - j * j - k * k;
                        if (q > 0)
                            glow_px(x + k, y + j, C(255, 90, 10), (uint32_t)(q * 14 / (sz * sz)));
                    }
            gfx_sprite(rock_tex[o->look % NB_ROCK], ROCK, ROCK, x - o->size, y - o->size, sz, sz,
                       o->look & 8, s->rock, 0, 0);
            continue;
        }
        if (y < 0 || y >= RK_H)
            continue;
        int half = (int)rk_obst_size(o, g->t), a = x - half, b = x + half;
        /* pas de faisceau ni d'émetteur du côté où la porte touche le bord */
        if (a - r->l > 8)
        {
            draw_beam(g, r->l, a, y, color);
            draw_emitter(r->l - 2, y, color);
            draw_emitter(a - 4, y, color);
        }
        if (r->r - b > 8)
        {
            draw_beam(g, b, r->r, y, color);
            draw_emitter(b + 4, y, color);
            draw_emitter(r->r + 2, y, color);
        }
    }
}

static void halo_disc(int cx, int cy, int rad, uint16_t color, int alpha)
{
    for (int j = -rad; j <= rad; j++)
        for (int i = -rad; i <= rad; i++)
        {
            int q = rad * rad - i * i - j * j;
            if (q > 0)
                glow_px(cx + i, cy + j, color, (uint32_t)(q * alpha / (rad * rad)));
        }
}

static void draw_crystal(int cx, int cy, uint32_t t)
{
    static const uint8_t half[13] = {0, 1, 2, 3, 4, 5, 5, 4, 4, 3, 2, 1, 0};
    /* il tourne : sa largeur varie */
    int turn = 6 + (int)(4.0f * fabsf(cosf((float)(t % 120) * 0.0524f)));   /* 6..10 */
    for (int j = 0; j < 13; j++)
    {
        int y = cy - 6 + j, w = half[j] * turn / 10;
        gfx_fill(cx - w - 1, y, 2 * w + 3, 1, C(6, 50, 60));
        gfx_fill(cx - w, y, w + 1, 1, j < 6 ? C(200, 255, 245) : C(60, 230, 210));
        gfx_fill(cx + 1, y, w, 1, j < 6 ? C(70, 235, 215) : C(20, 150, 160));
    }
}

/* Écusson de bouclier, 11 x 12 (aussi dans le bandeau) */
static void draw_shield(int x, int y, uint16_t light, uint16_t dark, uint16_t border)
{
    static const uint8_t half[12] = {3, 5, 5, 5, 5, 5, 5, 4, 4, 3, 2, 1};
    for (int j = 0; j < 12; j++)
    {
        int w = half[j];
        gfx_fill(x + 5 - w, y + j, 2 * w + 1, 1, border);
        if (j > 0 && j < 11 && w > 1)
        {
            gfx_fill(x + 6 - w, y + j, w, 1, light);
            gfx_fill(x + 6, y + j, w - 1, 1, dark);
        }
    }
}

static void draw_picks(const rk_game_t *g)
{
    for (int i = 0; i < RK_NB_PICK; i++)
    {
        const rk_pick_t *p = &g->pick[i];
        int y = RK_SHIP_Y - (int)(p->d - g->d);
        if (!p->kind || y < -14 || y >= RK_H + 14)
            continue;
        if (p->kind == RK_CRYSTALS)
            draw_crystal(p->x, y, g->t + (uint32_t)p->d);
        else
        {
            int pulse = (int)(g->t % 40);
            halo_disc(p->x, y, 16 + (pulse < 20 ? pulse : 40 - pulse) / 5, C(70, 150, 255), 26);
            draw_shield(p->x - 5, y - 6, C(190, 230, 255), C(80, 150, 255), COLOR_WHITE);
        }
    }
}

static const char *const ship_art[] = {
    ".......k.......",
    "......krk......",
    ".....krrRk.....",
    ".....krrRk.....",
    "....krrrRRk....",
    "....krrrRRk....",
    "...kwwwggGGk...",
    "...kwwwggGGk...",
    "...kwkkkkkGk...",
    "...kwkCcckGk...",
    "...kwkcwckGk...",
    "...kwkCcckGk...",
    "...kwkkkkkGk...",
    "...kwwwggGGk...",
    "...kwwwggGGk...",
    "..kkwwwggGGkk..",
    ".krkwwwggGGkRk.",
    "krrkwwrrRGGkRRk",
    "krrkwrrrRRGkRRk",
    "krrkwrrrRRGkRRk",
    "krrkwwwggGGkRRk",
    "krrkkkkkkkkkRRk",
    "krk.kddddDk.kRk",
    "kk...kdddk...kk",
};
#define SHIP_W 15
#define SHIP_H 24
#define SHIP_TOP 12      /* lignes au-dessus de RK_SHIP_Y */

static uint16_t ship_color(char c)
{
    switch (c)
    {
        case 'k': return C(20, 22, 40);
        case 'r': return C(255, 80, 70);
        case 'R': return C(176, 30, 52);
        case 'w': return C(255, 255, 255);
        case 'g': return C(206, 214, 230);
        case 'G': return C(140, 152, 182);
        case 'c': return C(80, 190, 255);
        case 'C': return C(30, 100, 210);
        case 'd': return C(120, 126, 140);
        default:  return C(70, 74, 90);
    }
}

static void draw_trail(const rk_game_t *g)
{
    for (int y = RK_SHIP_Y + 12; y < RK_H; y++)
    {
        int32_t k = (g->d - (y - RK_SHIP_Y)) / RK_ROW;
        if (k < 0)
            continue;
        int i = (int)(k % RK_NB_TRAIL), age = y - RK_SHIP_Y - 12;
        uint32_t alpha = (uint32_t)(20 - age * 18 / (RK_H - RK_SHIP_Y - 12));
        uint16_t c = g->trail_boost[i] ? C(255, 130, 40) : C(70, 130, 255);
        int x = g->trail_x[i];
        glow_px(x, y, COLOR_WHITE, alpha / 2);
        for (int dx = -2; dx <= 2; dx++)
            glow_px(x + dx, y, c, dx == -2 || dx == 2 ? alpha / 2 : alpha);
    }
}

static void draw_ship(const rk_game_t *g)
{
    int x = (int)(g->x + 0.5f), top = RK_SHIP_Y - SHIP_TOP;
    float lean = g->vx * 0.42f;   /* penche dans les virages */

    /* flamme : cœur blanc, puis jaune et orange (bleue avec le boost) */
    int len = (g->boost ? 24 : 13) + (int)(hash2(g->t / 2, 1, 1) % 5);
    for (int j = 0; j < len; j++)
    {
        int y = top + SHIP_H - 1 + j;
        int w = (g->boost ? 5 : 4) * (len - j) / len;
        int cx = x - (int)(lean * (SHIP_H - SHIP_TOP + j));
        if ((hash2(g->t / 2, j / 3, 2) & 3) == 0 && w > 0)
            w--;
        uint16_t out = g->boost ? C(50, 110, 255) : C(255, 90, 20);
        uint16_t mid = g->boost ? C(130, 220, 255) : C(255, 210, 60);
        gfx_fill(cx - w, y, 2 * w + 1, 1, out);
        if (w > 1 && j < len * 2 / 3)
            gfx_fill(cx - w + 1, y, 2 * w - 1, 1, mid);
        if (w > 2 && j < len / 3)
            gfx_fill(cx - w + 2, y, 2 * w - 3, 1, COLOR_WHITE);
    }

    /* clignote tant qu'elle est invincible */
    if (!(g->inv && (g->t >> 2) & 1))
        for (int j = 0; j < SHIP_H; j++)
        {
            int y = top + j;
            int x0 = x - SHIP_W / 2 + (int)floorf(lean * (SHIP_TOP - j) + 0.5f);
            for (int i = 0; i < SHIP_W; i++)
                if (ship_art[j][i] != '.' && x0 + i >= 0 && x0 + i < RK_W)
                    gfx_fb[y][x0 + i] = ship_color(ship_art[j][i]);
        }

    /* bulle du bouclier */
    if (g->shield && g->state == RK_PLAY)
    {
        const int R = 20;
        uint32_t a = (uint32_t)(5 + 4 * g->shield) + ((g->t >> 4) & 1);
        for (int j = -R; j <= R; j++)
            for (int i = -R; i <= R; i++)
            {
                int q = i * i + j * j;
                if (q <= R * R && q > (R - 2) * (R - 2))
                    glow_px(x + i, RK_SHIP_Y + j, C(110, 200, 255), a);
            }
    }
}

static void draw_parts(const rk_game_t *g)
{
    for (int i = 0; i < RK_NB_PART; i++)
    {
        const rk_part_t *p = &g->part[i];
        if (!p->life)
            continue;
        int s = p->life > 26 ? 4 : (p->life > 12 ? 3 : 2);
        gfx_fill_blend((int)p->x - s / 2, (int)p->y - s / 2, s, s, p->color,
                       p->life > 16 ? 32 : 2u * p->life);
    }
}

/* Portail entre deux secteurs */
static void draw_portal(const rk_game_t *g)
{
    for (int n = g->sector; n <= g->sector + 1; n++)
    {
        if (n == 0 || n > g->gen_sector)
            continue;
        int y = RK_SHIP_Y - (int)(g->sector_d[n & 3] - g->d);
        if (y < -24 || y >= RK_H + 24)
            continue;
        uint16_t c = themes[rk_theme(n)].rim;
        const rk_row_t *r = &line[clampi(y, 0, RK_H - 1)];
        for (int j = -22; j <= 22; j++)
            for (int x = r->l + 1; x < r->r; x++)
            {
                /* voile ondulé, plus dense au milieu */
                int wave = (int)(3.0f * sinf((float)x * 0.12f + (float)g->t * 0.15f));
                int q = j + wave;
                if (q < 0) q = -q;
                if (q < 20)
                    glow_px(x, y + j, q < 2 ? COLOR_WHITE : c, (uint32_t)(q < 2 ? 26 : (20 - q)));
            }
        for (int k = 0; k < 2; k++)
        {
            int x = k ? r->r + 4 : r->l - 4;
            gfx_fill(x - 6, y - 14, 13, 29, C(20, 22, 34));
            gfx_fill(x - 5, y - 13, 11, 27, C(112, 122, 144));
            gfx_fill(x - 5, y - 13, 3, 27, C(190, 200, 218));
            gfx_fill(x - 1, y - 9, 3, 19, c);
        }
    }
}

/* ---- Textes -------------------------------------------------------------- */

#define HUD_H 26

static void text_right(int x, int y, const char *s, int scale, uint16_t top, uint16_t bottom)
{
    gfx_text(x - gfx_text_width(s, scale), y, s, scale, top, bottom, GFX_NONE);
}

static void draw_hud(const rk_game_t *g, uint32_t best)
{
    char s[24];
    uint16_t rim = themes[rk_theme(g->sector)].rim;

    gfx_fill_blend(0, 0, RK_W, HUD_H, C(6, 8, 20), 24);
    snprintf(s, sizeof s, "%lu", (unsigned long)rk_score(g));
    int w = gfx_text(6, 4, s, 2, COLOR_WHITE, C(180, 210, 255), GFX_NONE);
    if (g->boost)
        gfx_text(6 + w + 4, 4, "x2", 2, C(255, 240, 120), C(255, 130, 30), GFX_NONE);

    for (int i = 0; i < RK_MAX_SHIELD; i++)
    {
        if (i < g->shield)
            draw_shield(118 + i * 14, 5, C(190, 230, 255), C(80, 150, 255), COLOR_WHITE);
        else
            draw_shield(118 + i * 14, 5, C(26, 30, 48), C(20, 24, 40), C(70, 78, 104));
    }

    if (g->easy)
        text_right(RK_W - 6, 8, "FACILE", 1, EASY_COLOR, EASY_COLOR);
    else
    {
        snprintf(s, sizeof s, "BEST %lu", (unsigned long)best);
        text_right(RK_W - 6, 8, s, 1, C(255, 220, 110), C(255, 180, 60));
    }

    /* avancée dans le secteur */
    int32_t len = rk_sector_len(g->sector);
    int32_t done = g->d - g->sector_d[g->sector & 3];
    gfx_fill(0, HUD_H - 3, RK_W, 3, C(24, 26, 44));
    gfx_fill(0, HUD_H - 3, (int)(done * RK_W / len), 3, rim);
}

static void draw_banner(const rk_game_t *g)
{
    const uint32_t T = 130;
    if (g->sector_t >= T)
        return;
    /* entre par la gauche, sort par la droite */
    int x = RK_W / 2;
    if (g->sector_t < 16)
        x -= (int)((16 - g->sector_t) * (16 - g->sector_t));
    if (g->sector_t > T - 16)
        x += (int)((g->sector_t - T + 16) * (g->sector_t - T + 16));
    char s[40];
    uint16_t rim = themes[rk_theme(g->sector)].rim;
    if (rk_lap(g) > 1)
        snprintf(s, sizeof s, "TOUR %d  SECTEUR %d", rk_lap(g), rk_theme(g->sector) + 1);
    else
        snprintf(s, sizeof s, "SECTEUR %d", rk_theme(g->sector) + 1);
    gfx_text_center(x, 78, s, 1, COLOR_WHITE, COLOR_WHITE, C(10, 10, 26));
    gfx_text_center(x, 92, rk_sectors[rk_theme(g->sector)].name, 3, COLOR_WHITE, rim, C(10, 10, 26));
}

/* ---- Écrans -------------------------------------------------------------- */

static void draw_scene(const rk_game_t *g)
{
    draw_world(g);
    draw_portal(g);
    if (g->state != RK_DEAD)
        draw_trail(g);
    draw_picks(g);
    draw_obstacles(g);
    if (g->state != RK_DEAD)
        draw_ship(g);
    else if (g->state_t < 14)
        halo_disc((int)g->x, RK_SHIP_Y, 14 + (int)g->state_t * 4, COLOR_WHITE, 32 - (int)g->state_t * 2);
    draw_parts(g);

    /* éclair rouge sur les bords de l'écran après un choc */
    int flash = g->state == RK_DEAD ? 24 - (int)g->state_t : (int)g->inv - 76;
    if (g->state != RK_DEMO && flash > 0)
        for (int k = 0; k < 3; k++)
        {
            uint32_t a = (uint32_t)(flash * (3 - k) / 3);
            gfx_fill_blend(k * 5, 0, 5, RK_H, C(255, 40, 40), a);
            gfx_fill_blend(RK_W - 5 - k * 5, 0, 5, RK_H, C(255, 40, 40), a);
        }
}

void rd_game(const rk_game_t *g, uint32_t best)
{
    draw_scene(g);
    draw_banner(g);
    draw_hud(g, best);
}

static void panel(int x, int y, int w, int h, uint16_t border)
{
    gfx_fill_blend(x, y, w, h, C(8, 8, 24), 26);
    gfx_frame(x, y, w, h, border);
    gfx_frame(x + 2, y + 2, w - 4, h - 4, gfx_blend(border, 0, 12));
}

void rd_title(const rk_game_t *g, uint32_t best)
{
    char s[32];
    draw_scene(g);
    gfx_fill_blend(0, 0, RK_W, RK_H, 0, 8);
    gfx_text_center(120, 40, "ROCKET", 5, C(255, 245, 190), C(255, 100, 50), C(50, 10, 50));
    gfx_text_center(120, 86, "SPACE", 4, COLOR_WHITE, C(90, 170, 255), C(20, 14, 70));

    panel(24, 134, 192, 66, C(120, 130, 220));
    gfx_text_center(120, 143, "STICK : PILOTER", 1, COLOR_WHITE, COLOR_WHITE, GFX_NONE);
    gfx_text_center(120, 157, "A TENU : BOOST, SCORE x2", 1, C(255, 220, 110), C(255, 220, 110), GFX_NONE);
    if (g->easy)
        gfx_text_center(120, 180, "MODE FACILE", 1, EASY_COLOR, EASY_COLOR, GFX_NONE);
    else
    {
        snprintf(s, sizeof s, "RECORD %lu", (unsigned long)best);
        gfx_text_center(120, 180, s, 1, C(130, 255, 230), C(130, 255, 230), GFX_NONE);
    }
    if ((g->t / 32) & 1)
        gfx_text_center(120, 284, "A : JOUER", 2, COLOR_WHITE, C(255, 220, 110), C(30, 10, 40));
    gfx_text_center(120, 306, "B : MENU", 1, C(200, 205, 225), C(200, 205, 225), C(20, 10, 30));
}

void rd_game_over(const rk_game_t *g, uint32_t best, bool record)
{
    char s[32];
    draw_scene(g);
    gfx_fill_blend(0, 0, RK_W, RK_H, 0, 10);
    gfx_text_center(120, 52, "CRASH !", 4, C(255, 230, 150), C(255, 60, 50), C(50, 6, 20));

    panel(24, 104, 192, 122, C(255, 110, 90));
    gfx_text_center(120, 114, "SCORE", 1, C(180, 190, 220), C(180, 190, 220), GFX_NONE);
    snprintf(s, sizeof s, "%lu", (unsigned long)rk_score(g));
    gfx_text_center(120, 127, s, 3, COLOR_WHITE, C(150, 200, 255), GFX_NONE);
    if (g->easy)
        gfx_text_center(120, 160, "MODE FACILE", 1, EASY_COLOR, EASY_COLOR, GFX_NONE);
    else if (record)
        gfx_text_center(120, 157, "NOUVEAU RECORD", 1, (g->t / 8) & 1 ? C(255, 240, 120) : C(255, 150, 40),
                        (g->t / 8) & 1 ? C(255, 240, 120) : C(255, 150, 40), GFX_NONE);
    else
    {
        snprintf(s, sizeof s, "RECORD %lu", (unsigned long)best);
        gfx_text_center(120, 157, s, 1, C(255, 220, 110), C(255, 220, 110), GFX_NONE);
    }
    draw_crystal(88, 182, g->t);
    snprintf(s, sizeof s, "x %u", g->crystals);
    gfx_text(102, 178, s, 1, C(130, 255, 230), C(130, 255, 230), GFX_NONE);
    snprintf(s, sizeof s, "TOUR %d - %s", rk_lap(g), rk_sectors[rk_theme(g->sector)].name);
    gfx_text_center(120, 203, s, 1, COLOR_WHITE, COLOR_WHITE, GFX_NONE);

    gfx_text_center(120, 244, "A : REJOUER", 2, COLOR_WHITE, C(255, 220, 110), C(30, 10, 40));
    gfx_text_center(120, 270, "B : MENU", 1, C(200, 205, 225), C(200, 205, 225), C(20, 10, 30));
}
