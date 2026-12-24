/* Dessin du casse-brique : aplats de couleur sur fond sombre, sans image */
#pragma GCC optimize("O3")

#include <stdio.h>
#include "bq_game.h"
#include "easy.h"
#include "gfx.h"

#define C_BG      RGB565(16, 16, 28)
#define C_BAND    RGB565(0, 0, 0)
#define C_LINE    RGB565(60, 70, 120)
#define C_DIM     RGB565(150, 150, 170)
#define C_PAD     RGB565(80, 200, 255)
#define C_ACCENT  RGB565(255, 110, 180)   /* couleur du jeu dans le menu */
#define C_RED     RGB565(230, 60, 60)
#define C_YELLOW  RGB565(255, 215, 60)
#define C_METAL   RGB565(110, 110, 130)

typedef struct { char letter; const char *name; uint16_t color; } bonus_info_t;

static const bonus_info_t bonus[BQ_NB_BONUS] = {
    [BQ_BONUS_WIDE]   = {'G', "GRANDE",   RGB565(80, 200, 255)},
    [BQ_BONUS_MULTI]  = {'M', "MULTI",    RGB565(255, 215, 60)},
    [BQ_BONUS_LASER]  = {'L', "LASER",    RGB565(255, 110, 180)},
    [BQ_BONUS_FIRE]   = {'F', "FEU",      RGB565(255, 140, 40)},
    [BQ_BONUS_GLUE]   = {'C', "COLLE",    RGB565(80, 220, 100)},
    [BQ_BONUS_SLOW]   = {'R', "RALENTI",  RGB565(150, 160, 255)},
    [BQ_BONUS_SHIELD] = {'B', "BOUCLIER", RGB565(60, 220, 200)},
    [BQ_BONUS_LIFE]   = {'+', "VIE",      RGB565(255, 255, 255)},
    [BQ_BONUS_SMALL]  = {'-', "PETITE",   RGB565(230, 60, 60)},
};

static void text(int x, int y, const char *s, uint16_t color)
{
    gfx_text(x, y, s, 1, color, color, GFX_NONE);
}

static void center(int y, const char *s, int scale, uint16_t color)
{
    gfx_text_center(BQ_W / 2, y, s, scale, color, color, GFX_NONE);
}

/* Petit rond (gfx_disc fait des pointes à ces tailles) */
static void dot(int cx, int cy, int r, uint16_t color)
{
    int k = r / 2;
    gfx_fill(cx - r, cy - k, 2 * r + 1, 2 * k + 1, color);
    gfx_fill(cx - k, cy - r, 2 * k + 1, 2 * r + 1, color);
    gfx_fill(cx - r + 1, cy - r + 1, 2 * r - 1, 2 * r - 1, color);
}

/* ---- Briques ---------------------------------------------------------------- */

static uint16_t brick_color(char k)
{
    switch (k)
    {
        case 'r': return RGB565(230, 60, 60);
        case 'o': return RGB565(255, 140, 50);
        case 'y': return RGB565(255, 215, 60);
        case 'g': return RGB565(80, 210, 100);
        case 'c': return RGB565(60, 210, 230);
        case 'b': return RGB565(70, 120, 240);
        case 'p': return RGB565(180, 110, 250);
        case '2': return RGB565(170, 175, 200);
        case '3': return RGB565(125, 130, 165);
        case '#': return C_METAL;
        case '*': return RGB565(200, 40, 40);
        case '?': return RGB565(255, 110, 180);
        default:  return RGB565(240, 240, 245);
    }
}

