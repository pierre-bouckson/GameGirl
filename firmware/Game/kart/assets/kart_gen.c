/* Générateur des assets de Turbo Kart (programme pour l'ordinateur, pas pour la
 * console). Depuis firmware/ :
 *
 *   cc -O3 -o /tmp/kart_gen Game/kart/assets/kart_gen.c -lm
 *   /tmp/kart_gen [dossier_apercus]
 *
 * Il écrit Game/kart/kart_data.c et les fichiers .bin de Game/kart/assets/, et,
 * si un dossier est donné, des aperçus .ppm (circuits, panoramas, sprites).
 *
 * Tout est procédural : les circuits sont des splines fermées, le sol est
 * dessiné texel par texel (herbe tondue, vibreurs, bacs à sable, ombres des
 * arbres) puis compressé en tuiles 8 x 8 par quantification vectorielle
 * (k-means) ; les sprites sont rendus en 3D par ray-marching de champs de
 * distance signés, avec éclairage et contour. */

#include <stdio.h>
#include <stdlib.h>
#include <stdint.h>
#include <string.h>
#include <math.h>
#include "../kart_assets.h"

#define OUT_DIR "Game/kart/assets"
#define OUT_C   "Game/kart/kart_data.c"

static const char *preview_dir = NULL;

/* ===================================================================== */
/* Outils                                                                */
/* ===================================================================== */

typedef struct { float r, g, b; } rgb;

static rgb RGB(float r, float g, float b) { rgb c = {r, g, b}; return c; }
static rgb mixc(rgb a, rgb b, float t) { return RGB(a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t); }
static rgb scalec(rgb a, float k) { return RGB(a.r * k, a.g * k, a.b * k); }
static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }
static float smooth(float a, float b, float x) { float t = clampf((x - a) / (b - a), 0, 1); return t * t * (3 - 2 * t); }
static float lerpf(float a, float b, float t) { return a + (b - a) * t; }

static uint16_t to565(rgb c)
{
    int r = (int)clampf(c.r + 0.5f, 0, 255), g = (int)clampf(c.g + 0.5f, 0, 255), b = (int)clampf(c.b + 0.5f, 0, 255);
    return (uint16_t)(((r & 0xF8) << 8) | ((g & 0xFC) << 3) | (b >> 3));
}

static uint32_t hash3(int x, int y, int s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}
static float h01(int x, int y, int s) { return (hash3(x, y, s) & 0xFFFFFF) / 16777215.0f; }

static float vnoise(float x, float y, int s)
{
    int xi = (int)floorf(x), yi = (int)floorf(y);
    float fx = x - xi, fy = y - yi;
    fx = fx * fx * (3 - 2 * fx);
    fy = fy * fy * (3 - 2 * fy);
    float a = h01(xi, yi, s), b = h01(xi + 1, yi, s), c = h01(xi, yi + 1, s), d = h01(xi + 1, yi + 1, s);
    return (lerpf(lerpf(a, b, fx), lerpf(c, d, fx), fy)) * 2 - 1;
}
static float fbm(float x, float y, int oct, int s)
{
    float sum = 0, amp = 0.5f, norm = 0;
    for (int i = 0; i < oct; i++)
    {
        sum += amp * vnoise(x, y, s + i * 17);
        norm += amp;
        x = x * 2.03f + 13.7f;
        y = y * 2.03f + 7.3f;
        amp *= 0.5f;
    }
    return sum / norm;
}
/* Bruit qui boucle sur 360° (panoramas) */
static float fbm_circ(float theta, float radius, int oct, int s)
{
    return fbm(cosf(theta) * radius + 100, sinf(theta) * radius + 100, oct, s);
}

static void write_bin(const char *name, const void *data, size_t size)
{
    char path[256];
    snprintf(path, sizeof path, OUT_DIR "/%s", name);
    FILE *f = fopen(path, "wb");
    if (!f) { perror(path); exit(1); }
    fwrite(data, 1, size, f);
    fclose(f);
    printf("  %-18s %7zu octets\n", name, size);
}

static void write_ppm(const char *name, int w, int h, const rgb *img)
{
    if (!preview_dir) return;
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", preview_dir, name);
    FILE *f = fopen(path, "wb");
    if (!f) return;
    fprintf(f, "P6\n%d %d\n255\n", w, h);
    for (int i = 0; i < w * h; i++)
    {
        unsigned char p[3] = {(unsigned char)clampf(img[i].r, 0, 255), (unsigned char)clampf(img[i].g, 0, 255),
                              (unsigned char)clampf(img[i].b, 0, 255)};
        fwrite(p, 1, 3, f);
    }
    fclose(f);
}

/* ===================================================================== */
/* Palettes en rampes : 16 matériaux x 16 nuances                        */
/* ===================================================================== */

static rgb ramp_color(rgb base, float shade)
{
    float t = shade / 15.0f;
    /* Ombres froides, lumières chaudes : plus joli qu'un simple assombrissement */
    rgb dark = RGB(base.r * 0.26f, base.g * 0.29f, base.b * 0.36f + 14);
    rgb light = RGB(base.r * 1.14f + 26, base.g * 1.12f + 22, base.b * 1.06f + 14);
    if (t < 0.62f) return mixc(dark, base, t / 0.62f);
    return mixc(base, light, (t - 0.62f) / 0.38f);
}

static void ramp_fill(rgb *pal, int ramp, rgb base)
{
    for (int s = 0; s < 16; s++) pal[ramp * 16 + s] = ramp_color(base, (float)s);
}

static void ramp_fill2(rgb *pal, int ramp, rgb a, rgb b)
{
    for (int s = 0; s < 16; s++) pal[ramp * 16 + s] = mixc(a, b, s / 15.0f);
}

/* Couleur continue d'une rampe (nuance réelle, pour l'anticrénelage) */
static rgb pal_shade(const rgb *pal, int ramp, float shade)
{
    shade = clampf(shade, 0, 15);
    int s0 = (int)shade;
    int s1 = s0 < 15 ? s0 + 1 : 15;
    return mixc(pal[ramp * 16 + s0], pal[ramp * 16 + s1], shade - s0);
}

static int nearest_pal(const rgb *pal, int first, int count, rgb c)
{
    int best = first;
    float bd = 1e30f;
    for (int i = first; i < first + count; i++)
    {
        float dr = pal[i].r - c.r, dg = pal[i].g - c.g, db = pal[i].b - c.b;
        float d = dr * dr * 3 + dg * dg * 4 + db * db * 2;
        if (d < bd) { bd = d; best = i; }
    }
    return best;
}

/* ===================================================================== */
/* Circuits                                                              */
/* ===================================================================== */

typedef struct { float x, y, hw; } cp_t;

/* Vallée Verte : circuit de prairie, longue ligne droite, épingle, S */
static const cp_t track1_cp[] = {
    {330, 905, 34}, {520, 912, 34}, {700, 905, 33}, {840, 870, 32},
    {915, 780, 31}, {905, 680, 30}, {830, 625, 30}, {720, 640, 31},
    {640, 720, 31}, {540, 770, 31}, {430, 740, 30}, {390, 640, 30},
    {440, 545, 31}, {560, 500, 32}, {690, 500, 32}, {800, 470, 31},
    {880, 390, 30}, {895, 270, 30}, {850, 160, 30}, {740, 105, 31},
    {610, 120, 31}, {520, 200, 30}, {470, 310, 30}, {390, 375, 30},
    {280, 350, 30}, {215, 260, 30}, {140, 170, 30}, {90, 260, 31},
    {95, 420, 32}, {120, 560, 32}, {110, 700, 33}, {150, 830, 34},
    {230, 895, 34},
};

/* Dunes Dorées : désert au coucher du soleil, oasis au milieu */
static const cp_t track2_cp[] = {
    {300, 880, 33}, {500, 890, 33}, {680, 880, 32}, {820, 820, 31},
    {880, 700, 30}, {860, 560, 30}, {900, 430, 30}, {890, 280, 30},
    {810, 150, 31}, {680, 110, 31}, {560, 170, 30}, {530, 290, 30},
    {600, 390, 30}, {640, 500, 30}, {590, 610, 30}, {470, 640, 30},
    {360, 580, 30}, {330, 460, 30}, {390, 340, 30}, {370, 220, 30},
    {260, 140, 31}, {150, 190, 31}, {110, 320, 32}, {140, 460, 32},
    {100, 600, 32}, {120, 760, 33}, {190, 860, 33},
};

typedef struct {
    const char *name;
    const char *file;
    const cp_t *cp;
    int ncp;
    int theme;          /* 0 prairie, 1 désert */
    int seed;
    int k0, k1;         /* nombre de tuiles des niveaux 0 et 1 */
    float boosts[6][2]; /* position (fraction du tour), décalage latéral */
    int nboosts;
} track_def_t;

static const track_def_t tracks[KART_NB_TRACKS] = {
    {"VALLEE VERTE", "t1", track1_cp, sizeof track1_cp / sizeof track1_cp[0], 0, 11, 2048, 768,
     {{0.13f, -12}, {0.42f, 10}, {0.71f, 0}, {0.88f, -10}}, 4},
    {"DUNES DOREES", "t2", track2_cp, sizeof track2_cp / sizeof track2_cp[0], 1, 23, 2048, 768,
     {{0.15f, 10}, {0.47f, -10}, {0.62f, 0}, {0.83f, 12}}, 4},
};

#define RUNOFF   26.0f   /* herbe / sable praticable au-delà du bord de route */
#define WALL_W    6.0f   /* haie ou rochers infranchissables */
#define CURB_W    6.0f
#define INFL    110.0f   /* rayon d'influence de la ligne médiane */

#define MAXC 16000
static int nc;
static float cx[MAXC], cy[MAXC], chw[MAXC], ctx[MAXC], cty[MAXC], ccurv[MAXC];

static void catmull(const cp_t *p0, const cp_t *p1, const cp_t *p2, const cp_t *p3, float t, cp_t *o)
{
    float t2 = t * t, t3 = t2 * t;
    float a = -0.5f * t3 + t2 - 0.5f * t, b = 1.5f * t3 - 2.5f * t2 + 1, c = -1.5f * t3 + 2 * t2 + 0.5f * t, d = 0.5f * t3 - 0.5f * t2;
    o->x = a * p0->x + b * p1->x + c * p2->x + d * p3->x;
    o->y = a * p0->y + b * p1->y + c * p2->y + d * p3->y;
    o->hw = a * p0->hw + b * p1->hw + c * p2->hw + d * p3->hw;
}

