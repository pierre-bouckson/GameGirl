/* Dessin de Pacman : aplats de couleur sur fond noir */
#pragma GCC optimize("O3")

#include <stdio.h>
#include "pm_game.h"
#include "easy.h"
#include "gfx.h"

#define X0        6                    /* coin du labyrinthe à l'écran */
#define Y0        28
#define MAZE_H    (PM_ROWS * PM_T)
#define WALL_IN   3                    /* retrait des murs : couloirs plus larges */
#define WALL_LINE 2                    /* épaisseur du trait */

#define C_LINE    RGB565(60, 70, 120)
#define C_DIM     RGB565(150, 150, 170)
#define C_PAC     RGB565(255, 215, 60)
#define C_DOT     RGB565(240, 220, 190)
#define C_SCARED  RGB565(50, 70, 220)
#define C_RED     RGB565(230, 60, 60)

static const uint16_t ghost_color[PM_GHOSTS] = {
    RGB565(230, 60, 60), RGB565(255, 150, 200), RGB565(60, 220, 230), RGB565(255, 160, 60)};

/* Une couleur de murs par labyrinthe */
static const uint16_t wall_color[4] = {
    RGB565(70, 110, 240), RGB565(60, 190, 110), RGB565(180, 110, 250), RGB565(240, 110, 90)};

static void center(int y, const char *s, int scale, uint16_t color)
{
    gfx_text_center(GFX_W / 2, y, s, scale, color, color, GFX_NONE);
}

/* ---- Labyrinthe ---------------------------------------------------------------- */

static bool wall(const pm_game_t *g, int r, int c)
{
    return r >= 0 && c >= 0 && r < PM_ROWS && c < PM_COLS && g->grid[r][c] == '#';
}

/* Case de mur, en retrait de `in` px du côté des couloirs */
static void wall_cell(const pm_game_t *g, int r, int c, int in, uint16_t color)
{
    int l = wall(g, r, c - 1) ? 0 : in, t = wall(g, r - 1, c) ? 0 : in;
    int right = wall(g, r, c + 1) ? 0 : in, b = wall(g, r + 1, c) ? 0 : in;
    gfx_fill(X0 + c * PM_T + l, Y0 + r * PM_T + t, PM_T - l - right, PM_T - t - b, color);
}

/* Angles rentrants : le coin de la case qui touche un couloir en diagonale */
static void wall_corners(const pm_game_t *g, int r, int c, int in, uint16_t color)
{
    for (int dr = -1; dr <= 1; dr += 2)
        for (int dc = -1; dc <= 1; dc += 2)
            if (wall(g, r + dr, c) && wall(g, r, c + dc) && !wall(g, r + dr, c + dc))
                gfx_fill(X0 + c * PM_T + (dc > 0 ? PM_T - in : 0),
                         Y0 + r * PM_T + (dr > 0 ? PM_T - in : 0), in, in, color);
}

static void draw_maze(const pm_game_t *g, uint16_t line)
{
    uint16_t body = gfx_blend(line, COLOR_BLACK, 7);
    const int in = WALL_IN + WALL_LINE;
    for (int r = 0; r < PM_ROWS; r++)
        for (int c = 0; c < PM_COLS; c++)
        {
            char k = g->grid[r][c];
            int cx = X0 + c * PM_T + PM_T / 2, cy = Y0 + r * PM_T + PM_T / 2;
            if (k == '#')
            {
                wall_cell(g, r, c, WALL_IN, line);
                wall_cell(g, r, c, in, body);
                wall_corners(g, r, c, in, line);
                wall_corners(g, r, c, WALL_IN, COLOR_BLACK);
            }
            else if (k == '-')
                gfx_fill(cx - PM_T / 2 - WALL_IN, cy - 1, PM_T + 2 * WALL_IN, 2, RGB565(255, 150, 200));
            else if (k == '.')
                gfx_fill(cx - 1, cy - 1, 2, 2, C_DOT);
            else if (k == 'o' && (g->state != PM_PLAY || (g->state_t / 12) % 3 != 0))
            {
                gfx_fill(cx - 4, cy - 2, 8, 4, C_DOT);
                gfx_fill(cx - 2, cy - 4, 4, 8, C_DOT);
                gfx_fill(cx - 3, cy - 3, 6, 6, C_DOT);
            }
        }
}

/* ---- Personnages ----------------------------------------------------------------- */

