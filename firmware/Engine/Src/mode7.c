/* Sol en perspective et ciel panoramique, voir mode7.h */
#pragma GCC optimize("O3")

#include <math.h>
#include "mode7.h"
#include "gfx.h"

#define TWO_PI 6.28318530718f
#define CX     (GFX_W * 0.5f - 0.5f)   /* centre optique */
#define NEAR_Z 4.0f

void m7_fog_palettes(const uint16_t *pal, uint16_t haze, uint16_t *out)
{
    for (int l = 0; l < M7_FOG_LEVELS; l++)
    {
        /* brume progressive, jamais tout à fait opaque : le relief reste lisible */
        uint32_t keep = 32 - (uint32_t)(l * 28 / (M7_FOG_LEVELS - 1));
        for (int i = 0; i < 256; i++)
            out[l * 256 + i] = gfx_blend(pal[i], haze, keep);
    }
}

void m7_sky_rows(uint16_t top, uint16_t mid, uint16_t low, int n, uint16_t *out)
{
    int m = n * 55 / 100;
    for (int y = 0; y < n; y++)
    {
        if (y < m)
            out[y] = gfx_blend(mid, top, (uint32_t)(y * 32 / (m > 1 ? m : 1)));
        else
            out[y] = gfx_blend(low, mid, (uint32_t)((y - m) * 32 / (n - m > 1 ? n - m - 1 : 1)));
    }
}

/* ---- Ciel ------------------------------------------------------------------ */

/* Angle de chaque colonne de l'écran par rapport à l'axe de la caméra, en
 * tours sur 32 bits (projection cylindrique exacte du panorama) */
static uint32_t col_turn[GFX_W] CCM_BSS;
static float col_focal = 0;

static void update_columns(float focal)
{
    if (focal == col_focal)
        return;
    col_focal = focal;
    for (int x = 0; x < GFX_W; x++)
    {
        float a = atanf((x - CX) / focal) / TWO_PI;   /* -0.5..0.5 */
        col_turn[x] = (uint32_t)(int32_t)(a * 4294967296.0f);
    }
}

static uint32_t turns(float angle)
{
    float t = angle / TWO_PI;
    t -= floorf(t);
    return (uint32_t)(t * 4294967296.0);
}

static int log2u(uint32_t v)
{
    int n = 0;
    while ((1u << n) < v) n++;
    return n;
}

void m7_draw_sky(const m7_cam_t *c, const m7_sky_t *s)
{
    update_columns(c->focal);
    int hz = c->horizon;
    for (int y = 0; y < hz && y < GFX_H; y++)
    {
        uint16_t col = s->rows[y];
        uint16_t *p = gfx_fb[y];
        for (int x = 0; x < GFX_W; x++)
            p[x] = col;
    }

    uint32_t base = turns(c->angle);

    /* nuages, en partie derrière les montagnes */
    if (s->clouds)
    {
        int sh = 32 - log2u(s->cloud_w);
        uint32_t cb = base + turns(s->cloud_drift * TWO_PI);
        int y0 = hz - s->pano_h - s->cloud_h + 18;
        for (int j = 0; j < s->cloud_h; j++)
        {
            int y = y0 + j;
            if (y < 0 || y >= hz)
                continue;
            const uint8_t *row = s->clouds + j * s->cloud_w;
            uint16_t *p = gfx_fb[y];
            for (int x = 0; x < GFX_W; x++)
            {
                uint8_t i = row[(cb + col_turn[x]) >> sh];
                if (i)
                    p[x] = s->pal[i];
            }
        }
    }

    /* panorama de montagnes posé sur l'horizon */
    int sh = 32 - log2u(s->pano_w);
    int y0 = hz - s->pano_h;
    for (int j = 0; j < s->pano_h; j++)
    {
        int y = y0 + j;
        if (y < 0 || y >= GFX_H)
            continue;
        const uint8_t *row = s->pano + j * s->pano_w;
        uint16_t *p = gfx_fb[y];
        for (int x = 0; x < GFX_W; x++)
        {
            uint8_t i = row[(base + col_turn[x]) >> sh];
            if (i)
                p[x] = s->pal[i];
        }
    }
}