/* Ligne médiane rééchantillonnée à 1 texel */
static void build_centerline(const cp_t *cp, int n)
{
    static cp_t dense[200000];
    int nd = 0;
    for (int i = 0; i < n; i++)
        for (int k = 0; k < 400; k++)
            catmull(&cp[(i + n - 1) % n], &cp[i], &cp[(i + 1) % n], &cp[(i + 2) % n], k / 400.0f, &dense[nd++]);

    float px = dense[0].x, py = dense[0].y, need = 1.0f;
    cx[0] = px; cy[0] = py; chw[0] = dense[0].hw; nc = 1;
    for (int i = 1; i <= nd; i++)
    {
        const cp_t *b = &dense[i % nd];
        float seg = hypotf(b->x - px, b->y - py);
        float hw0 = dense[i - 1].hw;
        while (seg >= need && nc < MAXC)
        {
            float t = need / seg;
            px += (b->x - px) * t;
            py += (b->y - py) * t;
            cx[nc] = px; cy[nc] = py; chw[nc] = hw0 + (b->hw - hw0) * t; nc++;
            seg -= need;
            need = 1.0f;
        }
        need -= seg;
        px = b->x; py = b->y;
    }
    /* le dernier point ne doit pas doubler le premier */
    if (hypotf(cx[nc - 1] - cx[0], cy[nc - 1] - cy[0]) < 0.5f) nc--;

    for (int i = 0; i < nc; i++)
    {
        int a = (i + nc - 2) % nc, b = (i + 2) % nc;
        float dx = cx[b] - cx[a], dy = cy[b] - cy[a], l = hypotf(dx, dy);
        ctx[i] = dx / l; cty[i] = dy / l;
    }
    /* courbure signée (rad / texel), lissée sur ±30 texels */
    static float raw[MAXC];
    for (int i = 0; i < nc; i++)
    {
        int a = (i + nc - 8) % nc, b = (i + 8) % nc;
        float a1 = atan2f(cty[a], ctx[a]), a2 = atan2f(cty[b], ctx[b]);
        float da = a2 - a1;
        while (da > M_PI) da -= 2 * M_PI;
        while (da < -M_PI) da += 2 * M_PI;
        raw[i] = da / 16.0f;
    }
    for (int i = 0; i < nc; i++)
    {
        float s = 0;
        for (int k = -30; k <= 30; k++) s += raw[(i + k + nc) % nc];
        ccurv[i] = s / 61.0f;
    }
}

/* Point le plus proche sur la ligne médiane, pour chaque texel */
static int *near_idx;

static void build_nearest(void)
{
    static float d2[KT_SIZE * KT_SIZE];
    for (int i = 0; i < KT_SIZE * KT_SIZE; i++) { near_idx[i] = -1; d2[i] = 1e30f; }
    for (int i = 0; i < nc; i++)
    {
        float r = chw[i] + INFL;
        int x0 = (int)(cx[i] - r), x1 = (int)(cx[i] + r), y0 = (int)(cy[i] - r), y1 = (int)(cy[i] + r);
        if (x0 < 0) x0 = 0;
        if (y0 < 0) y0 = 0;
        if (x1 >= KT_SIZE) x1 = KT_SIZE - 1;
        if (y1 >= KT_SIZE) y1 = KT_SIZE - 1;
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
            {
                float dx = x + 0.5f - cx[i], dy = y + 0.5f - cy[i];
                float d = dx * dx + dy * dy;
                if (d < r * r && d < d2[y * KT_SIZE + x]) { d2[y * KT_SIZE + x] = d; near_idx[y * KT_SIZE + x] = i; }
            }
    }
}

typedef struct {
    int valid;
    float d, lat, s, hw, curv, e;
} tinfo_t;

/* Position exacte par rapport à la piste (distance aux segments voisins) */
static tinfo_t track_info(float x, float y)
{
    tinfo_t t = {0};
    int ix = (int)x, iy = (int)y;
    if (ix < 0 || iy < 0 || ix >= KT_SIZE || iy >= KT_SIZE) return t;
    int i0 = near_idx[iy * KT_SIZE + ix];
    if (i0 < 0) return t;
    float best = 1e30f;
    for (int k = -4; k <= 3; k++)
    {
        int a = (i0 + k + nc) % nc, b = (a + 1) % nc;
        float sx = cx[b] - cx[a], sy = cy[b] - cy[a], l2 = sx * sx + sy * sy;
        float u = ((x - cx[a]) * sx + (y - cy[a]) * sy) / l2;
        u = clampf(u, 0, 1);
        float px = cx[a] + sx * u, py = cy[a] + sy * u;
        float d = hypotf(x - px, y - py);
        if (d < best)
        {
            best = d;
            float cr = sx * (y - py) - sy * (x - px);
            t.d = d;
            t.lat = cr >= 0 ? d : -d;
            t.s = a + u;
            t.hw = chw[a] + (chw[b] - chw[a]) * u;
            t.curv = ccurv[a];
        }
    }
    t.valid = 1;
    t.e = t.d - t.hw;
    return t;
}

/* ===================================================================== */
/* Objets du décor                                                       */
/* ===================================================================== */

#define MAXOBJ 1100
static kobj_t objs[MAXOBJ];
static int nobj;

static void add_obj(float x, float y, int type, int flip)
{
    if (nobj >= MAXOBJ || x < 4 || y < 4 || x > KT_SIZE - 4 || y > KT_SIZE - 4) return;
    for (int i = 0; i < nobj; i++)
    {
        float dx = objs[i].x - x, dy = objs[i].y - y;
        float min = (type == KO_TIRES || type == KO_BUSH || type == KO_ROCK) ? 9 : 14;
        if (dx * dx + dy * dy < min * min) return;
    }
    objs[nobj++] = (kobj_t){(int16_t)x, (int16_t)y, (uint8_t)type, (uint8_t)flip};
}

/* Point de la piste à l'abscisse curviligne s, décalé de lat (droite > 0) */
static void track_point(float s, float lat, float *x, float *y)
{
    int i = ((int)floorf(s) % nc + nc) % nc;
    *x = cx[i] - cty[i] * lat;
    *y = cy[i] + ctx[i] * lat;
}

static int is_lake(const track_def_t *td, float x, float y, tinfo_t *ti);

static void place_objects(const track_def_t *td)
{
    nobj = 0;
    int desert = td->theme == 1;

    /* Drapeaux à damier de part et d'autre de la ligne de départ */
    float x, y;
    track_point(0, chw[0] + 8, &x, &y);
    add_obj(x, y, KO_FLAG, 0);
    track_point(0, -chw[0] - 8, &x, &y);
    add_obj(x, y, KO_FLAG, 1);

    /* Panneaux à chevrons à l'extérieur des virages serrés, pneus le long du mur */
    for (float s = 0; s < nc; s += 6)
    {
        int i = (int)s;
        float c = ccurv[i];
        for (int side = -1; side <= 1; side += 2)
        {
            float lat = side * (chw[i] + RUNOFF + WALL_W * 0.5f);
            track_point(s, lat, &x, &y);
            tinfo_t ti = track_info(x, y);
            if (!ti.valid || ti.e < RUNOFF - 0.5f || ti.e > RUNOFF + WALL_W + 1) continue;
            int outer = (c > 0 && side < 0) || (c < 0 && side > 0);
            if (fabsf(c) > 0.0085f && outer && ((int)s % 30) < 6)
                add_obj(x, y, KO_SIGN, c < 0);
            else if (fabsf(c) > 0.006f && outer && ((int)s % 12) < 6)
                add_obj(x, y, desert ? KO_ROCK : KO_TIRES, 0);
            else if (((int)s % 24) < 6)
                add_obj(x, y, desert ? KO_ROCK : KO_BUSH, 0);
        }
    }

    /* Arbres (ou palmiers, cactus) dans le décor, en bosquets */
    for (int gy = 0; gy < KT_SIZE; gy += 15)
        for (int gx = 0; gx < KT_SIZE; gx += 15)
        {
            float px = gx + h01(gx, gy, td->seed + 5) * 15, py = gy + h01(gx, gy, td->seed + 6) * 15;
            tinfo_t ti = track_info(px, py);
            float e = ti.valid ? ti.e : 999;
            if (e < RUNOFF + WALL_W + 9) continue;
            float dens = fbm(px * 0.012f, py * 0.012f, 3, td->seed + 40);
            float r = h01(gx, gy, td->seed + 7);
            if (!desert)
            {
                if (is_lake(td, px, py, &ti)) continue;
                float near = e < 70 ? 0.25f : 0.0f;   /* plus d'arbres le long du circuit */
                if (dens + near > 0.05f && r < (e < 140 ? 0.55f : 0.3f) + dens)
                    add_obj(px, py, (fbm(px * 0.02f, py * 0.02f, 2, td->seed + 50) > -0.1f) ? KO_PINE : KO_TREE, r < 0.3f);
                else if (r < 0.06f)
                    add_obj(px, py, KO_BUSH, 0);
            }
            else
            {
                int lake = is_lake(td, px, py, &ti);
                if (lake) continue;
                /* palmiers autour de l'oasis, cactus ailleurs */
                int near_lake = 0;
                for (int k = 0; k < 8 && !near_lake; k++)
                {
                    float a = k * 0.785f;
                    near_lake = is_lake(td, px + cosf(a) * 26, py + sinf(a) * 26, &ti);
                }
                if (near_lake && r < 0.8f)
                    add_obj(px, py, KO_PALM, r < 0.4f);
                else if (dens > 0.1f && r < 0.25f)
                    add_obj(px, py, KO_CACTUS, r < 0.12f);
                else if (r < 0.04f)
                    add_obj(px, py, KO_ROCK, 0);
            }
        }
    printf("  %d objets\n", nobj);
}

/* ===================================================================== */
/* Sol                                                                   */
/* ===================================================================== */

static rgb gpal[256];
static float *shadow_map;

static void ground_palette(int theme)
{
    if (theme == 0)
    {
        ramp_fill(gpal, KM_GRASS_A, RGB(98, 176, 66));
        ramp_fill(gpal, KM_GRASS_B, RGB(80, 152, 58));
        ramp_fill(gpal, KM_ASPHALT, RGB(100, 102, 114));
        ramp_fill(gpal, KM_CURB, RGB(214, 44, 44));
        ramp_fill(gpal, KM_WHITE, RGB(226, 228, 232));
        ramp_fill(gpal, KM_SAND, RGB(224, 198, 136));
        ramp_fill(gpal, KM_WATER, RGB(64, 150, 210));
        ramp_fill(gpal, KM_WATER_DEEP, RGB(34, 90, 170));
        ramp_fill(gpal, KM_DIRT, RGB(140, 106, 72));
        ramp_fill2(gpal, KM_BOOST, RGB(200, 60, 10), RGB(255, 248, 120));
        ramp_fill2(gpal, KM_CHECKER, RGB(16, 16, 22), RGB(250, 250, 250));
        ramp_fill(gpal, KM_FLOWERS, RGB(236, 112, 176));
        ramp_fill(gpal, KM_ROCK, RGB(132, 124, 114));
        ramp_fill(gpal, KM_HEDGE, RGB(46, 112, 46));
        ramp_fill(gpal, KM_DUNE, RGB(244, 224, 70));
        ramp_fill(gpal, KM_SPARE, RGB(112, 160, 70));
    }
    else
    {
        ramp_fill(gpal, KM_GRASS_A, RGB(170, 158, 80));
        ramp_fill(gpal, KM_GRASS_B, RGB(150, 136, 70));
        ramp_fill(gpal, KM_ASPHALT, RGB(92, 84, 90));
        ramp_fill(gpal, KM_CURB, RGB(214, 50, 40));
        ramp_fill(gpal, KM_WHITE, RGB(236, 226, 214));
        ramp_fill(gpal, KM_SAND, RGB(232, 186, 118));
        ramp_fill(gpal, KM_WATER, RGB(46, 168, 190));
        ramp_fill(gpal, KM_WATER_DEEP, RGB(24, 96, 150));
        ramp_fill(gpal, KM_DIRT, RGB(176, 112, 70));
        ramp_fill2(gpal, KM_BOOST, RGB(190, 40, 20), RGB(255, 240, 110));
        ramp_fill2(gpal, KM_CHECKER, RGB(18, 14, 20), RGB(250, 246, 240));
        ramp_fill(gpal, KM_FLOWERS, RGB(200, 150, 96));
        ramp_fill(gpal, KM_ROCK, RGB(176, 96, 64));
        ramp_fill(gpal, KM_HEDGE, RGB(96, 112, 52));
        ramp_fill(gpal, KM_DUNE, RGB(214, 158, 92));
        ramp_fill(gpal, KM_SPARE, RGB(120, 140, 60));
    }
}