/* Disque avec une bouche ouverte de `open` (0 = fermée, 1 = quart de tour,
 * plus = il disparaît en mourant) */
static void draw_pac(int cx, int cy, pm_dir_t dir, float open)
{
    for (int y = -6; y <= 6; y++)
        for (int x = -6; x <= 6; x++)
        {
            if (x * x + y * y > 40)
                continue;
            int f = dir == PM_LEFT ? -x : (dir == PM_RIGHT ? x : (dir == PM_UP ? -y : y));
            int s = (dir == PM_LEFT || dir == PM_RIGHT) ? y : x;
            if (s < 0)
                s = -s;
            /* la bouche part un peu derrière le centre */
            if (open > 0 && f + 1 > 0 && s < (f + 1) * open)
                continue;
            int px = cx + x, py = cy + y;
            if (px >= 0 && px < GFX_W && py >= 0 && py < GFX_H)
                gfx_fb[py][px] = C_PAC;
        }
}

static const char *const ghost_art[13] = {
    "....XXXXX....",
    "..XXXXXXXXX..",
    ".XXXXXXXXXXX.",
    ".XXXXXXXXXXX.",
    "XXXXXXXXXXXXX",
    "XXXXXXXXXXXXX",
    "XXXXXXXXXXXXX",
    "XXXXXXXXXXXXX",
    "XXXXXXXXXXXXX",
    "XXXXXXXXXXXXX",
    "XXXXXXXXXXXXX",
};
static const char *const ghost_feet[2][2] = {
    {"XX.XXX.XXX.XX", "X...X...X...X"},
    {"XXXX.XXX.XXXX", ".XX...X...XX."},
};

static void draw_ghost(int cx, int cy, uint16_t color, pm_dir_t dir, bool eyes_only, bool scared, int t)
{
    int x0 = cx - 6, y0 = cy - 6;
    for (int r = 0; r < 13 && !eyes_only; r++)
    {
        const char *row = r < 11 ? ghost_art[r] : ghost_feet[(t / 8) % 2][r - 11];
        for (int c = 0; c < 13; c++)
            if (row[c] == 'X')
                gfx_fill(x0 + c, y0 + r, 1, 1, color);
    }
    if (scared)   /* petits yeux et bouche tremblante */
    {
        uint16_t face = color == COLOR_WHITE ? C_RED : COLOR_WHITE;
        gfx_fill(x0 + 3, y0 + 4, 2, 2, face);
        gfx_fill(x0 + 8, y0 + 4, 2, 2, face);
        for (int i = 0; i < 9; i++)
            gfx_fill(x0 + 2 + i, y0 + 8 + ((i / 2) % 2), 1, 1, face);
        return;
    }
    int dx = dir == PM_LEFT ? -1 : (dir == PM_RIGHT ? 1 : 0);
    int dy = dir == PM_UP ? -1 : (dir == PM_DOWN ? 1 : 0);
    for (int e = 0; e < 2; e++)
    {
        int ex = x0 + 2 + e * 6;
        gfx_fill(ex, y0 + 3, 3, 4, COLOR_WHITE);
        gfx_fill(ex + (dx > 0 ? 1 : 0) + (dx == 0 && e == 0), y0 + 4 + dy, 2, 2, RGB565(30, 40, 160));
    }
}

/* Fruits de 11 x 11, un par niveau */
static const char *const fruit_art[5][11] = {
    {"........gg.", "......gg...", ".....g.g...", "....g..g...", ".rrr...g...", "rrrrr.rrr..",
     "rwrrrrrrrr.", "rrrrrrwrrr.", ".rrr.rrrrr.", "......rrr..", "..........."},   /* cerises */
    {"....ggg....", "..ggggggg..", ".rrrgggrrr.", "rrwrrrrrwrr", "rrrrrwrrrrr", ".rwrrrrrwr.",
     ".rrrrwrrrr.", "..rrrrrrr..", "...rrwrr...", "....rrr....", ".....r....."},   /* fraise */
    {".....g.....", "....ggg....", "...oooo....", "..ooooooo..", ".oowoooooo.", ".owooooooo.",
     ".ooooooooo.", ".ooooooooo.", "..ooooooo..", "...ooooo...", "..........."},   /* orange */
    {".....g.....", "....g......", "..rr.rrr...", ".rrrrrrrrr.", ".rwrrrrrrr.", ".rwrrrrrrr.",
     ".rrrrrrrrr.", ".rrrrrrrrr.", "..rrrrrrr..", "...rr.rr...", "..........."},   /* pomme */
    {".........g.", "........yy.", ".......yyy.", "......yyyy.", ".....yyyyy.", "...yyyyyy..",
     ".yyyyyyyy..", "yyyyyyyy...", ".yyyyyy....", "...yy......", "..........."},   /* banane */
};