/* ---- Sol ------------------------------------------------------------------- */

/* Une ligne : u, v en 16.16 texels au bord gauche, pas du, dv par pixel */
static void ground_row(uint16_t *dst, int32_t u, int32_t v, int32_t du, int32_t dv,
                       const uint16_t *map, const uint8_t *tiles, uint32_t size, uint32_t mshift,
                       const uint16_t *pal, uint16_t out)
{
    for (int x = 0; x < GFX_W; x++)
    {
        uint32_t tu = (uint32_t)(u >> 16), tv = (uint32_t)(v >> 16);
        if ((tu | tv) < size)
        {
            uint32_t t = map[((tv >> 3) << mshift) | (tu >> 3)];
            dst[x] = pal[tiles[(t << 6) | ((tv & 7) << 3) | (tu & 7)]];
        }
        else
            dst[x] = out;
        u += du;
        v += dv;
    }
}

void m7_draw_ground(const m7_cam_t *c, const m7_ground_t *g)
{
    float fx = cosf(c->angle), fy = sinf(c->angle);
    float rx = -fy, ry = fx;   /* droite de la caméra */
    uint32_t size0 = 1u << g->log2_size;
    float fog_span = (M7_FOG_LEVELS - 1) / (g->fog_far - g->fog_near);

    for (int y = c->horizon; y < GFX_H; y++)
    {
        uint16_t *dst = gfx_fb[y];
        float dy = y - c->horizon + 0.5f;
        float z = c->height * c->focal / dy;

        if (z >= g->fog_far)
        {
            for (int x = 0; x < GFX_W; x++)
                dst[x] = g->haze;
            continue;
        }

        float step = z / c->focal;   /* texels par pixel */
        float wx = c->x + fx * z - rx * step * CX;
        float wy = c->y + fy * z - ry * step * CX;

        int level = (int)((z - g->fog_near) * fog_span);
        if (level < 0) level = 0;
        if (level >= M7_FOG_LEVELS) level = M7_FOG_LEVELS - 1;
        const uint16_t *pal = g->fog_pal + level * 256;
        uint16_t out = pal[g->outside];

        if (step < 1.3f)
            ground_row(dst, (int32_t)(wx * 65536.0f), (int32_t)(wy * 65536.0f),
                       (int32_t)(rx * step * 65536.0f), (int32_t)(ry * step * 65536.0f),
                       g->map0, g->tiles0, size0, g->log2_size - 3, pal, out);
        else
            ground_row(dst, (int32_t)(wx * 32768.0f), (int32_t)(wy * 32768.0f),
                       (int32_t)(rx * step * 32768.0f), (int32_t)(ry * step * 32768.0f),
                       g->map1, g->tiles1, size0 >> 1, g->log2_size - 4, pal, out);
    }
}

/* ---- Projection ------------------------------------------------------------- */

int m7_project(const m7_cam_t *c, float wx, float wy, float wz, m7_proj_t *p)
{
    /* appelée pour chaque objet du décor : cos et sin gardés d'un appel à l'autre */
    static float last = 1e9f, fx = 1, fy = 0;
    if (c->angle != last)
    {
        last = c->angle;
        fx = cosf(last);
        fy = sinf(last);
    }
    float dx = wx - c->x, dy = wy - c->y;
    float z = dx * fx + dy * fy;
    if (z < NEAR_Z)
        return 0;
    float xr = -dx * fy + dy * fx;
    float k = c->focal / z;
    p->x = CX + xr * k;
    p->y = c->horizon + (c->height - wz) * k;
    p->z = z;
    p->scale = k;
    return 1;
}

uint32_t m7_fog(const m7_ground_t *g, float z)
{
    if (z <= g->fog_near)
        return 0;
    float f = (z - g->fog_near) / (g->fog_far - g->fog_near) * 28.0f;
    return f > 28.0f ? 28 : (uint32_t)f;
}