/* Lacs décoratifs (hors piste) */
static int is_lake(const track_def_t *td, float x, float y, tinfo_t *ti)
{
    float e = ti->valid ? ti->e : 999;
    if (e < RUNOFF + WALL_W + 18) return 0;
    if (td->theme == 0)
    {
        float n = fbm(x * 0.006f, y * 0.006f, 4, td->seed + 90);
        return n > 0.32f;
    }
    /* oasis : une grande tache au centre du circuit, bords irréguliers */
    float dx = (x - 210) / 70.0f, dy = (y - 470) / 120.0f;
    float n = fbm(x * 0.02f, y * 0.02f, 3, td->seed + 91) * 0.35f;
    float dx2 = (x - 760) / 60.0f, dy2 = (y - 330) / 70.0f;
    return (dx * dx + dy * dy) < 1.0f + n || (dx2 * dx2 + dy2 * dy2) < 1.0f + n;
}

/* Distance (approchée) au bord du lac, pour la plage et le dégradé de profondeur */
static float lake_depth(const track_def_t *td, float x, float y, tinfo_t *ti)
{
    int n = 0;
    for (int k = 0; k < 8; k++)
    {
        float a = k * 0.785f;
        for (int r = 3; r <= 15; r += 4)
        {
            tinfo_t t2 = track_info(x + cosf(a) * r, y + sinf(a) * r);
            if (!is_lake(td, x + cosf(a) * r, y + sinf(a) * r, &t2)) { n += (15 - r); break; }
        }
    }
    (void)ti;
    return 1.0f - n / 60.0f;
}

typedef struct { int mat; float shade; } msample_t;

/* Matériau et nuance du sol en un point */
static msample_t ground_sample(const track_def_t *td, float x, float y, int *coll)
{
    tinfo_t t = track_info(x, y);
    int desert = td->theme == 1;
    int seed = td->seed;
    float nf = fbm(x * 0.35f, y * 0.35f, 2, seed + 1);    /* grain fin */
    float nm = fbm(x * 0.05f, y * 0.05f, 3, seed + 2);    /* taches moyennes */
    float sh = shadow_map[(int)y * KT_SIZE + (int)x];
    msample_t m;
    int cl = KC_WALL;

    float e = t.valid ? t.e : 999;
    float s = t.s;
    float L = (float)nc;
    float curv = t.curv;
    int curb = fabsf(curv) > 0.0045f;

    if (e < 0 || (curb && e < CURB_W))
    {
        cl = KC_ROAD;
        float ss = fmodf(s + L, L);
        if (e >= -2.5f)
        {
            if (curb)
            {
                int stripe = ((int)floorf(s / 8.0f)) & 1;
                /* biseau : bord extérieur plus sombre, comme un vibreur bombé */
                float bev = 1.0f - fabsf((e - (CURB_W - 2.5f) * 0.5f) / (CURB_W * 0.6f));
                m.mat = stripe ? KM_CURB : KM_WHITE;
                m.shade = 8.5f + bev * 2.5f + nf * 0.5f;
            }
            else
            {
                m.mat = KM_WHITE;
                m.shade = 10.5f + nf * 0.6f;
            }
        }
        else
        {
            m.mat = KM_ASPHALT;
            m.shade = 8.2f + nf * 1.0f + nm * 0.7f;
            /* traces de pneus à la corde des virages */
            if (fabsf(curv) > 0.004f)
            {
                float apex = (curv > 0 ? 1 : -1) * (t.hw - 10);
                float streak = vnoise(s * 0.08f, t.lat * 0.9f, seed + 3);
                if (fabsf(t.lat - apex) < 7 && streak > 0.1f) m.shade -= 1.4f * smooth(7, 2, fabsf(t.lat - apex));
            }
            /* ligne de départ à damier */
            if (ss < 9 || ss > L - 1)
            {
                int c = (((int)floorf((t.lat + 64) / 4.5f)) + ((int)floorf((ss + 2) / 4.5f))) & 1;
                m.mat = KM_CHECKER;
                m.shade = c ? 14.5f : 1.0f;
            }
            /* emplacements de la grille de départ */
            for (int k = 0; k < KART_NB_DRIVERS; k++)
            {
                float gs = L - 26 - k * 24;
                float gl = (k & 1) ? 13 : -13;
                float ds = ss - gs, dl = t.lat - gl;
                if (ds > -1.2f && ds < 1.2f && fabsf(dl) < 7) { m.mat = KM_WHITE; m.shade = 11; }
                if (ds > -1.2f && ds < 12 && fabsf(fabsf(dl) - 7) < 1.1f) { m.mat = KM_WHITE; m.shade = 11; }
            }
            /* pavés d'accélération : chevrons jaunes */
            for (int k = 0; k < td->nboosts; k++)
            {
                float bs = td->boosts[k][0] * L, bl = td->boosts[k][1];
                float ds = ss - bs, dl = t.lat - bl;
                if (ds > 0 && ds < 26 && fabsf(dl) < 9)
                {
                    cl = KC_BOOST;
                    float ch = fmodf(ds + fabsf(dl) * 0.9f, 8.0f);
                    m.mat = KM_BOOST;
                    m.shade = ch < 4 ? 14.0f : 4.0f;
                    if (fabsf(dl) > 7.8f || ds < 1.2f || ds > 24.8f) m.shade = 1.0f;
                }
            }
        }
    }
    else if (e < RUNOFF)
    {
        cl = KC_SLOW;
        int outer = (curv > 0 && t.lat < 0) || (curv < 0 && t.lat > 0);
        if (!desert)
        {
            if (fabsf(curv) > 0.0062f && outer && e > CURB_W + 1 && e < RUNOFF - 3)
            {
                m.mat = KM_SAND;   /* bac à graviers */
                m.shade = 8.5f + nf * 1.6f + nm * 0.5f;
            }
            else
            {
                int stripe = ((int)floorf((x * 0.7f + y * 0.7f) / 22.0f)) & 1;
                m.mat = stripe ? KM_GRASS_A : KM_GRASS_B;
                m.shade = 8.5f + nf * 1.2f + nm * 0.8f;
            }
        }
        else
        {
            m.mat = KM_SAND;
            float rip = sinf((x * 0.55f + y * 0.25f) + nm * 4) * 0.6f;
            m.shade = 8.3f + nf * 0.8f + rip + nm * 0.6f;
        }
        /* ombre portée du mur */
        m.shade -= smooth(RUNOFF - 4, RUNOFF, e) * 2.0f;
    }
    else if (e < RUNOFF + WALL_W)
    {
        cl = KC_WALL;
        float w = (e - RUNOFF) / WALL_W;
        float bump = sinf(w * 3.14159f);
        if (!desert)
        {
            m.mat = KM_HEDGE;
            m.shade = 5.5f + bump * 4.0f + fbm(x * 0.5f, y * 0.5f, 2, seed + 8) * 2.0f;
        }
        else
        {
            m.mat = KM_ROCK;
            m.shade = 5.0f + bump * 4.5f + fbm(x * 0.3f, y * 0.3f, 3, seed + 8) * 2.2f;
        }
    }
    else
    {
        cl = KC_WALL;
        tinfo_t tt = t;
        if (is_lake(td, x, y, &tt))
        {
            float dep = lake_depth(td, x, y, &tt);
            if (dep < 0.18f) { m.mat = desert ? KM_DUNE : KM_SAND; m.shade = 10 + nf; }
            else
            {
                m.mat = dep > 0.6f ? KM_WATER_DEEP : KM_WATER;
                m.shade = 7.5f + nf * 0.6f + vnoise(x * 0.15f, y * 0.6f, seed + 9) * 0.9f + (dep > 0.6f ? 1.5f : 2.5f - dep * 2);
            }
        }
        else if (!desert)
        {
            float big = fbm(x * 0.01f, y * 0.01f, 3, seed + 10);
            m.mat = big > 0.15f ? KM_GRASS_B : KM_SPARE;
            m.shade = 8.0f + nf * 1.3f + nm * 1.0f + big * 1.5f;
            float fl = fbm(x * 0.03f, y * 0.03f, 2, seed + 11);
            float r = h01((int)x, (int)y, seed + 12);
            if (fl > 0.25f && r < 0.07f) { m.mat = r < 0.035f ? KM_FLOWERS : KM_DUNE; m.shade = 11 + nf; }
            if (e < RUNOFF + WALL_W + 3) m.shade -= 1.5f;
        }
        else
        {
            float d1 = fbm(x * 0.008f, y * 0.008f, 3, seed + 10);
            float rip = sinf(x * 0.35f + y * 0.15f + d1 * 9) * 0.7f;
            m.mat = d1 > 0.1f ? KM_DUNE : KM_SAND;
            m.shade = 8.0f + d1 * 2.5f + rip + nf * 0.6f;
            float r = h01((int)x, (int)y, seed + 12);
            if (fbm(x * 0.04f, y * 0.04f, 2, seed + 13) > 0.35f && r < 0.05f) { m.mat = KM_HEDGE; m.shade = 6 + nf * 2; }
            if (e < RUNOFF + WALL_W + 3) m.shade -= 1.5f;
        }
    }

    m.shade -= sh;
    if (coll) *coll = cl;
    return m;
}

/* Ombres portées des objets (soleil en haut à gauche) */
static void bake_shadows(void)
{
    memset(shadow_map, 0, sizeof(float) * KT_SIZE * KT_SIZE);
    for (int i = 0; i < nobj; i++)
    {
        float r, k = 1.0f;
        switch (objs[i].type)
        {
            case KO_PINE: r = 11; break;
            case KO_TREE: r = 13; break;
            case KO_BUSH: r = 6; break;
            case KO_TIRES: r = 4; break;
            case KO_PALM: r = 10; k = 0.8f; break;
            case KO_CACTUS: r = 4; break;
            case KO_ROCK: r = 6; break;
            case KO_FLAG: r = 3; break;
            default: r = 4; break;
        }
        float sx = objs[i].x + r * 0.7f, sy = objs[i].y + r * 0.5f;
        int x0 = (int)(sx - r * 1.6f), x1 = (int)(sx + r * 1.6f), y0 = (int)(sy - r * 1.3f), y1 = (int)(sy + r * 1.3f);
        for (int y = y0; y <= y1; y++)
            for (int x = x0; x <= x1; x++)
            {
                if (x < 0 || y < 0 || x >= KT_SIZE || y >= KT_SIZE) continue;
                float dx = (x + 0.5f - sx) / (r * 1.4f), dy = (y + 0.5f - sy) / (r * 1.1f);
                float d = sqrtf(dx * dx + dy * dy);
                float v = smooth(1.0f, 0.6f, d) * 4.0f * k;
                float *p = &shadow_map[y * KT_SIZE + x];
                if (v > *p) *p = v;
            }
    }
}

