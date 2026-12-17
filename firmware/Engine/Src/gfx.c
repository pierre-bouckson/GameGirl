/* Rendu logiciel dans une image en SRAM interne, voir gfx.h */
#pragma GCC optimize("O3")

#include <string.h>
#include "gfx.h"
#include "font8x8.h"

uint16_t gfx_fb[GFX_H][GFX_W] __attribute__((aligned(4)));

void gfx_present(void)
{
    display_blit(&gfx_fb[0][0]);
    display_swap();
}

/* ---- Rectangles ---------------------------------------------------------- */

/* Rognage d'un rectangle à l'écran ; 0 s'il est entièrement dehors */
static int clip(int *x, int *y, int *w, int *h)
{
    if (*x < 0) { *w += *x; *x = 0; }
    if (*y < 0) { *h += *y; *y = 0; }
    if (*x + *w > GFX_W) *w = GFX_W - *x;
    if (*y + *h > GFX_H) *h = GFX_H - *y;
    return *w > 0 && *h > 0;
}

void gfx_clear(uint16_t color)
{
    gfx_fill(0, 0, GFX_W, GFX_H, color);
}

void gfx_fill(int x, int y, int w, int h, uint16_t color)
{
    if (!clip(&x, &y, &w, &h))
        return;
    for (int j = 0; j < h; j++)
    {
        uint16_t *p = &gfx_fb[y + j][x];
        for (int i = 0; i < w; i++)
            p[i] = color;
    }
}

void gfx_fill_blend(int x, int y, int w, int h, uint16_t color, uint32_t alpha)
{
    if (!clip(&x, &y, &w, &h))
        return;
    for (int j = 0; j < h; j++)
    {
        uint16_t *p = &gfx_fb[y + j][x];
        for (int i = 0; i < w; i++)
            p[i] = gfx_blend(color, p[i], alpha);
    }
}

void gfx_vgradient(int x, int y, int w, int h, uint16_t top, uint16_t bottom)
{
    for (int j = 0; j < h; j++)
        gfx_fill(x, y + j, w, 1, gfx_blend(bottom, top, h > 1 ? (uint32_t)(j * 32 / (h - 1)) : 0));
}

void gfx_frame(int x, int y, int w, int h, uint16_t color)
{
    gfx_fill(x, y, w, 1, color);
    gfx_fill(x, y + h - 1, w, 1, color);
    gfx_fill(x, y, 1, h, color);
    gfx_fill(x + w - 1, y, 1, h, color);
}

void gfx_shadow(int cx, int cy, int rx, int ry, uint32_t alpha)
{
    if (rx < 1 || ry < 1)
        return;
    for (int j = -ry; j <= ry; j++)
    {
        int y = cy + j;
        if (y < 0 || y >= GFX_H)
            continue;
        /* demi-largeur de l'ellipse sur cette ligne */
        int span = (int)(rx * __builtin_sqrtf(1.0f - (float)(j * j) / (float)(ry * ry)));
        int x0 = cx - span, x1 = cx + span;
        if (x0 < 0) x0 = 0;
        if (x1 >= GFX_W) x1 = GFX_W - 1;
        uint16_t *p = gfx_fb[y];
        for (int x = x0; x <= x1; x++)
            p[x] = gfx_blend(0, p[x], alpha);
    }
}

void gfx_disc(int cx, int cy, int r, uint16_t color)
{
    if (r <= 0)
    {
        if (cx >= 0 && cy >= 0 && cx < GFX_W && cy < GFX_H)
            gfx_fb[cy][cx] = color;
        return;
    }
    for (int j = -r; j <= r; j++)
    {
        int y = cy + j;
        if (y < 0 || y >= GFX_H)
            continue;
        int span = (int)__builtin_sqrtf((float)(r * r - j * j) + 0.5f);
        gfx_fill(cx - span, y, 2 * span + 1, 1, color);
    }
}

/* ---- Sprites ------------------------------------------------------------- */

void gfx_sprite(const uint8_t *pix, int w, int h, int x, int y, int dw, int dh,
                int flip, const uint16_t *pal, uint16_t fog_color, uint32_t fog)
{
    if (dw <= 0 || dh <= 0)
        return;
    int x0 = x, y0 = y, x1 = x + dw, y1 = y + dh;
    if (x0 < 0) x0 = 0;
    if (y0 < 0) y0 = 0;
    if (x1 > GFX_W) x1 = GFX_W;
    if (y1 > GFX_H) y1 = GFX_H;
    if (x0 >= x1 || y0 >= y1)
        return;

    /* pas de lecture dans l'image source, en 16.16 */
    uint32_t su = ((uint32_t)w << 16) / (uint32_t)dw;
    uint32_t sv = ((uint32_t)h << 16) / (uint32_t)dh;
    uint32_t u0 = (uint32_t)(x0 - x) * su + (su >> 1);
    uint32_t v = (uint32_t)(y0 - y) * sv + (sv >> 1);
    uint32_t keep = 32 - fog;

    for (int j = y0; j < y1; j++, v += sv)
    {
        const uint8_t *row = pix + (v >> 16) * w;
        uint16_t *dst = gfx_fb[j];
        uint32_t u = u0;
        if (!flip)
        {
            if (fog == 0)
            {
                for (int i = x0; i < x1; i++, u += su)
                {
                    uint8_t c = row[u >> 16];
                    if (c)
                        dst[i] = pal[c];
                }
            }
            else
            {
                for (int i = x0; i < x1; i++, u += su)
                {
                    uint8_t c = row[u >> 16];
                    if (c)
                        dst[i] = gfx_blend(pal[c], fog_color, keep);
                }
            }
        }
        else
        {
            const uint8_t *rrow = row + w - 1;
            for (int i = x0; i < x1; i++, u += su)
            {
                uint8_t c = rrow[-(int)(u >> 16)];
                if (c)
                    dst[i] = fog ? gfx_blend(pal[c], fog_color, keep) : pal[c];
            }
        }
    }
}