static void draw_brick(char k, int x, int y, bool lit, int t)
{
    const int w = BQ_BW - 2, h = BQ_BH - 2;
    x++;
    y++;
    if (lit)
    {
        gfx_fill(x, y, w, h, COLOR_WHITE);
        return;
    }
    if (k == 'i')
    {
        gfx_frame(x, y, w, h, RGB565(48, 50, 74));
        return;
    }
    if (k == 'P')
    {
        gfx_frame(x, y, w, h, C_ACCENT);
        int d = 2 + (t / 8) % 3;
        gfx_frame(x + d, y + d, w - 2 * d, h - 2 * d, RGB565(150, 160, 255));
        return;
    }

    uint16_t color = brick_color(k);
    gfx_fill(x, y, w, h, color);
    gfx_fill(x, y + h - 2, w, 2, gfx_blend(color, 0, 21));
    int cx = x + w / 2, cy = y + h / 2;
    switch (k)
    {
        case '3':   /* un point par coup en plus */
            gfx_fill(cx - 5, cy - 2, 3, 3, COLOR_BLACK);
            gfx_fill(cx + 2, cy - 2, 3, 3, COLOR_BLACK);
            break;
        case '2':
            gfx_fill(cx - 1, cy - 2, 3, 3, COLOR_BLACK);
            break;
        case '#':
            gfx_frame(x, y, w, h, RGB565(190, 190, 210));
            gfx_fill(x + 3, y + 3, 2, 2, COLOR_BLACK);
            gfx_fill(x + w - 5, y + 3, 2, 2, COLOR_BLACK);
            break;
        case '*':
            dot(cx, cy, 3, (t / 15) % 2 ? C_YELLOW : RGB565(255, 140, 40));
            break;
        case '?':
            text(cx - 3, y + 1, "?", COLOR_WHITE);
            break;
    }
}

static void draw_bricks(const bq_game_t *g)
{
    for (int r = 0; r < BQ_ROWS; r++)
        for (int c = 0; c < BQ_COLS; c++)
        {
            char k = g->grid[r][c];
            if (k == '.')
                continue;
            int x = (int)bq_brick_x(g, r, c), y = (int)g->grid_y + r * BQ_BH;
            draw_brick(k, x, y, g->fuse[r][c] > 0, g->state_t);
            if (x > BQ_W - BQ_BW)   /* repasse de l'autre côté */
                draw_brick(k, x - BQ_W, y, g->fuse[r][c] > 0, g->state_t);
        }

    for (int i = 0; i < BQ_POPS; i++)
    {
        const bq_pop_t *p = &g->pops[i];
        if (p->t == 0)
            continue;
        int w, h;
        uint16_t color = brick_color(p->kind);
        if (p->kind == '*')   /* explosion : carré qui grandit */
        {
            w = h = 20 + (12 - p->t) * 4;
            color = p->t > 8 ? COLOR_WHITE : RGB565(255, 160, 50);
        }
        else
        {
            w = BQ_BW * p->t / 12;
            h = BQ_BH * p->t / 12;
        }
        gfx_fill_blend(p->x + BQ_BW / 2 - w / 2, p->y + BQ_BH / 2 - h / 2, w, h, color,
                       (uint32_t)p->t * 2);
    }
}

/* ---- Boss -------------------------------------------------------------------- */

/* 16 x 10 blocs de 4 px, moitié gauche seulement (symétrique).
 * X = corps, O = oeil, '.' = vide */
static const char *const boss_art[4][10] = {
    {"..X.....", "...X...X", "..XXXXXX", ".XXXXXXX", "XXXOOXXX",
     "XXXOOXXX", "XXXXXXXX", "X.XXXXXX", "X.X.....", "...XX..."},
    {"XX......", "XXX..XXX", ".XX.XXXX", "..XXXXXX", ".XXXOXXX",
     "XXXXXXXX", "X.XXXXXX", "X.XX.XXX", "..X..X..", ".X..X..."},
    {"X......X", "XX...XXX", "XXXXXXXX", ".XXXXXXX", ".XOOXXXX",
     ".XXOOXXX", ".XXXXXXX", "..XXX.X.", "..XXXXXX", "...XXXXX"},
    {"...X...X", "..XXXXXX", ".XXXXXXX", "XXXXXXOO", "XXOOXXOO",
     "XXOOXXXX", "XXXXXXXX", "XX.XX.XX", "X..X..X.", "X..X..X."},
};