/* ===================================================================== */
/* Quantification vectorielle en tuiles 8 x 8                            */
/* ===================================================================== */

#define TD 192   /* 64 pixels x RGB */

static void vq_tiles(const rgb *img, int size, int K, uint16_t *map, uint8_t *tiles, int seed, const char *what)
{
    int nt = size / 8;
    int N = nt * nt;
    float *blk = malloc(sizeof(float) * N * TD);
    for (int ty = 0; ty < nt; ty++)
        for (int tx = 0; tx < nt; tx++)
        {
            float *b = &blk[(ty * nt + tx) * TD];
            for (int y = 0; y < 8; y++)
                for (int x = 0; x < 8; x++)
                {
                    rgb c = img[(ty * 8 + y) * size + tx * 8 + x];
                    b[(y * 8 + x) * 3 + 0] = c.r;
                    b[(y * 8 + x) * 3 + 1] = c.g;
                    b[(y * 8 + x) * 3 + 2] = c.b;
                }
        }

    /* Initialisation : moitié au hasard, moitié parmi les blocs les plus
     * contrastés (bords de route, vibreurs), qui comptent le plus à l'œil */
    float *var = malloc(sizeof(float) * N);
    int *order = malloc(sizeof(int) * N);
    for (int i = 0; i < N; i++)
    {
        float *b = &blk[i * TD], m[3] = {0, 0, 0}, v = 0;
        for (int p = 0; p < 64; p++) for (int c = 0; c < 3; c++) m[c] += b[p * 3 + c] / 64;
        for (int p = 0; p < 64; p++) for (int c = 0; c < 3; c++) { float d = b[p * 3 + c] - m[c]; v += d * d; }
        var[i] = v;
        order[i] = i;
    }
    for (int i = 0; i < N; i++)   /* tri partiel : les plus contrastés devant */
        for (int j = i + 1; j < N && i < N / 4; j++)
            if (var[order[j]] > var[order[i]]) { int t = order[i]; order[i] = order[j]; order[j] = t; }

    float *cent = malloc(sizeof(float) * K * TD);
    srand(seed);
    for (int k = 0; k < K; k++)
    {
        int src = (k & 1) ? order[rand() % (N / 4)] : rand() % N;
        memcpy(&cent[k * TD], &blk[src * TD], sizeof(float) * TD);
    }

    int *asg = malloc(sizeof(int) * N);
    float *acc = malloc(sizeof(float) * K * TD);
    int *cnt = malloc(sizeof(int) * K);
    float *bd = malloc(sizeof(float) * N);

    for (int it = 0; it < 7; it++)
    {
        double err = 0;
        for (int i = 0; i < N; i++)
        {
            const float *b = &blk[i * TD];
            float best = 1e30f;
            int bi = 0;
            for (int k = 0; k < K; k++)
            {
                const float *c = &cent[k * TD];
                float d = 0;
                for (int j = 0; j < TD; j++) { float t = b[j] - c[j]; d += t * t; }
                if (d < best) { best = d; bi = k; }
            }
            asg[i] = bi;
            bd[i] = best;
            err += best;
        }
        memset(acc, 0, sizeof(float) * K * TD);
        memset(cnt, 0, sizeof(int) * K);
        for (int i = 0; i < N; i++)
        {
            cnt[asg[i]]++;
            for (int j = 0; j < TD; j++) acc[asg[i] * TD + j] += blk[i * TD + j];
        }
        int empty = 0;
        for (int k = 0; k < K; k++)
        {
            if (cnt[k])
                for (int j = 0; j < TD; j++) cent[k * TD + j] = acc[k * TD + j] / cnt[k];
            else
            {
                /* tuile vide : on la donne au bloc le plus mal représenté */
                int worst = 0;
                for (int i = 1; i < N; i++) if (bd[i] > bd[worst]) worst = i;
                memcpy(&cent[k * TD], &blk[worst * TD], sizeof(float) * TD);
                bd[worst] = 0;
                empty++;
            }
        }
        printf("    %s k-means %d : erreur moyenne %.1f, %d tuiles vides\n", what, it, sqrt(err / N / 64), empty);
    }

    /* Représentant de chaque tuile : le bloc réel le plus proche du centre
     * (garde le grain de la texture, qu'une moyenne lisserait) */
    int *rep = malloc(sizeof(int) * K);
    float *repd = malloc(sizeof(float) * K);
    for (int k = 0; k < K; k++) { rep[k] = -1; repd[k] = 1e30f; }
    for (int i = 0; i < N; i++)
    {
        const float *b = &blk[i * TD], *c = &cent[asg[i] * TD];
        float d = 0;
        for (int j = 0; j < TD; j++) { float t = b[j] - c[j]; d += t * t; }
        if (d < repd[asg[i]]) { repd[asg[i]] = d; rep[asg[i]] = i; }
    }
    for (int k = 0; k < K; k++)
    {
        const float *src = rep[k] >= 0 ? &blk[rep[k] * TD] : &cent[k * TD];
        for (int p = 0; p < 64; p++)
            tiles[k * 64 + p] = (uint8_t)nearest_pal(gpal, 0, 256, RGB(src[p * 3], src[p * 3 + 1], src[p * 3 + 2]));
    }
    for (int i = 0; i < N; i++) map[i] = (uint16_t)asg[i];

    free(blk); free(var); free(order); free(cent); free(asg); free(acc); free(cnt); free(bd); free(rep); free(repd);
}

static void decode_tiles(const uint16_t *map, const uint8_t *tiles, int size, rgb *out)
{
    int nt = size / 8;
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++)
            out[y * size + x] = gpal[tiles[map[(y >> 3) * nt + (x >> 3)] * 64 + (y & 7) * 8 + (x & 7)]];
}

/* ===================================================================== */
/* Génération d'un circuit                                               */
/* ===================================================================== */

typedef struct {
    uint16_t pal[256];
    uint8_t outside;
    kcenter_t *center;
    int ncenter;
    kobj_t *objs;
    int nobjs;
    uint8_t mini[KT_MINI_N * KT_MINI_N / 4];
    float len;
} track_out_t;

static track_out_t tout[KART_NB_TRACKS];

static void gen_track(int ti)
{
    const track_def_t *td = &tracks[ti];
    track_out_t *to = &tout[ti];
    char name[64];
    printf("Circuit %s\n", td->name);

    build_centerline(td->cp, td->ncp);
    printf("  longueur %d texels\n", nc);
    to->len = (float)nc;
    build_nearest();
    ground_palette(td->theme);
    place_objects(td);
    bake_shadows();

    /* Sol en couleurs réelles, 2 x 2 échantillons par texel */
    rgb *img = malloc(sizeof(rgb) * KT_SIZE * KT_SIZE);
    static uint8_t collcl[KT_COLL_N * KT_COLL_N];
    for (int y = 0; y < KT_SIZE; y++)
    {
        for (int x = 0; x < KT_SIZE; x++)
        {
            rgb acc = {0, 0, 0};
            for (int sy = 0; sy < 2; sy++)
                for (int sx = 0; sx < 2; sx++)
                {
                    msample_t m = ground_sample(td, x + 0.25f + sx * 0.5f, y + 0.25f + sy * 0.5f, NULL);
                    rgb c = pal_shade(gpal, m.mat, m.shade);
                    acc.r += c.r; acc.g += c.g; acc.b += c.b;
                }
            img[y * KT_SIZE + x] = scalec(acc, 0.25f);
        }
    }
    for (int y = 0; y < KT_COLL_N; y++)
        for (int x = 0; x < KT_COLL_N; x++)
        {
            int cl;
            ground_sample(td, x * 4 + 2.0f, y * 4 + 2.0f, &cl);
            if (x == 0 || y == 0 || x == KT_COLL_N - 1 || y == KT_COLL_N - 1) cl = KC_WALL;
            collcl[y * KT_COLL_N + x] = (uint8_t)cl;
        }
    snprintf(name, sizeof name, "%s_ground", td->file);
    write_ppm(name, KT_SIZE, KT_SIZE, img);

    /* Niveau 0 : 1024 x 1024 en tuiles */
    static uint16_t map0[KT_MAP0_N * KT_MAP0_N];
    uint8_t *tiles0 = malloc(td->k0 * 64);
    vq_tiles(img, KT_SIZE, td->k0, map0, tiles0, td->seed, "niveau 0");

    /* Niveau 1 : moyenne 2 x 2 */
    rgb *img1 = malloc(sizeof(rgb) * 512 * 512);
    for (int y = 0; y < 512; y++)
        for (int x = 0; x < 512; x++)
        {
            rgb a = img[(2 * y) * KT_SIZE + 2 * x], b = img[(2 * y) * KT_SIZE + 2 * x + 1];
            rgb c = img[(2 * y + 1) * KT_SIZE + 2 * x], d = img[(2 * y + 1) * KT_SIZE + 2 * x + 1];
            img1[y * 512 + x] = RGB((a.r + b.r + c.r + d.r) / 4, (a.g + b.g + c.g + d.g) / 4, (a.b + b.b + c.b + d.b) / 4);
        }
    static uint16_t map1[KT_MAP1_N * KT_MAP1_N];
    uint8_t *tiles1 = malloc(td->k1 * 64);
    vq_tiles(img1, 512, td->k1, map1, tiles1, td->seed + 1, "niveau 1");

    decode_tiles(map0, tiles0, KT_SIZE, img);
    snprintf(name, sizeof name, "%s_ground_vq", td->file);
    write_ppm(name, KT_SIZE, KT_SIZE, img);

    snprintf(name, sizeof name, "%s_map0.bin", td->file);   write_bin(name, map0, sizeof map0);
    snprintf(name, sizeof name, "%s_tiles0.bin", td->file); write_bin(name, tiles0, td->k0 * 64);
    snprintf(name, sizeof name, "%s_map1.bin", td->file);   write_bin(name, map1, sizeof map1);
    snprintf(name, sizeof name, "%s_tiles1.bin", td->file); write_bin(name, tiles1, td->k1 * 64);

    static uint8_t coll[KT_COLL_N * KT_COLL_N / 4];
    memset(coll, 0, sizeof coll);
    for (int i = 0; i < KT_COLL_N * KT_COLL_N; i++) coll[i >> 2] |= collcl[i] << ((i & 3) * 2);
    snprintf(name, sizeof name, "%s_coll.bin", td->file);   write_bin(name, coll, sizeof coll);

    for (int i = 0; i < 256; i++) to->pal[i] = to565(gpal[i]);
    to->outside = td->theme == 0 ? KM_GRASS_B * 16 + 7 : KM_DUNE * 16 + 7;

    /* Ligne médiane tous les KT_CENTER_STEP texels */
    to->ncenter = nc / KT_CENTER_STEP;
    to->center = malloc(sizeof(kcenter_t) * to->ncenter);
    for (int i = 0; i < to->ncenter; i++)
    {
        int j = i * KT_CENTER_STEP;
        to->center[i] = (kcenter_t){(int16_t)lrintf(cx[j] * 16), (int16_t)lrintf(cy[j] * 16), (int16_t)lrintf(chw[j])};
    }
    to->objs = malloc(sizeof(kobj_t) * nobj);
    memcpy(to->objs, objs, sizeof(kobj_t) * nobj);
    to->nobjs = nobj;

    /* Mini-carte */
    static uint8_t mm[KT_MINI_N * KT_MINI_N];
    memset(mm, 0, sizeof mm);
    float k = KT_SIZE / (float)KT_MINI_N;
    for (int y = 0; y < KT_MINI_N; y++)
        for (int x = 0; x < KT_MINI_N; x++)
        {
            int road = 0;
            for (int sy = 0; sy < 3 && !road; sy++)
                for (int sx = 0; sx < 3 && !road; sx++)
                {
                    tinfo_t t = track_info((x + (sx + 0.5f) / 3) * k, (y + (sy + 0.5f) / 3) * k);
                    if (t.valid && t.e < -4) road = 1;
                }
            mm[y * KT_MINI_N + x] = road ? 2 : 0;
        }
    for (int y = 0; y < KT_MINI_N; y++)
        for (int x = 0; x < KT_MINI_N; x++)
        {
            if (mm[y * KT_MINI_N + x]) continue;
            for (int dy = -1; dy <= 1; dy++)
                for (int dx = -1; dx <= 1; dx++)
                {
                    int xx = x + dx, yy = y + dy;
                    if (xx >= 0 && yy >= 0 && xx < KT_MINI_N && yy < KT_MINI_N && mm[yy * KT_MINI_N + xx] == 2)
                        mm[y * KT_MINI_N + x] = 1;
                }
        }
    for (int d = -6; d <= 6; d++)
    {
        float x, y;
        track_point(0, (float)d * chw[0] / 6, &x, &y);
        int mx = (int)(x / k), my = (int)(y / k);
        if (mx >= 0 && my >= 0 && mx < KT_MINI_N && my < KT_MINI_N) mm[my * KT_MINI_N + mx] = 3;
    }
    memset(to->mini, 0, sizeof to->mini);
    for (int i = 0; i < KT_MINI_N * KT_MINI_N; i++) to->mini[i >> 2] |= mm[i] << ((i & 3) * 2);

    free(img); free(img1); free(tiles0); free(tiles1);
}

