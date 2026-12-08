/* Turbo Kart : rendu de la scène (ciel, sol, décor, karts, particules) et
 * affichage tête haute. Dessine dans gfx_fb ; kart.c appelle gfx_present(). */
#pragma GCC optimize("O3")

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kart_game.h"
#include "gfx.h"

#define PI 3.14159265f

#define FOG_NEAR 220.0f
#define FOG_FAR  950.0f
#define SKY_ROWS 160

static uint16_t fog_pal[M7_FOG_LEVELS * 256] CCM_BSS;
static uint16_t sky_rows[SKY_ROWS] CCM_BSS;
static uint16_t drv_pal[KART_NB_DRIVERS][256] CCM_BSS;
static int cur_track = -1;

static float wrap_angle(float a)
{
    while (a > PI) a -= 2 * PI;
    while (a < -PI) a += 2 * PI;
    return a;
}

void kd_init(int track)
{
    const ktrack_t *t = &kart_tracks[track];
    if (track != cur_track)
    {
        m7_fog_palettes(t->ground_pal, t->haze, fog_pal);
        m7_sky_rows(t->sky_top, t->sky_mid, t->sky_low, CAM_HORIZON, sky_rows);
        for (int y = CAM_HORIZON; y < SKY_ROWS; y++)
            sky_rows[y] = t->sky_low;
        cur_track = track;
    }
    for (int d = 0; d < KART_NB_DRIVERS; d++)
    {
        memcpy(drv_pal[d], kart_sprite_pal, sizeof drv_pal[d]);
        memcpy(&drv_pal[d][KSP_BODY], kart_driver_ramps[d][0], 32);
        memcpy(&drv_pal[d][KSP_SUIT], kart_driver_ramps[d][1], 32);
    }
}

const uint16_t *kd_driver_pal(int driver)
{
    return drv_pal[driver];
}

static void ground_desc(const ktrack_t *t, m7_ground_t *g)
{
    g->map0 = t->map0;
    g->tiles0 = t->tiles0;
    g->map1 = t->map1;
    g->tiles1 = t->tiles1;
    g->log2_size = 10;
    g->fog_pal = fog_pal;
    g->outside = t->outside;
    g->haze = t->haze;
    g->fog_near = FOG_NEAR;
    g->fog_far = FOG_FAR;
}

/* ---- Sprites ----------------------------------------------------------------- */

/* Sprite posé au sol en (cx, by) : ancre de l'image sur ce point */
static void draw_sprite(int id, int flip, float cx, float by, float pix_scale, const uint16_t *pal,
                        uint16_t fog_col, uint32_t fog)
{
    const ksprite_t *s = &kart_sprites[id];
    int dw = (int)(s->w * pix_scale + 0.5f), dh = (int)(s->h * pix_scale + 0.5f);
    if (dw < 1 || dh < 1)
        return;
    float ax = flip ? (s->w - 1 - s->ax) : s->ax;
    int x = (int)(cx - ax * pix_scale + 0.5f), y = (int)(by - s->ay * pix_scale + 0.5f);
    gfx_sprite(kart_sprite_pixels + s->offset, s->w, s->h, x, y, dw, dh, flip, pal, fog_col, fog);
}

void kd_kart_sprite(int driver, int frame, int flip, int cx, int by, float scale, uint32_t fog)
{
    draw_sprite(SPR_KART + frame, flip, (float)cx, (float)by, scale, drv_pal[driver], 0, fog);
}

/* Liste d'affichage triée par profondeur (peintre : du plus loin au plus près) */
enum { DI_OBJ, DI_KART, DI_PART };

typedef struct {
    float z, x, y, scale;
    uint8_t kind;
    uint16_t idx;
} ditem_t;

#define MAX_ITEMS 420
static ditem_t items[MAX_ITEMS] CCM_BSS;

static int cmp_items(const void *a, const void *b)
{
    float za = ((const ditem_t *)a)->z, zb = ((const ditem_t *)b)->z;
    return za < zb ? 1 : (za > zb ? -1 : 0);
}