static void draw_boss(const bq_game_t *g)
{
    static const uint16_t colors[4] = {
        RGB565(80, 220, 100), RGB565(255, 140, 50), RGB565(230, 60, 60), RGB565(180, 110, 250)};
    if (g->boss_hp <= 0)
        return;
    int k = g->def->boss - 1, x0 = (int)g->boss_x, y0 = (int)g->boss_y;
    uint16_t body = g->boss_flash > 0 ? COLOR_WHITE : colors[k];
    for (int r = 0; r < 10; r++)
        for (int c = 0; c < 16; c++)
        {
            char p = boss_art[k][r][c < 8 ? c : 15 - c];
            if (p != '.')
                gfx_fill(x0 + c * 4, y0 + r * 4, 4, 4, p == 'O' ? COLOR_BLACK : body);
        }
    /* vie du boss, au ras du plafond */
    gfx_fill(20, BQ_TOP + 3, 200, 4, RGB565(48, 50, 74));
    gfx_fill(20, BQ_TOP + 3, 200 * g->boss_hp / g->boss_max, 4, colors[k]);
}

/* ---- Reste du terrain ---------------------------------------------------------- */

static void draw_capsule(int kind, int cx, int cy)
{
    char s[2] = {bonus[kind].letter, 0};
    gfx_fill(cx - 9, cy - 5, 18, 11, bonus[kind].color);
    gfx_fill(cx - 10, cy - 4, 20, 9, bonus[kind].color);
    text(cx - gfx_text_width(s, 1) / 2, cy - 3, s, COLOR_BLACK);
}

static void draw_pad(const bq_game_t *g)
{
    int w = (int)g->pad_w, x = (int)(g->pad_x - g->pad_w / 2);
    uint16_t color = C_PAD;
    if (g->timer[BQ_BONUS_GLUE] > 0)
        color = bonus[BQ_BONUS_GLUE].color;
    if (g->timer[BQ_BONUS_LASER] > 0)
        color = bonus[BQ_BONUS_LASER].color;
    if (g->stun > 0 && (g->stun / 5) % 2 == 0)
        color = C_RED;
    gfx_fill(x + 1, BQ_PAD_Y, w - 2, BQ_PAD_H, color);
    gfx_fill(x, BQ_PAD_Y + 1, w, BQ_PAD_H - 2, color);
    if (g->timer[BQ_BONUS_LASER] > 0)
    {
        gfx_fill(x + 1, BQ_PAD_Y - 4, 4, 4, COLOR_WHITE);
        gfx_fill(x + w - 5, BQ_PAD_Y - 4, 4, 4, COLOR_WHITE);
    }
}

static void draw_hud(const bq_game_t *g)
{
    char s[24];
    gfx_fill(0, 0, BQ_W, BQ_TOP, C_BAND);
    gfx_fill(0, BQ_TOP - 1, BQ_W, 1, C_LINE);
    snprintf(s, sizeof s, "%lu", (unsigned long)g->score);
    text(6, 8, s, COLOR_WHITE);
    if (g->last_bonus_t > 0)
        center(8, bonus[g->last_bonus].name, 1, bonus[g->last_bonus].color);
    else
    {
        snprintf(s, sizeof s, "NIVEAU %d", g->level + 1);
        center(8, s, 1, C_DIM);
    }
    if (g->easy)
        gfx_fill(0, BQ_TOP - 1, BQ_W, 1, EASY_COLOR);
    for (int i = 0; i < g->lives; i++)   /* une balle par vie */
        dot(BQ_W - 9 - i * 10, 11, 3, COLOR_WHITE);
}

static void draw_field(const bq_game_t *g)
{
    gfx_clear(C_BG);
    if (g->def->descend > 0)
        for (int x = 2; x < BQ_W; x += 12)
            gfx_fill(x, BQ_LIMIT_Y, 6, 1, C_RED);
    draw_bricks(g);
    draw_boss(g);

    if (g->shield)
        gfx_fill(0, BQ_SHIELD_Y, BQ_W, 2, bonus[BQ_BONUS_SHIELD].color);
    for (int i = 0; i < BQ_DROPS; i++)
        if (g->drops[i].on)
            draw_capsule(g->drops[i].kind, (int)g->drops[i].x, (int)g->drops[i].y);
    for (int i = 0; i < BQ_SHOTS; i++)
        if (g->shots[i].on)
            gfx_fill((int)g->shots[i].x - 1, (int)g->shots[i].y - 4, 2, 8, bonus[BQ_BONUS_LASER].color);
    for (int i = 0; i < BQ_BOMBS; i++)
        if (g->bombs[i].on)
        {
            dot((int)g->bombs[i].x, (int)g->bombs[i].y, 4, C_RED);
            dot((int)g->bombs[i].x, (int)g->bombs[i].y, 1, C_YELLOW);
        }
    draw_pad(g);
    int r = (int)bq_ball_r(g);
    uint16_t ball = g->timer[BQ_BONUS_FIRE] > 0 ? bonus[BQ_BONUS_FIRE].color : COLOR_WHITE;
    for (int i = 0; i < BQ_BALLS; i++)
        if (g->balls[i].on)
            dot((int)g->balls[i].x, (int)g->balls[i].y, r, ball);
    draw_hud(g);
}