/* ===================================================================== */
/* Panoramas                                                             */
/* ===================================================================== */

typedef struct { uint16_t pal[256]; uint16_t top, mid, low, haze; } pano_out_t;
static pano_out_t pout[KART_NB_TRACKS];

/* rampes de la palette du panorama */
enum { PR_FAR = 1, PR_SNOW, PR_MID, PR_NEAR, PR_MESA, PR_MESA2, PR_DUNE, PR_SUN };

static rgb sky_at(int theme, float row)   /* row : 0 en haut, 120 à l'horizon */
{
    rgb top, mid, low;
    if (theme == 0) { top = RGB(36, 104, 214); mid = RGB(104, 168, 240); low = RGB(206, 228, 250); }
    else { top = RGB(40, 28, 92); mid = RGB(206, 88, 120); low = RGB(255, 178, 92); }
    float t = row / 120.0f;
    return t < 0.55f ? mixc(top, mid, t / 0.55f) : mixc(mid, low, (t - 0.55f) / 0.45f);
}

static void gen_pano(int ti)
{
    int theme = tracks[ti].theme, seed = tracks[ti].seed + 300;
    rgb pal[256];
    for (int i = 0; i < 256; i++) pal[i] = RGB(255, 0, 255);
    rgb haze;
    if (theme == 0)
    {
        haze = RGB(196, 220, 244);
        ramp_fill2(pal, PR_FAR, RGB(70, 92, 140), RGB(196, 214, 238));
        ramp_fill2(pal, PR_SNOW, RGB(150, 170, 210), RGB(255, 255, 255));
        ramp_fill2(pal, PR_MID, RGB(44, 90, 84), RGB(140, 186, 160));
        ramp_fill2(pal, PR_NEAR, RGB(18, 52, 30), RGB(70, 128, 70));
        ramp_fill2(pal, 15, RGB(168, 186, 214), RGB(255, 255, 255));
    }
    else
    {
        haze = RGB(244, 166, 110);
        ramp_fill2(pal, PR_MESA, RGB(90, 40, 70), RGB(236, 130, 110));
        ramp_fill2(pal, PR_MESA2, RGB(60, 26, 54), RGB(170, 80, 80));
        ramp_fill2(pal, PR_DUNE, RGB(70, 30, 40), RGB(200, 110, 70));
        ramp_fill2(pal, PR_SUN, RGB(255, 190, 110), RGB(255, 252, 220));
        ramp_fill2(pal, 15, RGB(120, 56, 104), RGB(255, 200, 160));
    }

    static uint8_t img[KT_PANO_W * KT_PANO_H];
    static rgb prev[KT_PANO_W * 120];
    static float H1[KT_PANO_W], H2[KT_PANO_W], H3[KT_PANO_W];
    memset(img, 0, sizeof img);
    for (int x = 0; x < KT_PANO_W; x++)
    {
        float th = x * 2 * (float)M_PI / KT_PANO_W;
        if (theme == 0)
        {
            float ridge = 1 - fabsf(fbm_circ(th, 2.2f, 5, seed));          /* crêtes pointues */
            H1[x] = 8 + 54 * ridge * ridge + 4 * fbm_circ(th, 12, 3, seed + 7);
            H2[x] = 14 + 9 * fbm_circ(th, 5.0f, 4, seed + 1);
            H3[x] = 5 + 2.5f * fbm_circ(th, 40.0f, 3, seed + 2) + 2.0f * fabsf(sinf(x * 0.9f));
        }
        else
        {
            float base = fbm_circ(th, 4.0f, 5, seed);
            float mesa = smooth(0.02f, 0.12f, base);
            H1[x] = 12 + 30 * mesa + 3 * fbm_circ(th, 50, 2, seed + 1);
            H2[x] = 7 + 6 * fbm_circ(th, 5.0f, 4, seed + 2);
            H3[x] = mesa;
        }
    }
    for (int x = 0; x < KT_PANO_W; x++)
    {
        float th = x * 2 * (float)M_PI / KT_PANO_W;
        /* pente lissée : versant montant vers la droite = face au soleil (à gauche) */
        float slope = (H1[(x + 4) & (KT_PANO_W - 1)] - H1[(x - 4) & (KT_PANO_W - 1)]) / 8.0f;
        for (int r = 0; r < KT_PANO_H; r++)
        {
            float hgt = KT_PANO_H - r - 0.5f;   /* hauteur au-dessus de l'horizon */
            int idx = 0;
            float tex = fbm(x * 0.09f, hgt * 0.11f, 4, seed + 5);
            if (theme == 0)
            {
                if (hgt < H3[x])
                    idx = PR_NEAR * 16 + (int)clampf(6 + fbm_circ(th, 80, 2, seed + 3) * 4 + (hgt / H3[x]) * 3, 0, 15);
                else if (hgt < H2[x])
                    idx = PR_MID * 16 + (int)clampf(5 + (hgt / H2[x]) * 5 + tex * 3, 0, 15);
                else if (hgt < H1[x])
                {
                    float shade = 8.5f + clampf(slope, -1.5f, 1.5f) * 2.5f + tex * 2.5f + (hgt / 62) * 3 - 1.5f;
                    float snow = H1[x] - 9 + fbm(x * 0.15f, hgt * 0.2f, 2, seed + 6) * 3;
                    if (hgt > snow && H1[x] > 34)
                        idx = PR_SNOW * 16 + (int)clampf(shade + 3, 0, 15);
                    else
                        idx = PR_FAR * 16 + (int)clampf(shade, 0, 15);
                }
            }
            else
            {
                float mesa = H3[x];
                float sx = (x - 300.0f), sy = (hgt - 26.0f);
                float sd = sqrtf(sx * sx + sy * sy);
                if (hgt < H2[x])
                    idx = PR_DUNE * 16 + (int)clampf(4 + (hgt / H2[x]) * 6 + fbm_circ(th, 20, 3, seed + 3) * 3, 0, 15);
                else if (hgt < H1[x])
                {
                    int band = ((int)(hgt / 3.0f + tex * 1.2f)) & 1;
                    float shade = 6 + (hgt / 50) * 5 + (band ? 1.5f : 0) + tex * 1.5f + clampf(slope, -1, 1) * 2;
                    idx = (mesa > 0.5f ? PR_MESA : PR_MESA2) * 16 + (int)clampf(shade, 0, 15);
                }
                else if (sd < 15)
                    idx = PR_SUN * 16 + (int)clampf(15 - sd * 0.5f, 0, 15);
            }
            img[r * KT_PANO_W + x] = (uint8_t)idx;
        }
    }

    pano_out_t *po = &pout[ti];
    for (int i = 0; i < 256; i++) po->pal[i] = to565(pal[i]);
    po->top = to565(sky_at(theme, 0));
    po->mid = to565(sky_at(theme, 66));
    po->low = to565(sky_at(theme, 120));
    po->haze = to565(haze);

    char name[64];
    snprintf(name, sizeof name, "%s_pano.bin", tracks[ti].file);
    write_bin(name, img, sizeof img);

    if (preview_dir)
    {
        for (int r = 0; r < 120; r++)
            for (int x = 0; x < KT_PANO_W; x++)
            {
                rgb c = sky_at(theme, (float)r);
                int pr = r - (120 - KT_PANO_H);
                if (pr >= 0 && img[pr * KT_PANO_W + x]) c = pal[img[pr * KT_PANO_W + x]];
                prev[r * KT_PANO_W + x] = c;
            }
        snprintf(name, sizeof name, "%s_pano", tracks[ti].file);
        write_ppm(name, KT_PANO_W, 120, prev);
    }
}

static void gen_clouds(void)
{
    static uint8_t img[KT_CLOUD_W * KT_CLOUD_H];
    for (int y = 0; y < KT_CLOUD_H; y++)
        for (int x = 0; x < KT_CLOUD_W; x++)
        {
            float th = x * 2 * (float)M_PI / KT_CLOUD_W;
            float v = fbm(cosf(th) * 6 + 50, sinf(th) * 6 + 50 + y * 0.09f, 5, 777);
            float shape = v + 0.35f - fabsf(y - 15.0f) / 15.0f * 0.75f;
            float clump = fbm_circ(th, 2.0f, 2, 778);
            shape += clump * 0.4f;
            if (shape > 0.18f)
            {
                float light = 15 - (y / (float)KT_CLOUD_H) * 9 + v * 4;
                img[y * KT_CLOUD_W + x] = (uint8_t)(KT_CLOUD_BASE + (int)clampf(light, 1, 15));
            }
            else
                img[y * KT_CLOUD_W + x] = 0;
        }
    write_bin("clouds.bin", img, sizeof img);
}

/* ===================================================================== */
/* Sprites : ray-marching de champs de distance                          */
/* ===================================================================== */