static void draw_fruit(int kind, int cx, int cy)
{
    for (int r = 0; r < 11; r++)
        for (int c = 0; c < 11; c++)
        {
            uint16_t color;
            switch (fruit_art[kind][r][c])
            {
                case 'r': color = C_RED;                  break;
                case 'g': color = RGB565(80, 210, 100);   break;
                case 'o': color = RGB565(255, 150, 50);   break;
                case 'y': color = C_PAC;                  break;
                case 'w': color = COLOR_WHITE;            break;
                default:  continue;
            }
            gfx_fill(cx - 5 + c, cy - 5 + r, 1, 1, color);
        }
}

static int sx(float x) { return X0 + PM_T / 2 + (int)(x + 0.5f); }
static int sy(float y) { return Y0 + PM_T / 2 + (int)(y + 0.5f); }

static void draw_actors(const pm_game_t *g)
{
    /* Bouche : s'ouvre et se ferme en avançant, s'ouvre en grand à la fin */
    float open = 0.35f;
    if (g->state == PM_DYING)
        open = g->state_t < 15 ? 0.35f : 0.35f + (g->state_t - 15) * 0.08f;
    else if (g->state == PM_PLAY && g->moving)
    {
        int p = (g->state_t / 2) % 8;
        open = (p < 4 ? p : 8 - p) * 0.25f;
    }

    /* À cheval sur un tunnel : dessiné des deux côtés */
    for (int side = 0; side <= 1; side++)
    {
        int off = side * -PM_W;
        if (g->state != PM_CLEAR && !(g->state == PM_DYING && open > 5.0f) && g->state != PM_OVER &&
            g->freeze == 0)
            draw_pac(sx(g->pac.x) + off, sy(g->pac.y), g->pac.dir, open);
        if (g->state == PM_DYING || g->state == PM_CLEAR || g->state == PM_OVER)
            continue;
        for (int i = 0; i < g->nb_ghosts; i++)
        {
            const pm_ghost_t *h = &g->ghosts[i];
            uint16_t color = ghost_color[i];
            if (h->scared)   /* clignote avant la fin de l'effet */
                color = (g->scared_t < 120 && (g->scared_t / 12) % 2) ? COLOR_WHITE : C_SCARED;
            bool eyes = h->state == PM_G_EYES || h->state == PM_G_ENTER;
            if (eyes && g->freeze > 0 && g->pop_x == h->a.x && g->pop_y == h->a.y)
                continue;   /* ses points sont affichés à sa place */
            draw_ghost(sx(h->a.x) + off, sy(h->a.y), color, h->a.dir, eyes, h->scared, g->state_t);
        }
    }
    gfx_fill(0, Y0, X0, MAZE_H, COLOR_BLACK);
    gfx_fill(X0 + PM_W, Y0, GFX_W - X0 - PM_W, MAZE_H, COLOR_BLACK);
}

/* ---- Écrans ------------------------------------------------------------------------ */

static void draw_field(const pm_game_t *g, uint32_t best)
{
    char s[24];
    uint16_t line = wall_color[(g->level % pm_nb_mazes) % 4];
    int fruit = g->level < 5 ? g->level : 4;

    gfx_clear(COLOR_BLACK);
    if (g->state == PM_CLEAR && (g->state_t / 12) % 2)
        line = COLOR_WHITE;
    draw_maze(g, line);
    if (g->fruit_t > 0)
        draw_fruit(fruit, sx(PM_MID * PM_T), sy(PM_FRUIT_R * PM_T));
    draw_actors(g);
    if (g->pop_t > 0)
    {
        snprintf(s, sizeof s, "%d", g->pop_value);
        int w = gfx_text_width(s, 1), x = sx(g->pop_x) - w / 2;
        x = x < 2 ? 2 : (x + w > GFX_W - 2 ? GFX_W - 2 - w : x);
        gfx_text(x, sy(g->pop_y) - 4, s, 1, COLOR_WHITE, COLOR_WHITE, 0);
    }

    snprintf(s, sizeof s, "%lu", (unsigned long)g->score);
    gfx_text(8, 10, s, 1, COLOR_WHITE, COLOR_WHITE, GFX_NONE);
    snprintf(s, sizeof s, "NIVEAU %d", g->level + 1);
    center(10, s, 1, C_DIM);
    if (g->easy)
        snprintf(s, sizeof s, "FACILE");
    else
        snprintf(s, sizeof s, "BEST %lu", (unsigned long)(g->score > best ? g->score : best));
    uint16_t color = g->easy ? EASY_COLOR : C_DIM;
    gfx_text(GFX_W - 8 - gfx_text_width(s, 1), 10, s, 1, color, color, GFX_NONE);

    for (int i = 0; i < g->lives - 1; i++)   /* vies en réserve */
        draw_pac(16 + i * 18, 298, PM_RIGHT, 0.7f);
    draw_fruit(fruit, GFX_W - 16, 298);
}