void bd_game(const bq_game_t *g)
{
    char s[24];
    draw_field(g);
    if (g->state == BQ_READY)
    {
        snprintf(s, sizeof s, "NIVEAU %d", g->level + 1);
        center(208, s, 1, C_DIM);
        center(222, g->def->name, 2, COLOR_WHITE);
        center(250, "A : LANCER", 1, C_DIM);
    }
    else if (g->state == BQ_CLEAR)
    {
        bool last = (g->level + 1) % bq_nb_levels == 0;
        center(200, last ? "CHAMPION !" : "BRAVO !", 3, C_YELLOW);
        if (last)
            center(234, "ET CA REPART, PLUS VITE", 1, COLOR_WHITE);
    }
}

void bd_game_over(const bq_game_t *g, uint32_t best, bool record)
{
    char s[24];
    draw_field(g);
    gfx_fill(20, 100, 200, 128, C_BAND);
    gfx_frame(20, 100, 200, 128, C_LINE);
    center(112, "PERDU", 3, C_RED);
    snprintf(s, sizeof s, "%lu", (unsigned long)g->score);
    center(146, s, 2, COLOR_WHITE);
    if (g->easy)
        center(170, "FACILE", 1, EASY_COLOR);
    else if (record)
        center(170, "NOUVEAU RECORD !", 1, C_YELLOW);
    else
    {
        snprintf(s, sizeof s, "BEST %lu", (unsigned long)best);
        center(170, s, 1, C_DIM);
    }
    center(194, "A : REJOUER CE NIVEAU", 1, COLOR_WHITE);
    center(208, "B : QUITTER", 1, C_DIM);
}

void bd_title(int level, int unlocked, uint32_t best, bool easy, int t)
{
    static const char row_colors[] = "royg";
    char s[24];
    gfx_clear(C_BG);
    for (int r = 0; r < 4; r++)
        for (int c = 0; c < BQ_COLS; c++)
            draw_brick(row_colors[r], c * BQ_BW, 8 + r * BQ_BH, false, 0);

    center(68, "CASSE-BRIQUE", 2, COLOR_WHITE);
    if (easy)
        center(90, "FACILE", 1, EASY_COLOR);
    else
    {
        snprintf(s, sizeof s, "BEST %lu", (unsigned long)best);
        center(90, s, 1, C_YELLOW);
    }

    /* Choix du niveau, parmi ceux déjà atteints */
    snprintf(s, sizeof s, "NIVEAU %d", level + 1);
    gfx_fill(40, 108, 160, 40, C_BAND);
    gfx_frame(40, 108, 160, 40, C_ACCENT);
    center(114, s, 2, COLOR_WHITE);
    center(134, bq_levels[level].name, 1, C_DIM);
    if (level > 0)
        gfx_text(18, 120, "<", 2, C_ACCENT, C_ACCENT, GFX_NONE);
    if (level < unlocked)
        gfx_text(208, 120, ">", 2, C_ACCENT, C_ACCENT, GFX_NONE);

    /* Légende des bonus */
    for (int i = 0; i < BQ_NB_BONUS; i++)
    {
        int x = i % 2 ? 128 : 24, y = 168 + (i / 2) * 20;
        draw_capsule(i, x + 10, y + 4);
        text(x + 28, y + 1, bonus[i].name, C_DIM);
    }
    if ((t / 30) % 2 == 0)
        center(278, "A : JOUER", 1, COLOR_WHITE);
    center(296, "B : MENU", 1, C_DIM);
}