void kd_scene(const race_t *r, const m7_cam_t *cam)
{
    const ktrack_t *t = r->trk;
    m7_ground_t g;
    ground_desc(t, &g);

    m7_sky_t sky = {t->pano, KT_PANO_W, KT_PANO_H, kart_clouds, KT_CLOUD_W, KT_CLOUD_H,
                    t->pano_pal, sky_rows, r->time * 0.0015f};
    m7_draw_sky(cam, &sky);
    m7_draw_ground(cam, &g);

    int n = 0;
    m7_proj_t p;

    /* décor : seulement ce qui est dans le champ et avant la brume totale */
    for (int i = 0; i < t->nb_objs && n < MAX_ITEMS - KART_NB_DRIVERS - KART_NB_PARTS; i++)
    {
        const kobj_t *o = &t->objs[i];
        if (!m7_project(cam, o->x, o->y, 0, &p) || p.z > FOG_FAR)
            continue;
        const ksprite_t *s = &kart_sprites[SPR_OBJ + o->type];
        float half = s->w * (s->scale / 256.0f) * p.scale;
        if (p.x + half < 0 || p.x - half > GFX_W || p.y - s->h * (s->scale / 256.0f) * p.scale > GFX_H)
            continue;
        items[n++] = (ditem_t){p.z, p.x, p.y, p.scale, DI_OBJ, (uint16_t)i};
    }
    for (int i = 0; i < KART_NB_DRIVERS; i++)
    {
        const kart_t *k = &r->k[i];
        if (!m7_project(cam, k->x, k->y, 0, &p) || p.z > FOG_FAR)
            continue;
        items[n++] = (ditem_t){p.z, p.x, p.y, p.scale, DI_KART, (uint16_t)i};
        /* ombre au sol, plus petite pendant un saut */
        float sh = 1.0f - fminf(k->z / 30.0f, 0.5f);
        gfx_shadow((int)p.x, (int)(p.y - 0.5f * p.scale), (int)(7.5f * p.scale * sh), (int)(2.6f * p.scale * sh), 14);
    }
    for (int i = 0; i < KART_NB_PARTS; i++)
    {
        const kpart_t *q = &r->parts[i];
        if (q->life <= 0 || !m7_project(cam, q->x, q->y, q->z, &p))
            continue;
        if (p.x < -8 || p.x > GFX_W + 8 || p.y < -8 || p.y > GFX_H + 8)
            continue;
        items[n++] = (ditem_t){p.z - 2, p.x, p.y, p.scale, DI_PART, (uint16_t)i};
    }

    qsort(items, (size_t)n, sizeof items[0], cmp_items);

    for (int i = 0; i < n; i++)
    {
        const ditem_t *it = &items[i];
        uint32_t fog = m7_fog(&g, it->z);
        if (it->kind == DI_OBJ)
        {
            const kobj_t *o = &t->objs[it->idx];
            const ksprite_t *s = &kart_sprites[SPR_OBJ + o->type];
            draw_sprite(SPR_OBJ + o->type, o->flip, it->x, it->y, s->scale / 256.0f * it->scale, kart_sprite_pal, t->haze, fog);
        }
        else if (it->kind == DI_KART)
        {
            const kart_t *k = &r->k[it->idx];
            float va = atan2f(k->y - cam->y, k->x - cam->x);
            float rel = wrap_angle(k->heading - va);
            int frame = (int)(fabsf(rel) / (PI / 8) + 0.5f);
            if (frame > 8) frame = 8;
            int flip = rel < 0;
            int id = SPR_KART + frame;
            if (frame == 0 && fabsf(k->steer_vis) > 0.35f && !k->drift_dir)
            {
                id = SPR_KART_TURN;
                flip = k->steer_vis < 0;
            }
            float sc = kart_sprites[id].scale / 256.0f * it->scale;
            /* saut et petite secousse après un choc */
            float lift = k->z * it->scale;
            float jig = k->bump > 0 ? sinf(r->time * 70) * 2 : 0;
            draw_sprite(id, flip, it->x + jig, it->y - lift, sc, drv_pal[k->driver], t->haze, fog);
        }
        else
        {
            const kpart_t *q = &r->parts[it->idx];
            float life = q->life / q->life0;
            float rad = q->size * 0.25f * it->scale * (0.4f + 0.6f * life);
            gfx_disc((int)it->x, (int)it->y, (int)rad, fog ? gfx_blend(q->color, t->haze, 32 - fog) : q->color);
        }
    }
}

/* ---- Affichage tête haute ------------------------------------------------------ */

#define C_WHITE  0xFFFF
#define C_LIGHT  RGB565(200, 210, 230)
#define C_OUT    RGB565(20, 16, 40)

void kd_format_time(char *buf, uint32_t steps)
{
    uint32_t cs = steps * 100 / KART_HZ;   /* centièmes */
    snprintf(buf, 16, "%lu'%02lu\"%02lu", (unsigned long)(cs / 6000), (unsigned long)(cs / 100 % 60),
             (unsigned long)(cs % 100));
}

void kd_minimap(const ktrack_t *t, const race_t *r, int x0, int y0, int scale)
{
    static const uint16_t cols[4] = {0, RGB565(20, 20, 40), RGB565(230, 230, 240), RGB565(255, 220, 60)};
    for (int y = 0; y < KT_MINI_N; y++)
        for (int x = 0; x < KT_MINI_N; x++)
        {
            int i = y * KT_MINI_N + x;
            int v = (t->mini[i >> 2] >> ((i & 3) * 2)) & 3;
            if (!v)
                continue;
            for (int sy = 0; sy < scale; sy++)
                for (int sx = 0; sx < scale; sx++)
                {
                    int px = x0 + x * scale + sx, py = y0 + y * scale + sy;
                    if (px >= 0 && py >= 0 && px < GFX_W && py < GFX_H)
                        gfx_fb[py][px] = v == 1 ? gfx_blend(cols[1], gfx_fb[py][px], 20) : cols[v];
                }
        }
    if (!r)
        return;
    float k = KT_MINI_N * scale / (float)KT_SIZE;
    /* les autres d'abord, le joueur par-dessus */
    for (int pass = 0; pass < 2; pass++)
        for (int i = 0; i < KART_NB_DRIVERS; i++)
        {
            const kart_t *kt = &r->k[i];
            int me = i == r->player;
            if (me != pass)
                continue;
            int px = x0 + (int)(kt->x * k), py = y0 + (int)(kt->y * k);
            int rad = me ? 3 : 2;
            gfx_disc(px, py, rad + 1, C_OUT);
            gfx_disc(px, py, rad, me ? C_WHITE : kart_driver_ramps[kt->driver][0][10]);
        }
}