/* ---- Texte --------------------------------------------------------------- */

/* Glyphe lissé : 8 x 8 agrandi en 16 x 16 puis 32 x 32 par scale2x (EPX), qui
 * arrondit les diagonales au lieu de faire de gros escaliers */
#define BIG 32

static void glyph_mask(char c, uint8_t out[BIG][BIG], int level)
{
    uint8_t a[BIG][BIG], b[BIG][BIG];
    if ((uint8_t)c < FONT_FIRST_CHAR || (uint8_t)c > FONT_LAST_CHAR)
        c = '?';
    const uint8_t *g = font8x8[(uint8_t)c - FONT_FIRST_CHAR];
    int n = 8;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            a[y][x] = (g[y] >> x) & 1;

    for (int l = 0; l < level; l++)
    {
        for (int y = 0; y < n; y++)
            for (int x = 0; x < n; x++)
            {
                uint8_t P = a[y][x];
                uint8_t A = y > 0 ? a[y - 1][x] : 0;
                uint8_t B = x < n - 1 ? a[y][x + 1] : 0;
                uint8_t C = x > 0 ? a[y][x - 1] : 0;
                uint8_t D = y < n - 1 ? a[y + 1][x] : 0;
                b[2 * y][2 * x]         = (C == A && C != D && A != B) ? A : P;
                b[2 * y][2 * x + 1]     = (A == B && A != C && B != D) ? B : P;
                b[2 * y + 1][2 * x]     = (D == C && D != B && C != A) ? C : P;
                b[2 * y + 1][2 * x + 1] = (B == D && B != A && D != C) ? D : P;
            }
        n *= 2;
        memcpy(a, b, sizeof a);
    }
    memcpy(out, a, sizeof a);
}

/* Colonnes occupées par un glyphe (espacement proportionnel) */
static void glyph_span(char c, int *first, int *width)
{
    if ((uint8_t)c < FONT_FIRST_CHAR || (uint8_t)c > FONT_LAST_CHAR)
        c = '?';
    const uint8_t *g = font8x8[(uint8_t)c - FONT_FIRST_CHAR];
    uint8_t cols = 0;
    for (int y = 0; y < 8; y++)
        cols |= g[y];
    if (!cols)
    {
        *first = 0;
        *width = 4;   /* espace */
        return;
    }
    int f = 0, l = 7;
    while (!(cols & (1 << f))) f++;
    while (!(cols & (1 << l))) l--;
    *first = f;
    *width = l - f + 1;
}

int gfx_text_width(const char *s, int scale)
{
    int w = 0;
    for (; *s; s++)
    {
        int f, cw;
        glyph_span(*s, &f, &cw);
        w += (cw + 1) * scale;
    }
    return w > 0 ? w - scale : 0;
}

/* Dessine le masque d'un glyphe à l'échelle donnée, décalé de (ox, oy) */
static void draw_mask(const uint8_t m[BIG][BIG], int n, int x, int y, int first, int cw, int scale,
                      int ox, int oy, int mode, uint16_t top, uint16_t bottom, uint16_t flat)
{
    int H = 8 * scale;
    int sub = n / 8;   /* sous-pixels du masque par pixel de police */
    for (int py = 0; py < H; py++)
    {
        int sy = py * n / H;
        int yy = y + py + oy;
        if (yy < 0 || yy >= GFX_H)
            continue;
        uint16_t col = mode ? flat : gfx_blend(bottom, top, (uint32_t)(py * 32 / (H - 1 > 0 ? H - 1 : 1)));
        for (int px = 0; px < cw * scale; px++)
        {
            int sx = first * sub + px * n / (8 * scale);
            if (!m[sy][sx])
                continue;
            int xx = x + px + ox;
            if (xx >= 0 && xx < GFX_W)
                gfx_fb[yy][xx] = col;
        }
    }
}

int gfx_text(int x, int y, const char *s, int scale, uint16_t top, uint16_t bottom, uint32_t outline)
{
    uint8_t m[BIG][BIG];
    int level = scale >= 4 ? 2 : (scale >= 2 ? 1 : 0);
    int n = 8 << level;
    int o = scale >= 3 ? 2 : 1;   /* épaisseur du contour */
    int x_start = x;

    for (; *s; s++)
    {
        int first, cw;
        glyph_span(*s, &first, &cw);
        if (*s != ' ')
        {
            glyph_mask(*s, m, level);
            if (outline != GFX_NONE)
            {
                /* ombre portée puis contour dans les 8 directions */
                draw_mask(m, n, x, y, first, cw, scale, o, o + 1, 1, 0, 0, gfx_blend((uint16_t)outline, 0, 16));
                for (int dy = -o; dy <= o; dy += o)
                    for (int dx = -o; dx <= o; dx += o)
                        if (dx || dy)
                            draw_mask(m, n, x, y, first, cw, scale, dx, dy, 1, 0, 0, (uint16_t)outline);
            }
            draw_mask(m, n, x, y, first, cw, scale, 0, 0, 0, top, bottom, 0);
        }
        x += (cw + 1) * scale;
    }
    return x - x_start;
}

void gfx_text_center(int cx, int y, const char *s, int scale, uint16_t top, uint16_t bottom, uint32_t outline)
{
    gfx_text(cx - gfx_text_width(s, scale) / 2, y, s, scale, top, bottom, outline);
}