typedef struct { float x, y, z; } v3;
static v3 V(float x, float y, float z) { v3 v = {x, y, z}; return v; }
static v3 vadd(v3 a, v3 b) { return V(a.x + b.x, a.y + b.y, a.z + b.z); }
static v3 vsub(v3 a, v3 b) { return V(a.x - b.x, a.y - b.y, a.z - b.z); }
static v3 vmul(v3 a, float k) { return V(a.x * k, a.y * k, a.z * k); }
static float vdot(v3 a, v3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
static float vlen(v3 a) { return sqrtf(vdot(a, a)); }
static v3 vnorm(v3 a) { return vmul(a, 1.0f / vlen(a)); }

static float sd_rbox(v3 p, v3 b, float r)
{
    v3 q = V(fabsf(p.x) - b.x, fabsf(p.y) - b.y, fabsf(p.z) - b.z);
    v3 m = V(fmaxf(q.x, 0), fmaxf(q.y, 0), fmaxf(q.z, 0));
    return vlen(m) + fminf(fmaxf(q.x, fmaxf(q.y, q.z)), 0) - r;
}
static float sd_capsule(v3 p, v3 a, v3 b, float r)
{
    v3 pa = vsub(p, a), ba = vsub(b, a);
    float h = clampf(vdot(pa, ba) / vdot(ba, ba), 0, 1);
    return vlen(vsub(pa, vmul(ba, h))) - r;
}
static float sd_sphere(v3 p, v3 c, float r) { return vlen(vsub(p, c)) - r; }
/* cylindre d'axe y */
static float sd_cyl_y(v3 p, float r, float h, float round)
{
    float dx = sqrtf(p.x * p.x + p.z * p.z) - r + round, dy = fabsf(p.y) - h + round;
    return fminf(fmaxf(dx, dy), 0) + sqrtf(fmaxf(dx, 0) * fmaxf(dx, 0) + fmaxf(dy, 0) * fmaxf(dy, 0)) - round;
}
/* cylindre d'axe z */
static float sd_cyl_z(v3 p, float r, float h)
{
    float dx = sqrtf(p.x * p.x + p.y * p.y) - r, dz = fabsf(p.z) - h;
    return fminf(fmaxf(dx, dz), 0) + sqrtf(fmaxf(dx, 0) * fmaxf(dx, 0) + fmaxf(dz, 0) * fmaxf(dz, 0));
}
static float sd_torus_z(v3 p, float R, float r)
{
    float q = sqrtf(p.x * p.x + p.y * p.y) - R;
    return sqrtf(q * q + p.z * p.z) - r;
}
/* cône d'axe z, base de rayon r à z = 0, sommet à z = h */
static float sd_cone(v3 p, float r, float h)
{
    float q = sqrtf(p.x * p.x + p.y * p.y);
    float k = r / h;
    float d = (q - r + p.z * k) / sqrtf(1 + k * k);
    return fmaxf(d, fmaxf(-p.z, p.z - h));
}
static v3 rot_z(v3 p, float a) { float c = cosf(a), s = sinf(a); return V(c * p.x - s * p.y, s * p.x + c * p.y, p.z); }

/* Rampes de la palette des sprites */
enum {
    SR_GRAY = 0, SR_BODY, SR_SUIT, SR_TIRE, SR_METAL, SR_VISOR, SR_WOOD, SR_PINE,
    SR_LEAF, SR_PALM, SR_CACTUS, SR_ROCK, SR_RED, SR_WHITE, SR_YELLOW, SR_SAND
};

typedef struct { float d; int ramp; float bias; float gloss; } sdhit_t;

static sdhit_t H(float d, int ramp, float bias, float gloss) { sdhit_t h = {d, ramp, bias, gloss}; return h; }
static sdhit_t hmin(sdhit_t a, sdhit_t b) { return a.d < b.d ? a : b; }

static float g_steer = 0;      /* braquage des roues avant (rad) */
static int g_scene = 0;        /* SPR_* en cours */

static sdhit_t sd_kart(v3 p)
{
    sdhit_t h = H(1e9f, 0, 0, 0);
    v3 q = V(p.x, fabsf(p.y), p.z);    /* symétrie gauche / droite */

    h = hmin(h, H(sd_rbox(vsub(p, V(0, 0, 1.6f)), V(6.6f, 3.4f, 0.45f), 0.4f), SR_GRAY, -2, 0));       /* plancher */
    h = hmin(h, H(sd_rbox(vsub(p, V(-0.6f, 0, 2.6f)), V(4.8f, 2.6f, 0.8f), 1.0f), SR_BODY, 0, 0.6f)); /* caisse */
    h = hmin(h, H(sd_rbox(vsub(p, V(5.2f, 0, 2.2f)), V(1.8f, 2.4f, 0.55f), 0.7f), SR_BODY, 0, 0.6f)); /* nez */
    h = hmin(h, H(sd_rbox(vsub(p, V(7.4f, 0, 1.5f)), V(0.35f, 4.0f, 0.35f), 0.3f), SR_GRAY, -1, 0.2f)); /* pare-chocs */
    h = hmin(h, H(sd_rbox(vsub(q, V(0.4f, 3.8f, 2.0f)), V(3.0f, 0.8f, 0.6f), 0.5f), SR_BODY, -1, 0.5f)); /* pontons */
    h = hmin(h, H(sd_rbox(vsub(p, V(-5.4f, 0, 3.0f)), V(1.2f, 2.0f, 1.1f), 0.5f), SR_METAL, 0, 0.5f));  /* moteur */
    h = hmin(h, H(sd_capsule(q, V(-6.2f, 1.1f, 3.5f), V(-7.9f, 1.3f, 3.9f), 0.45f), SR_METAL, 2, 0.9f)); /* échappements */
    h = hmin(h, H(sd_rbox(vsub(p, V(-7.0f, 0, 5.5f)), V(0.7f, 5.0f, 0.22f), 0.15f), SR_BODY, 1, 0.6f)); /* aileron */
    h = hmin(h, H(sd_rbox(vsub(q, V(-6.8f, 2.4f, 4.5f)), V(0.3f, 0.2f, 1.0f), 0.1f), SR_GRAY, -2, 0));   /* supports */
    h = hmin(h, H(sd_rbox(vsub(p, V(-3.4f, 0, 4.0f)), V(0.5f, 1.8f, 1.5f), 0.4f), SR_GRAY, -1, 0));      /* siège */

    /* roues : avant braquées, arrière plus grosses */
    for (int side = -1; side <= 1; side += 2)
    {
        v3 fw = vsub(p, V(5.0f, side * 4.9f, 2.0f));
        fw = rot_z(fw, -g_steer);
        float dfw = sd_cyl_y(fw, 2.0f, 0.8f, 0.35f);
        float hub = sqrtf(fw.x * fw.x + fw.z * fw.z);
        h = hmin(h, H(dfw, (hub < 1.0f && fabsf(fw.y) > 0.5f) ? SR_METAL : SR_TIRE, 0, 0.1f));
        v3 rw = vsub(p, V(-4.6f, side * 5.1f, 2.4f));
        float drw = sd_cyl_y(rw, 2.4f, 1.1f, 0.4f);
        float hub2 = sqrtf(rw.x * rw.x + rw.z * rw.z);
        h = hmin(h, H(drw, (hub2 < 1.1f && fabsf(rw.y) > 0.8f) ? SR_METAL : SR_TIRE, 0, 0.1f));
    }

    /* pilote */
    h = hmin(h, H(sd_capsule(p, V(-2.5f, 0, 3.4f), V(-1.9f, 0, 5.9f), 1.7f), SR_SUIT, -1, 0.2f));
    h = hmin(h, H(sd_capsule(q, V(-1.8f, 1.6f, 5.5f), V(0.9f, 1.0f, 4.6f), 0.6f), SR_SUIT, -1, 0.2f));
    h = hmin(h, H(sd_rbox(vsub(p, V(1.3f, 0, 4.6f)), V(0.2f, 1.2f, 0.3f), 0.2f), SR_GRAY, -2, 0.3f));   /* volant */
    v3 hc = V(-1.5f, 0, 7.8f);
    float dh = sd_sphere(p, hc, 2.2f);
    v3 hp = vsub(p, hc);
    int visor = hp.x > 0.9f && hp.z > -0.6f && hp.z < 0.9f;
    int stripe = fabsf(hp.y) < 0.5f && hp.z > 0.6f;
    h = hmin(h, H(dh, visor ? SR_VISOR : (stripe ? SR_WHITE : SR_SUIT), visor ? 0 : 1.5f, visor ? 1.2f : 0.9f));
    return h;
}

static sdhit_t sd_object(v3 p)
{
    sdhit_t h = H(1e9f, 0, 0, 0);
    switch (g_scene - SPR_OBJ)
    {
        case KO_PINE:
        {
            h = H(sd_cyl_z(vsub(p, V(0, 0, 4)), 1.3f, 4.5f), SR_WOOD, 0, 0);
            float n = fbm(p.x * 0.7f + 3, p.y * 0.7f + p.z * 0.7f, 3, 5) * 0.9f;
            float rs[4] = {12, 10, 7.5f, 5}, zs[4] = {6, 15, 23, 30}, hs[4] = {15, 13, 11, 10};
            for (int i = 0; i < 4; i++)
                h = hmin(h, H(sd_cone(vsub(p, V(0, 0, zs[i])), rs[i], hs[i]) + n * 0.6f, SR_PINE, 0, 0));
            break;
        }
        case KO_TREE:
        {
            h = H(sd_capsule(p, V(0, 0, 0), V(0, 0, 14), 1.7f), SR_WOOD, 0, 0);
            float n = fbm(p.x * 0.45f + 7, p.y * 0.45f + p.z * 0.45f, 4, 9) * 2.2f;
            float d = sd_sphere(p, V(0, 0, 22), 10.5f);
            d = fminf(d, sd_sphere(p, V(6, 1, 18), 7.5f));
            d = fminf(d, sd_sphere(p, V(-6, -1, 18.5f), 7.5f));
            d = fminf(d, sd_sphere(p, V(1, 4, 27), 7.5f));
            d = fminf(d, sd_sphere(p, V(-2, -3, 28), 7));
            h = hmin(h, H(d + n, SR_LEAF, 0, 0));
            break;
        }
        case KO_BUSH:
        {
            float n = fbm(p.x * 0.8f + 1, p.y * 0.8f + p.z * 0.8f, 3, 13) * 1.0f;
            float d = sd_sphere(p, V(0, 0, 3.2f), 4.6f);
            d = fminf(d, sd_sphere(p, V(3.2f, 1, 2.4f), 3.4f));
            d = fminf(d, sd_sphere(p, V(-3.4f, -1, 2.4f), 3.4f));
            h = H(fmaxf(d + n, -p.z), SR_LEAF, -1.5f, 0);
            break;
        }
        case KO_TIRES:
            for (int i = 0; i < 3; i++)
            {
                v3 c = vsub(p, V(0, 0, 0.9f + i * 1.75f));
                float d = sd_torus_z(c, 2.0f, 0.95f);
                int ring = i == 1 && c.z > -0.35f && c.z < 0.35f;
                h = hmin(h, H(d, ring ? SR_RED : SR_TIRE, ring ? 1 : 0, 0.3f));
            }
            break;
        case KO_SIGN:
        {
            h = H(sd_cyl_z(vsub(p, V(0, -4, 3)), 0.45f, 3), SR_METAL, 0, 0.5f);
            h = hmin(h, H(sd_cyl_z(vsub(p, V(0, 4, 3)), 0.45f, 3), SR_METAL, 0, 0.5f));
            v3 c = vsub(p, V(0, 0, 9));
            float d = sd_rbox(c, V(0.35f, 7.0f, 3.2f), 0.2f);
            /* chevrons > vers la droite de l'image */
            float u = c.y * 0.9f - fabsf(c.z) * 1.0f;
            int red = fmodf(u + 100, 4.6f) < 2.3f;
            int border = fabsf(c.z) > 2.7f || fabsf(c.y) > 6.5f;
            h = hmin(h, H(d, border ? SR_WHITE : (red ? SR_RED : SR_WHITE), 0, 0.3f));
            break;
        }
        case KO_FLAG:
        {
            h = H(sd_cyl_z(vsub(p, V(0, 0, 16)), 0.6f, 16), SR_WHITE, -2, 0.6f);
            float wave = sinf(p.y * 0.5f) * 0.9f;
            v3 c = vsub(p, V(wave, 6.5f, 27));
            float d = sd_rbox(c, V(0.2f, 6.0f, 3.6f), 0.1f);
            int chk = (((int)floorf((c.y + 12) / 2.0f)) + ((int)floorf((c.z + 12) / 2.0f))) & 1;
            h = hmin(h, H(d, SR_GRAY, chk ? 13 : -8, 0.2f));
            break;
        }
        case KO_PALM:
        {
            /* tronc courbé en anneaux */
            float best = 1e9f;
            v3 prevp = V(0, 0, 0);
            for (int i = 1; i <= 8; i++)
            {
                float t = i / 8.0f;
                v3 np = V(0, 4.5f * t * t, 32 * t);
                best = fminf(best, sd_capsule(p, prevp, np, 1.6f - t * 0.5f));
                prevp = np;
            }
            int ring = fmodf(p.z + 100, 2.4f) < 0.6f;
            h = H(best, SR_WOOD, ring ? -2.5f : 1, 0);
            v3 top = V(0, 4.5f, 32);
            for (int i = 0; i < 8; i++)
            {
                float a = i * 0.785f + 0.3f;
                v3 dir = V(cosf(a), sinf(a), 0);
                v3 mid = vadd(top, vadd(vmul(dir, 6), V(0, 0, 2.0f)));
                v3 tip = vadd(top, vadd(vmul(dir, 12), V(0, 0, -3.5f)));
                float d = fminf(sd_capsule(p, top, mid, 1.4f), sd_capsule(p, mid, tip, 1.0f));
                h = hmin(h, H(d, SR_PALM, 0, 0.1f));
            }
            h = hmin(h, H(sd_sphere(p, V(1.2f, 4.5f, 30.5f), 1.1f), SR_WOOD, -2, 0.3f));
            h = hmin(h, H(sd_sphere(p, V(-0.8f, 5.6f, 30.8f), 1.1f), SR_WOOD, -2, 0.3f));
            break;
        }
        case KO_CACTUS:
        {
            float ang = atan2f(p.y, p.x);
            float rib = cosf(ang * 8) * 0.18f;
            float d = sd_capsule(p, V(0, 0, 0), V(0, 0, 17), 2.4f);
            d = fminf(d, sd_capsule(p, V(0, 0, 8), V(0, 4.5f, 9), 1.4f));
            d = fminf(d, sd_capsule(p, V(0, 4.5f, 9), V(0, 4.5f, 14), 1.4f));
            d = fminf(d, sd_capsule(p, V(0, 0, 11), V(0, -4, 12), 1.3f));
            d = fminf(d, sd_capsule(p, V(0, -4, 12), V(0, -4, 16), 1.3f));
            h = H(fmaxf(d + rib, -p.z), SR_CACTUS, 0, 0.2f);
            break;
        }
        case KO_ROCK:
        {
            float n = fbm(p.x * 0.35f + 3, p.y * 0.35f + p.z * 0.5f, 4, 21) * 2.4f;
            v3 c = vsub(p, V(0, 0, 2.5f));
            c.z *= 1.35f;
            h = H(fmaxf(sd_sphere(c, V(0, 0, 0), 6.0f) + n, -p.z), SR_ROCK, 0, 0.1f);
            break;
        }
    }
    return h;
}

static sdhit_t scene(v3 p) { return g_scene <= SPR_KART_TURN ? sd_kart(p) : sd_object(p); }

static v3 scene_normal(v3 p)
{
    float e = 0.04f;
    float dx = scene(vadd(p, V(e, 0, 0))).d - scene(vsub(p, V(e, 0, 0))).d;
    float dy = scene(vadd(p, V(0, e, 0))).d - scene(vsub(p, V(0, e, 0))).d;
    float dz = scene(vadd(p, V(0, 0, e))).d - scene(vsub(p, V(0, 0, e))).d;
    return vnorm(V(dx, dy, dz));
}

static rgb spal[256];

static void sprite_palette(void)
{
    for (int i = 0; i < 256; i++) spal[i] = RGB(255, 0, 255);
    ramp_fill2(spal, SR_GRAY, RGB(12, 12, 18), RGB(250, 250, 250));
    ramp_fill(spal, SR_BODY, RGB(214, 40, 40));          /* remplacées par pilote */
    ramp_fill(spal, SR_SUIT, RGB(250, 210, 50));
    ramp_fill2(spal, SR_TIRE, RGB(10, 10, 14), RGB(110, 110, 120));
    ramp_fill2(spal, SR_METAL, RGB(40, 46, 60), RGB(240, 246, 255));
    ramp_fill2(spal, SR_VISOR, RGB(10, 20, 50), RGB(150, 230, 255));
    ramp_fill(spal, SR_WOOD, RGB(120, 78, 46));
    ramp_fill(spal, SR_PINE, RGB(38, 110, 62));
    ramp_fill(spal, SR_LEAF, RGB(76, 150, 52));
    ramp_fill(spal, SR_PALM, RGB(96, 160, 50));
    ramp_fill(spal, SR_CACTUS, RGB(70, 140, 80));
    ramp_fill(spal, SR_ROCK, RGB(150, 112, 92));
    ramp_fill(spal, SR_RED, RGB(220, 40, 36));
    ramp_fill2(spal, SR_WHITE, RGB(110, 110, 124), RGB(255, 255, 255));
    ramp_fill2(spal, SR_YELLOW, RGB(220, 70, 10), RGB(255, 250, 170));
    ramp_fill(spal, SR_SAND, RGB(220, 180, 120));
    spal[0] = RGB(0, 0, 0);
}

/* Couleurs des pilotes : carrosserie, combinaison */
static const rgb driver_cols[KART_NB_DRIVERS][2] = {
    {{216, 36, 36}, {250, 206, 46}},     /* FLAMME */
    {{36, 98, 232}, {236, 236, 246}},    /* OCEAN */
    {{56, 186, 64}, {250, 136, 36}},     /* PISTACHE */
    {{250, 210, 36}, {136, 64, 206}},    /* CITRON */
    {{146, 56, 206}, {56, 206, 226}},    /* MYRTILLE */
    {{240, 104, 168}, {70, 70, 86}},     /* PRALINE */
};

#define MAXSPR_PIX 200000
static uint8_t spr_pix[MAXSPR_PIX];
static int spr_used;
static ksprite_t spr_tab[SPR_NB];

/* Rendu orthographique d'un sprite. yaw : rotation du modèle par rapport à
 * la vue (0 = vu de dos pour le kart), pitch : plongée de la caméra.
 * ppt : pixels par texel. */
static void render_sprite(int id, float yaw, float pitch, float ppt, int cw, int chh, int ax, int ay)
{
    g_scene = id;
    float cp = cosf(pitch), sp = sinf(pitch), cyw = cosf(yaw), syw = sinf(yaw);
    /* repère de la vue : X avant (dans l'écran), Y droite, Z haut */
    v3 dir = V(cp, 0, -sp), up = V(sp, 0, cp), right = V(0, 1, 0);
    v3 L = vnorm(V(-0.55f, -0.6f, 0.75f));    /* lumière en haut à gauche, devant */

    uint8_t *img = calloc(cw * chh, 1);
    const int SS = 3;
    for (int py = 0; py < chh; py++)
        for (int px = 0; px < cw; px++)
        {
            int hits = 0, rampc[16] = {0};
            float shade_sum[16] = {0};
            for (int sy = 0; sy < SS; sy++)
                for (int sx = 0; sx < SS; sx++)
                {
                    float u = (px + (sx + 0.5f) / SS - ax) / ppt;
                    float v = (ay - (py + (sy + 0.5f) / SS)) / ppt;
                    v3 o = vadd(vadd(vmul(right, u), vmul(up, v)), vmul(dir, -80));
                    float t = 0;
                    int hit = 0;
                    v3 p = o;
                    for (int it = 0; it < 160 && t < 160; it++)
                    {
                        p = vadd(o, vmul(dir, t));
                        /* passage repère vue -> modèle */
                        v3 m = V(p.x * cyw + p.y * syw, -(-p.x * syw + p.y * cyw), p.z);
                        float d = scene(m).d;
                        if (d < 0.01f) { hit = 1; break; }
                        t += fmaxf(d * 0.7f, 0.01f);
                    }
                    if (!hit) continue;
                    v3 m = V(p.x * cyw + p.y * syw, -(-p.x * syw + p.y * cyw), p.z);
                    sdhit_t sh = scene(m);
                    v3 n = scene_normal(m);
                    /* normale modèle -> vue */
                    float nr = -n.y;
                    v3 nv = V(n.x * cyw - nr * syw, n.x * syw + nr * cyw, n.z);
                    float diff = fmaxf(0, vdot(nv, L));
                    v3 hv = vnorm(vsub(L, dir));
                    float spec = powf(fmaxf(0, vdot(nv, hv)), 24) * sh.gloss;
                    float rim = powf(1 - fmaxf(0, -vdot(nv, dir)), 3) * 0.25f;
                    float lum = 0.22f + 0.78f * diff + spec + rim;
                    float shade = 1.5f + lum * 11.5f + sh.bias;
                    hits++;
                    rampc[sh.ramp]++;
                    shade_sum[sh.ramp] += shade;
                }
            if (hits * 2 < SS * SS) continue;
            int br = 0;
            for (int r = 1; r < 16; r++) if (rampc[r] > rampc[br]) br = r;
            int s = (int)clampf(shade_sum[br] / rampc[br] + 0.5f, 1, 15);
            img[py * cw + px] = (uint8_t)(br * 16 + s);
        }

    /* contour sombre d'un pixel autour de la silhouette */
    uint8_t *out = calloc(cw * chh, 1);
    memcpy(out, img, cw * chh);
    for (int y = 0; y < chh; y++)
        for (int x = 0; x < cw; x++)
        {
            if (img[y * cw + x]) continue;
            int n = 0;
            if (x > 0 && img[y * cw + x - 1]) n++;
            if (x < cw - 1 && img[y * cw + x + 1]) n++;
            if (y > 0 && img[(y - 1) * cw + x]) n++;
            if (y < chh - 1 && img[(y + 1) * cw + x]) n++;
            if (n) out[y * cw + x] = SR_GRAY * 16 + 1;
        }

    /* recadrage au plus juste */
    int x0 = cw, x1 = -1, y0 = chh, y1 = -1;
    for (int y = 0; y < chh; y++)
        for (int x = 0; x < cw; x++)
            if (out[y * cw + x]) { if (x < x0) x0 = x; if (x > x1) x1 = x; if (y < y0) y0 = y; if (y > y1) y1 = y; }
    if (x1 < 0) { x0 = y0 = 0; x1 = y1 = 0; }
    int w = x1 - x0 + 1, h = y1 - y0 + 1;
    spr_tab[id] = (ksprite_t){(uint16_t)w, (uint16_t)h, (int16_t)(ax - x0), (int16_t)(ay - y0),
                              (uint16_t)lrintf(256.0f / ppt), (uint32_t)spr_used};
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++)
            spr_pix[spr_used++] = out[(y + y0) * cw + x + x0];
    free(img);
    free(out);
}