static const uint16_t rank_top[6] = {RGB565(255, 240, 120), RGB565(240, 244, 255), RGB565(255, 190, 120),
                                     RGB565(200, 220, 255), RGB565(200, 220, 255), RGB565(200, 220, 255)};
static const uint16_t rank_bot[6] = {RGB565(240, 150, 20), RGB565(140, 150, 180), RGB565(190, 100, 40),
                                     RGB565(90, 120, 200), RGB565(90, 120, 200), RGB565(90, 120, 200)};

void kd_hud(const race_t *r)
{
    char buf[24];
    if (r->player < 0)
        return;
    const kart_t *p = &r->k[r->player];

    /* tour */
    int lap = p->lap + 1;
    if (lap < 1) lap = 1;
    if (lap > KART_LAPS) lap = KART_LAPS;
    gfx_text(6, 5, "TOUR", 1, C_LIGHT, C_LIGHT, C_OUT);
    snprintf(buf, sizeof buf, "%d/%d", lap, KART_LAPS);
    gfx_text(6, 15, buf, 2, C_WHITE, RGB565(150, 200, 255), C_OUT);

    /* chrono */
    kd_format_time(buf, p->finish_steps ? p->finish_steps : r->race_steps);
    gfx_text_center(GFX_W / 2 - 6, 6, buf, 2, C_WHITE, RGB565(255, 220, 120), C_OUT);

    /* place : gros chiffre et suffixe */
    int rk = p->rank;
    snprintf(buf, sizeof buf, "%d", rk);
    const char *suf = rk == 1 ? "er" : "e";
    int w = gfx_text_width(buf, 5);
    int x = GFX_W - 6 - w - 3 - gfx_text_width(suf, 2);
    gfx_text(x, 4, buf, 5, rank_top[rk - 1], rank_bot[rk - 1], C_OUT);
    gfx_text(x + w + 3, 6, suf, 2, rank_top[rk - 1], rank_bot[rk - 1], C_OUT);

    /* mini-carte */
    kd_minimap(r->trk, r, 4, GFX_H - KT_MINI_N - 4, 1);

    /* jauge de dérapage : petite barre sous le kart */
    if (p->drift_dir)
    {
        int fill = (int)(p->drift_charge / 1.9f * 40);
        if (fill > 40) fill = 40;
        uint16_t c = p->drift_level == 2 ? RGB565(255, 150, 30) : (p->drift_level == 1 ? RGB565(80, 180, 255) : C_LIGHT);
        gfx_fill(GFX_W / 2 - 21, GFX_H - 14, 42, 6, C_OUT);
        gfx_fill(GFX_W / 2 - 20, GFX_H - 13, fill, 4, c);
    }

    /* compte à rebours */
    if (r->state == RS_COUNTDOWN)
    {
        static const uint16_t ct[3] = {RGB565(255, 120, 100), RGB565(255, 200, 90), RGB565(255, 250, 140)};
        static const uint16_t cb[3] = {RGB565(200, 20, 20), RGB565(230, 120, 10), RGB565(220, 190, 20)};
        int n = 3 - (int)(r->state_steps / KART_HZ);
        if (n >= 1 && n <= 3)
        {
            /* le chiffre grossit puis se pose */
            float f = (r->state_steps % KART_HZ) / (float)KART_HZ;
            int sc = f < 0.15f ? 10 - (int)(f / 0.15f * 3) : 7;
            snprintf(buf, sizeof buf, "%d", n);
            gfx_text_center(GFX_W / 2, 118 - sc * 4, buf, sc, ct[3 - n], cb[3 - n], C_OUT);
        }
    }
    else if (r->state == RS_INTRO)
    {
        int sc = gfx_text_width(r->trk->name, 3) <= GFX_W - 12 ? 3 : 2;
        gfx_text_center(GFX_W / 2, 70, r->trk->name, sc, C_WHITE, RGB565(255, 210, 120), C_OUT);
    }

    /* message (tour, arrivée...) */
    if (r->msg_t > 0)
    {
        int sc = 4;
        while (sc > 1 && gfx_text_width(r->msg, sc) > GFX_W - 12) sc--;
        gfx_text_center(GFX_W / 2, 96, r->msg, sc, C_WHITE, r->msg_col, C_OUT);
    }
    else if (r->wrong_t > 1.0f && ((int)(r->time * 4) & 1))
        gfx_text_center(GFX_W / 2, 100, "MAUVAIS SENS", 2, RGB565(255, 160, 140), RGB565(220, 30, 30), C_OUT);
}