void pd_game(const pm_game_t *g, uint32_t best)
{
    draw_field(g, best);
    if (g->state == PM_READY)
        center(sy(PM_FRUIT_R * PM_T) - 4, "PRET ?", 1, C_PAC);
}

void pd_game_over(const pm_game_t *g, uint32_t best, bool record)
{
    char s[24];
    draw_field(g, best);
    gfx_fill(20, 100, 200, 128, COLOR_BLACK);
    gfx_frame(20, 100, 200, 128, C_LINE);
    center(112, "PERDU", 3, C_RED);
    snprintf(s, sizeof s, "%lu", (unsigned long)g->score);
    center(146, s, 2, COLOR_WHITE);
    if (g->easy)
        center(170, "FACILE", 1, EASY_COLOR);
    else if (record)
        center(170, "NOUVEAU RECORD !", 1, C_PAC);
    else
    {
        snprintf(s, sizeof s, "BEST %lu", (unsigned long)best);
        center(170, s, 1, C_DIM);
    }
    center(194, "A : REJOUER", 1, COLOR_WHITE);
    center(208, "B : QUITTER", 1, C_DIM);
}

void pd_title(uint32_t best, bool easy, int t)
{
    char s[24];
    gfx_clear(COLOR_BLACK);
    center(50, "PACMAN", 4, C_PAC);
    if (easy)
        center(92, "FACILE", 1, EASY_COLOR);
    else
    {
        snprintf(s, sizeof s, "BEST %lu", (unsigned long)best);
        center(92, s, 1, C_DIM);
    }

    /* La poursuite traverse l'écran, puis revient dans l'autre sens */
    gfx_fill(0, 126, GFX_W, 2, wall_color[0]);
    gfx_fill(0, 154, GFX_W, 2, wall_color[0]);
    int p = t % 800, mouth = (t / 2) % 8;
    float open = (mouth < 4 ? mouth : 8 - mouth) * 0.25f;
    bool back = p >= 400;
    int x = back ? 320 - (p - 400) : p - 40;
    for (int d = 8; d < GFX_W && !back; d += 16)
        if (d > x)
            gfx_fill(d - 1, 140, 2, 2, C_DOT);
    draw_pac(back ? x + 20 : x, 141, back ? PM_LEFT : PM_RIGHT, open);
    for (int i = 0; i < PM_GHOSTS; i++)
        draw_ghost(back ? x - 10 - i * 18 : x - 26 - i * 18, 141, back ? C_SCARED : ghost_color[i],
                   back ? PM_LEFT : PM_RIGHT, false, back, t);

    gfx_fill(62, 181, 2, 2, C_DOT);
    gfx_text(80, 178, "10 POINTS", 1, C_DIM, C_DIM, GFX_NONE);
    gfx_fill(59, 200, 8, 4, C_DOT);
    gfx_fill(61, 198, 4, 8, C_DOT);
    gfx_fill(60, 199, 6, 6, C_DOT);
    gfx_text(80, 198, "MANGE LES FANTOMES", 1, C_DIM, C_DIM, GFX_NONE);
    draw_fruit((t / 60) % 5, 63, 222);
    gfx_text(80, 218, "BONUS", 1, C_DIM, C_DIM, GFX_NONE);

    if ((t / 30) % 2 == 0)
        center(262, "A : JOUER", 1, COLOR_WHITE);
    center(282, "B : MENU", 1, C_DIM);
}