static void gen_sprites(void)
{
    sprite_palette();
    spr_used = 0;
    const float KPITCH = 0.62f;   /* ~36° : plongée de la caméra de jeu */
    for (int k = 0; k <= 8; k++)
    {
        g_steer = 0;
        render_sprite(SPR_KART + k, k * (float)M_PI / 8, KPITCH, 4.0f, 80, 64, 40, 42);
    }
    g_steer = -0.42f;   /* roues tournées vers la droite, comme le nez */
    render_sprite(SPR_KART_TURN, 0.14f, KPITCH, 4.0f, 80, 64, 40, 42);
    g_steer = 0;

    struct { int ko; float ppt; int w, h, ax, ay; } objs_def[KO_NB] = {
        {KO_PINE, 2.0f, 64, 112, 32, 108},
        {KO_TREE, 2.0f, 72, 96, 36, 92},
        {KO_BUSH, 2.5f, 48, 32, 24, 28},
        {KO_TIRES, 3.0f, 24, 32, 12, 28},
        {KO_SIGN, 2.5f, 48, 40, 24, 36},
        {KO_FLAG, 2.0f, 48, 80, 16, 76},
        {KO_PALM, 2.0f, 80, 104, 32, 100},
        {KO_CACTUS, 2.5f, 40, 56, 20, 52},
        {KO_ROCK, 2.5f, 48, 36, 24, 32},
    };
    for (int i = 0; i < KO_NB; i++)
        render_sprite(SPR_OBJ + objs_def[i].ko, 0, 0.18f, objs_def[i].ppt, objs_def[i].w, objs_def[i].h,
                      objs_def[i].ax, objs_def[i].ay);

    write_bin("sprites.bin", spr_pix, spr_used);

    if (preview_dir)
    {
        /* planche de tous les sprites, avec la couleur du pilote 0 */
        int W = 640, Hh = 0, x = 0, y = 0, rowh = 0;
        for (int i = 0; i < SPR_NB; i++)
        {
            if (x + spr_tab[i].w > W) { x = 0; y += rowh + 4; rowh = 0; }
            x += spr_tab[i].w + 4;
            if (spr_tab[i].h > rowh) rowh = spr_tab[i].h;
        }
        Hh = y + rowh;
        rgb *img = malloc(sizeof(rgb) * W * Hh);
        for (int i = 0; i < W * Hh; i++) img[i] = RGB(120, 160, 120);
        x = y = rowh = 0;
        for (int i = 0; i < SPR_NB; i++)
        {
            const ksprite_t *s = &spr_tab[i];
            if (x + s->w > W) { x = 0; y += rowh + 4; rowh = 0; }
            for (int yy = 0; yy < s->h; yy++)
                for (int xx = 0; xx < s->w; xx++)
                {
                    uint8_t c = spr_pix[s->offset + yy * s->w + xx];
                    if (c) img[(y + yy) * W + x + xx] = spal[c];
                }
            x += s->w + 4;
            if (s->h > rowh) rowh = s->h;
        }
        write_ppm("sprites", W, Hh, img);
        free(img);
    }
}

