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
    RGB565(92, 170, 250), RGB565(16, 10, 30), RGB565(110, 64, 150), RGB565(8, 10, 36)};
static const uint16_t sky_bottom[TH_NB] = {
    RGB565(206, 238, 255), RGB565(52, 34, 78), RGB565(255, 182, 110), RGB565(44, 42, 104)};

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

static void draw_tiles(const game_t *g)
{
    int cam = (int)floorf(g->cam_x);
    int c0 = cam / FL_TILE, c1 = (cam + FL_VIEW_W) / FL_TILE;
    int qframe = (g->steps / 10) % 4;
    static const uint8_t qimg[4] = {TI_Q0, TI_Q1, TI_Q2, TI_Q1};
    int lava = (g->steps / 20) & 1;

    for (int r = 0; r < FL_MAP_H; r++)
    {
        int y = FL_HUD_H + r * FL_TILE;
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
                case T_QLIFE:    img = qimg[qframe]; break;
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
    int y = (int)floorf(e->y) + e->h - a->h + FL_HUD_H;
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
            ent_sprite(e, &fa_slime[e->state == ES_SQUASHED ? 2 : f2], cam, flip);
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
        case E_FIREBALL:
            ent_sprite(e, &fa_fireball[(g->steps / 4) & 1], cam, ((g->steps / 8) & 1) ? 3 : 0);
            break;
        case E_PLAT_H:
        case E_PLAT_V:
            for (int i = 0; i < 3; i++)
                fa_draw(&fa_plat, (int)floorf(e->x) + i * 16 - cam, (int)floorf(e->y) + FL_HUD_H, 0);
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
    const art_t *set = form == FORM_SMALL ? fa_player_small : fa_player_big;

    if (g->state == GS_DYING)
        return &fa_player_small[PF_DEAD];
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
    if (g->state == GS_DYING)
    {
        flip |= 2;
        form = FORM_SMALL;
    }
    fa_set_player_colors(form == FORM_SMALL && p->form == FORM_FIRE ? FORM_FIRE : form);
    int x = (int)floorf(p->x) + p->w / 2 - 8 - cam;
    int y = (int)floorf(p->y) + p->h - a->h + FL_HUD_H;
    if (p->crouch)
        y = (int)floorf(p->y) + p->h - a->h + FL_HUD_H;
    fa_draw(a, x, y, flip);
    fa_set_player_colors(FORM_SMALL);
}

void fd_player_sprite(int x, int y, int form, int dir, int frame, int scale)
{
    const art_t *a = form == FORM_SMALL ? &fa_player_small[frame] : &fa_player_big[frame];
    fa_set_player_colors(form);
    if (scale <= 1)
        fa_draw(a, x - a->w / 2, y - a->h, dir < 0);
    else
        draw_scaled(a, x - a->w * scale / 2, y - a->h * scale, dir < 0, scale);
    fa_set_player_colors(FORM_SMALL);
}

/* ---- Particules ----------------------------------------------------------------------- */

static void draw_parts(const game_t *g, int cam)
{
    for (int i = 0; i < FL_NB_PART; i++)
    {
        const part_t *q = &g->parts[i];
        int x = (int)q->x - cam, y = (int)q->y + FL_HUD_H;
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

void fd_scene(const game_t *g)
{
    int cam = (int)floorf(g->cam_x);
    fd_background(g->theme, g->cam_x, g->steps);

    /* les bonus qui sortent d'un bloc passent derrière lui */
    for (int i = 0; i < g->nb_ent; i++)
        if (g->e[i].type != E_NONE && g->e[i].state == ES_EMERGE)
            draw_ent(g, &g->e[i], cam);
    draw_tiles(g);
    for (int i = 0; i < g->nb_ent; i++)
    {
        const ent_t *e = &g->e[i];
        if (e->type == E_NONE || e->state == ES_EMERGE)
            continue;
        if (e->x + e->w < cam - 16 || e->x > cam + FL_VIEW_W + 16)
            continue;
        draw_ent(g, e, cam);
    }
    draw_player(g, cam);
    draw_parts(g, cam);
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
    snprintf(buf, sizeof buf, "%02d", g->gems);
    gfx_text(104, 3, "GEMMES", 1, C_DIM, C_DIM, GFX_NONE);
    gfx_text(118, 14, buf, 2, C_WHITE, RGB565(130, 236, 255), C_OUT);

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

void fd_title(uint32_t ms, uint32_t best, int easy)
{
    char buf[24];
    float cam = ms * 0.06f;
    fd_background(TH_MEADOW, cam, ms * 60 / 1000);
    ground_strip(TH_MEADOW, cam);

    gfx_fill_blend(0, 34, GFX_W, 104, C_PANEL, 12);
    gfx_text_center(GFX_W / 2, 44, "FILOU", 6, C_FOX_T, C_FOX_B, C_OUT);
    gfx_text_center(GFX_W / 2, 104, "LE RENARD", 2, C_WHITE, RGB565(150, 220, 255), C_OUT);

    /* Filou court sur place */
    static const uint8_t cycle[4] = {PF_RUN1, PF_RUN2, PF_RUN3, PF_RUN2};
    int frame = cycle[(ms / 90) & 3];
    fd_player_sprite(GFX_W / 2, GFX_H - 3 * FL_TILE, FORM_BIG, 1, frame, 3);

    if ((ms / 500) & 1)
        gfx_text_center(GFX_W / 2, 160, "APPUIE SUR A", 2, C_WHITE, C_ACCENT, C_OUT);
    if (easy)
        gfx_text_center(GFX_W / 2, 186, "FACILE", 2, C_EASY, C_EASY, C_OUT);
    else
    {
        snprintf(buf, sizeof buf, "RECORD %06lu", (unsigned long)(best == 0xFFFFFFFFUL ? 0 : best));
        gfx_text_center(GFX_W / 2, 188, buf, 1, C_WHITE, C_LIGHT, C_OUT);
    }
}

void fd_level_select(int level, int unlocked, int easy, uint32_t ms)
{
    char buf[24];
    const level_t *lv = &fl_levels[level];
    fd_background(lv->theme, ms * 0.04f, ms * 60 / 1000);
    ground_strip(lv->theme, ms * 0.04f);

    gfx_fill_blend(16, 60, GFX_W - 32, 150, C_PANEL, 22);
    gfx_frame(16, 60, GFX_W - 32, 150, RGB565(100, 90, 170));
    gfx_text_center(GFX_W / 2, 72, "NIVEAU", 1, C_DIM, C_DIM, GFX_NONE);
    snprintf(buf, sizeof buf, "%d", level + 1);
    gfx_text_center(GFX_W / 2, 86, buf, 5, C_FOX_T, C_FOX_B, C_OUT);
    gfx_text_center(GFX_W / 2, 136, lv->name, 2, C_WHITE, C_ACCENT, C_OUT);

    /* pastilles des niveaux : pleins = débloqués */
    int x0 = GFX_W / 2 - FL_NB_LEVELS * 14 / 2;
    for (int i = 0; i < FL_NB_LEVELS; i++)
    {
        uint16_t c = i == level ? C_ACCENT : (i <= unlocked ? C_LIGHT : RGB565(60, 56, 90));
        gfx_disc(x0 + i * 14 + 7, 170, i == level ? 5 : 4, c);
    }
    uint16_t ac = ((ms / 300) & 1) ? C_ACCENT : C_WHITE;
    if (level > 0)
        gfx_text(26, 96, "<", 3, ac, C_ACCENT, C_OUT);
    if (level < unlocked)
        gfx_text(GFX_W - 26 - gfx_text_width(">", 3), 96, ">", 3, ac, C_ACCENT, C_OUT);
    if (easy)
        gfx_text_center(GFX_W / 2, 188, "FACILE", 1, C_EASY, C_EASY, C_OUT);
    gfx_text_center(GFX_W / 2, 222, "A : JOUER   B : RETOUR", 1, C_WHITE, C_LIGHT, C_OUT);
}

void fd_level_intro(const game_t *g)
{
    char buf[24];
    gfx_clear(RGB565(10, 8, 24));
    snprintf(buf, sizeof buf, "NIVEAU %d", g->level + 1);
    gfx_text_center(GFX_W / 2, 100, buf, 3, C_FOX_T, C_FOX_B, C_OUT);
    gfx_text_center(GFX_W / 2, 136, fl_levels[g->level].name, 2, C_WHITE, C_ACCENT, C_OUT);
    fa_set_theme(g->theme);
    fd_player_sprite(GFX_W / 2 - 24, 214, g->p.form == FORM_SMALL && g->easy ? FORM_BIG : g->p.form, 1, PF_STAND, 2);
    snprintf(buf, sizeof buf, "x %d", g->lives);
    gfx_text(GFX_W / 2 + 4, 190, buf, 2, C_WHITE, RGB565(255, 150, 190), C_OUT);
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

void fd_ending(uint32_t score, uint32_t best, int record, int easy, uint32_t ms)
{
    float cam = ms * 0.03f;
    fd_background(TH_NIGHT, cam, ms * 60 / 1000);
    gfx_fill_blend(0, 50, GFX_W, 170, C_PANEL, 16);
    final_screen("BRAVO !", C_FOX_T, C_FOX_B, score, best, record, easy, ms);
    gfx_text_center(GFX_W / 2, 112, "TOUS LES NIVEAUX FINIS", 1, C_WHITE, C_LIGHT, C_OUT);
    /* gemmes qui tombent */
    for (int i = 0; i < 10; i++)
    {
        int x = (int)((i * 53 + 17) % GFX_W);
        int y = (int)((ms / 12 + i * 41) % (GFX_H + 20)) - 20;
        fa_draw(&fa_gem[(ms / 120 + i) % 4], x, y, 0);
    }
    fd_player_sprite(GFX_W / 2, 300, FORM_FIRE, 1, ((ms / 400) & 1) ? PF_JUMP : PF_STAND, 2);
}