/* ===================================================================== */
/* kart_data.c                                                           */
/* ===================================================================== */

static void emit_u16(FILE *f, const char *decl, const uint16_t *v, int n)
{
    fprintf(f, "%s = {", decl);
    for (int i = 0; i < n; i++) fprintf(f, "%s0x%04X,", (i % 12) ? " " : "\n    ", v[i]);
    fprintf(f, "\n};\n\n");
}
static void emit_u8(FILE *f, const char *decl, const uint8_t *v, int n)
{
    fprintf(f, "%s = {", decl);
    for (int i = 0; i < n; i++) fprintf(f, "%s0x%02X,", (i % 16) ? " " : "\n    ", v[i]);
    fprintf(f, "\n};\n\n");
}

static void emit_c(void)
{
    FILE *f = fopen(OUT_C, "w");
    if (!f) { perror(OUT_C); exit(1); }
    fprintf(f, "/* Généré par assets/kart_gen.c : ne pas modifier à la main. */\n\n");
    fprintf(f, "#include \"kart_assets.h\"\n\n");
    fprintf(f, "/* Gros blocs binaires inclus tels quels depuis assets/ (chemins relatifs à\n"
               " * firmware/, d'où make est lancé) */\n");
    fprintf(f, "#ifdef __APPLE__\n#define KART_SECTION \".const_data\"\n#define KART_SYM(s) \"_\" #s\n"
               "#else\n#define KART_SECTION \".section .rodata.kart,\\\"a\\\"\"\n#define KART_SYM(s) #s\n#endif\n");
    fprintf(f, "#define KART_BIN(sym, file) \\\n    extern const uint8_t sym[]; \\\n"
               "    __asm__(KART_SECTION \"\\n.balign 4\\n.globl \" KART_SYM(sym) \"\\n\" KART_SYM(sym) \":\\n.incbin \\\"\" file \"\\\"\\n.text\\n\")\n\n");

    const char *parts[] = {"map0", "tiles0", "map1", "tiles1", "coll", "pano"};
    for (int t = 0; t < KART_NB_TRACKS; t++)
        for (int p = 0; p < 6; p++)
            fprintf(f, "KART_BIN(kart_%s_%s, \"Game/kart/assets/%s_%s.bin\");\n", tracks[t].file, parts[p], tracks[t].file, parts[p]);
    fprintf(f, "KART_BIN(kart_clouds, \"Game/kart/assets/clouds.bin\");\n");
    fprintf(f, "KART_BIN(kart_sprite_pixels, \"Game/kart/assets/sprites.bin\");\n\n");

    char decl[128];
    for (int t = 0; t < KART_NB_TRACKS; t++)
    {
        snprintf(decl, sizeof decl, "static const uint16_t %s_ground_pal[256]", tracks[t].file);
        emit_u16(f, decl, tout[t].pal, 256);
        snprintf(decl, sizeof decl, "static const uint16_t %s_pano_pal[256]", tracks[t].file);
        emit_u16(f, decl, pout[t].pal, 256);
        fprintf(f, "static const kcenter_t %s_center[%d] = {", tracks[t].file, tout[t].ncenter);
        for (int i = 0; i < tout[t].ncenter; i++)
            fprintf(f, "%s{%d, %d, %d},", (i % 5) ? " " : "\n    ", tout[t].center[i].x, tout[t].center[i].y, tout[t].center[i].hw);
        fprintf(f, "\n};\n\n");
        fprintf(f, "static const kobj_t %s_objs[%d] = {", tracks[t].file, tout[t].nobjs);
        for (int i = 0; i < tout[t].nobjs; i++)
            fprintf(f, "%s{%d, %d, %d, %d},", (i % 5) ? " " : "\n    ", tout[t].objs[i].x, tout[t].objs[i].y, tout[t].objs[i].type, tout[t].objs[i].flip);
        fprintf(f, "\n};\n\n");
        snprintf(decl, sizeof decl, "static const uint8_t %s_mini[%d]", tracks[t].file, KT_MINI_N * KT_MINI_N / 4);
        emit_u8(f, decl, tout[t].mini, KT_MINI_N * KT_MINI_N / 4);
    }

    fprintf(f, "const ktrack_t kart_tracks[KART_NB_TRACKS] = {\n");
    for (int t = 0; t < KART_NB_TRACKS; t++)
    {
        const char *n = tracks[t].file;
        fprintf(f, "    {\"%s\",\n", tracks[t].name);
        fprintf(f, "     (const uint16_t *)kart_%s_map0, kart_%s_tiles0, (const uint16_t *)kart_%s_map1, kart_%s_tiles1,\n", n, n, n, n);
        fprintf(f, "     kart_%s_coll, %s_ground_pal, %d,\n", n, n, tout[t].outside);
        fprintf(f, "     kart_%s_pano, %s_pano_pal, 0x%04X, 0x%04X, 0x%04X, 0x%04X,\n", n, n, pout[t].top, pout[t].mid, pout[t].low, pout[t].haze);
        fprintf(f, "     %s_center, %d, %s_objs, %d, %s_mini},\n", n, tout[t].ncenter, n, tout[t].nobjs, n);
    }
    fprintf(f, "};\n\n");

    fprintf(f, "const ksprite_t kart_sprites[SPR_NB] = {\n");
    for (int i = 0; i < SPR_NB; i++)
        fprintf(f, "    {%d, %d, %d, %d, %d, %u},\n", spr_tab[i].w, spr_tab[i].h, spr_tab[i].ax, spr_tab[i].ay, spr_tab[i].scale, spr_tab[i].offset);
    fprintf(f, "};\n\n");

    uint16_t sp[256];
    for (int i = 0; i < 256; i++) sp[i] = to565(spal[i]);
    emit_u16(f, "const uint16_t kart_sprite_pal[256]", sp, 256);

    fprintf(f, "const uint16_t kart_driver_ramps[KART_NB_DRIVERS][2][16] = {\n");
    for (int d = 0; d < KART_NB_DRIVERS; d++)
    {
        fprintf(f, "    {{");
        for (int s = 0; s < 16; s++) fprintf(f, "0x%04X%s", to565(ramp_color(driver_cols[d][0], (float)s)), s < 15 ? ", " : "");
        fprintf(f, "},\n     {");
        for (int s = 0; s < 16; s++) fprintf(f, "0x%04X%s", to565(ramp_color(driver_cols[d][1], (float)s)), s < 15 ? ", " : "");
        fprintf(f, "}},\n");
    }
    fprintf(f, "};\n");
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc > 1) preview_dir = argv[1];
    near_idx = malloc(sizeof(int) * KT_SIZE * KT_SIZE);
    shadow_map = malloc(sizeof(float) * KT_SIZE * KT_SIZE);

    int only_sprites = argc > 2 && !strcmp(argv[2], "sprites");
    if (argc > 2 && !strcmp(argv[2], "layout"))
    {
        /* aperçu rapide du tracé : route, dégagement, mur */
        static rgb img[256 * 256];
        for (int t = 0; t < KART_NB_TRACKS; t++)
        {
            build_centerline(tracks[t].cp, tracks[t].ncp);
            build_nearest();
            for (int y = 0; y < 256; y++)
                for (int x = 0; x < 256; x++)
                {
                    tinfo_t ti = track_info(x * 4 + 2.0f, y * 4 + 2.0f);
                    float e = ti.valid ? ti.e : 999;
                    rgb c = e < 0 ? RGB(90, 90, 100) : e < RUNOFF ? RGB(90, 170, 70) : e < RUNOFF + WALL_W ? RGB(30, 80, 30) : RGB(150, 200, 120);
                    if (ti.valid && ti.s < 10 && e < 0) c = RGB(255, 255, 255);
                    if (ti.valid && fabsf(ti.curv) > 0.0045f && e < 0 && e > -4) c = RGB(220, 40, 40);
                    img[y * 256 + x] = c;
                }
            char n[32];
            snprintf(n, sizeof n, "layout%d", t + 1);
            write_ppm(n, 256, 256, img);
            printf("circuit %d : %d texels\n", t + 1, nc);
        }
        return 0;
    }
    if (!only_sprites)
    {
        for (int t = 0; t < KART_NB_TRACKS; t++)
        {
            gen_track(t);
            gen_pano(t);
        }
        gen_clouds();
    }
    gen_sprites();
    if (!only_sprites) emit_c();
    return 0;
}
