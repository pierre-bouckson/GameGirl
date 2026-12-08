/* Filou : dessins en caractères et couleurs par thème.
 *
 * Chaque dessin est une suite de lignes de caractères ; chaque caractère est
 * une couleur de fa_lut ('.' = transparent). Les couleurs des cases (chiffres,
 * 'a'/'A', 'h'/'s'/'S') changent avec le thème du niveau, celles de Filou
 * ('o', 'O', 'y', 'b', 'B') avec sa forme. Les dessins regardent à droite. */
#pragma GCC optimize("O3")

#include "filou_game.h"
#include "gfx.h"

uint16_t fa_lut[128];

/* ---- Couleurs ------------------------------------------------------------------- */

typedef struct { char c; uint8_t r, g, b; } col_t;

static const col_t fixed_cols[] = {
    {'k', 28, 18, 36},   {'x', 0, 0, 0},       {'w', 255, 255, 255}, {'W', 196, 200, 220},
    {'r', 236, 56, 56},  {'R', 150, 22, 36},   {'p', 255, 150, 190}, {'P', 200, 80, 130},
    {'g', 96, 206, 72},  {'G', 40, 124, 56},   {'l', 180, 246, 120},
    {'u', 64, 128, 236}, {'U', 30, 60, 150},   {'c', 130, 236, 255}, {'C', 40, 170, 220},
    {'n', 156, 104, 62}, {'N', 92, 56, 38},    {'t', 244, 206, 156}, {'T', 200, 150, 100},
    {'v', 176, 96, 226}, {'V', 104, 42, 156},  {'m', 232, 178, 255},
    {'Y', 255, 222, 64}, {'q', 206, 140, 24},  {'Q', 255, 246, 170},
    {'e', 255, 250, 200}, {'z', 255, 128, 20}, {'Z', 200, 40, 10},
    {'d', 60, 50, 70},   {'D', 110, 100, 120},
};

typedef struct {
    col_t c[16];
} theme_cols_t;

/* 1 2 3 : herbe ; 4 5 6 : terre ; 7 8 9 : brique ; 0 : contour des cases ;
 * h s S : pierre ; a A : bois */
static const theme_cols_t theme_cols[TH_NB] = {
    [TH_MEADOW] = {{
        {'1', 150, 236, 84}, {'2', 84, 192, 56},  {'3', 40, 132, 48},
        {'4', 214, 150, 88}, {'5', 168, 104, 60}, {'6', 112, 66, 42},
        {'7', 238, 140, 96}, {'8', 196, 88, 54},  {'9', 96, 40, 32},
        {'0', 44, 24, 26},
        {'h', 236, 230, 220}, {'s', 172, 166, 164}, {'S', 104, 98, 106},
        {'a', 224, 174, 104}, {'A', 144, 92, 52}, {0, 0, 0, 0}}},
    [TH_CAVE] = {{
        {'1', 130, 230, 210}, {'2', 60, 172, 164}, {'3', 28, 108, 112},
        {'4', 128, 106, 160}, {'5', 88, 70, 116},  {'6', 54, 42, 78},
        {'7', 136, 156, 210}, {'8', 84, 104, 166}, {'9', 30, 36, 72},
        {'0', 20, 16, 34},
        {'h', 206, 206, 236}, {'s', 132, 132, 176}, {'S', 72, 72, 106},
        {'a', 170, 140, 110}, {'A', 100, 76, 60}, {0, 0, 0, 0}}},
    [TH_DESERT] = {{
        {'1', 255, 236, 160}, {'2', 242, 204, 112}, {'3', 214, 162, 82},
        {'4', 236, 166, 104}, {'5', 204, 124, 72},  {'6', 150, 82, 52},
        {'7', 246, 196, 136}, {'8', 214, 152, 92},  {'9', 124, 70, 40},
        {'0', 70, 34, 24},
        {'h', 250, 226, 190}, {'s', 210, 170, 130}, {'S', 150, 108, 80},
        {'a', 230, 180, 110}, {'A', 150, 96, 56}, {0, 0, 0, 0}}},
    [TH_NIGHT] = {{
        {'1', 100, 210, 160}, {'2', 44, 146, 116}, {'3', 22, 92, 84},
        {'4', 108, 108, 150}, {'5', 74, 74, 116},  {'6', 46, 46, 80},
        {'7', 156, 156, 190}, {'8', 112, 112, 146}, {'9', 40, 40, 62},
        {'0', 16, 16, 30},
        {'h', 210, 210, 230}, {'s', 140, 140, 170}, {'S', 80, 80, 110},
        {'a', 180, 130, 90}, {'A', 110, 70, 46}, {0, 0, 0, 0}}},
};

static void set_col(const col_t *c)
{
    fa_lut[(uint8_t)c->c & 127] = RGB565(c->r, c->g, c->b);
}

void fa_set_player_colors(int form)
{
    static const col_t normal[] = {
        {'o', 242, 130, 40}, {'O', 182, 78, 26}, {'y', 255, 190, 96},
        {'b', 70, 150, 255}, {'B', 34, 80, 180}};
    static const col_t fire[] = {
        {'o', 255, 196, 70}, {'O', 214, 120, 30}, {'y', 255, 236, 150},
        {'b', 236, 40, 40}, {'B', 140, 16, 30}};
    const col_t *t = form == FORM_FIRE ? fire : normal;
    for (int i = 0; i < 5; i++)
        set_col(&t[i]);
}

void fa_set_theme(int theme)
{
    for (unsigned i = 0; i < sizeof fixed_cols / sizeof fixed_cols[0]; i++)
        set_col(&fixed_cols[i]);
    for (int i = 0; i < 16 && theme_cols[theme].c[i].c; i++)
        set_col(&theme_cols[theme].c[i]);
    fa_set_player_colors(FORM_SMALL);
}

/* ---- Dessin ------------------------------------------------------------------------ */

static inline int transparent(char c)
{
    return c == '.' || c == ' ';
}

/* flip : bit 0 = miroir horizontal, bit 1 = à l'envers */
static void draw(const art_t *a, int x, int y, int flip, int flat, uint16_t color)
{
    int w = a->w, h = a->h;
    int x0 = x < 0 ? -x : 0, x1 = x + w > GFX_W ? GFX_W - x : w;
    int y0 = y < 0 ? -y : 0, y1 = y + h > GFX_H ? GFX_H - y : h;
    for (int j = y0; j < y1; j++)
    {
        int sj = (flip & 2) ? h - 1 - j : j;
        const char *row = a->pix + sj * w;
        uint16_t *dst = gfx_fb[y + j];
        for (int i = x0; i < x1; i++)
        {
            char c = row[(flip & 1) ? w - 1 - i : i];
            if (!transparent(c))
                dst[x + i] = flat ? color : fa_lut[(uint8_t)c & 127];
        }
    }
}

void fa_draw(const art_t *a, int x, int y, int flip)
{
    draw(a, x, y, flip, 0, 0);
}

void fa_draw_flat(const art_t *a, int x, int y, int flip, uint16_t color)
{
    draw(a, x, y, flip, 1, color);
}

/* ---- Filou ------------------------------------------------------------------------- */

/* Petit : 12 lignes de corps + 4 lignes de pattes */
#define SMALL_BODY \
    "..........k...k." \
    ".........kok.kok" \
    ".........kOoooOk" \
    "........kyooook." \
    "........koookok." \
    "kk......kooowwwk" \
    "kwk......kowwkk." \
    "kwwk.BbbbbbbbBk." \
    "kwook.kooowwok.." \
    ".kooookooowwwok." \
    "..kOOooooowwwok." \
    "...kkOooooooOk.."

#define SMALL_LEGS_STAND \
    "....kooOOOOook.." \
    ".....kNk...kNk.." \
    ".....kNk...kNk.." \
    ".....kkk...kkk.."

#define SMALL_LEGS_RUN1 \
    "....kooOOOOook.." \
    "...kNk......kNk." \
    "..kNk........kNk" \
    "..kk..........kk"

#define SMALL_LEGS_RUN2 \
    "....kooOOOOook.." \
    "......kNNk......" \
    ".....kNkkNk....." \
    ".....kk..kk....."

#define SMALL_LEGS_RUN3 \
    "....kooOOOOook.." \
    "....kNk...kNk..." \
    "...kNk.....kNk.." \
    "...kk.......kk.."

#define SMALL_LEGS_JUMP \
    "....kooOOOOook.." \
    "...kNkk..kNNk..." \
    "..kNk.....kkNk.." \
    "..kk............"

#define SMALL_STAND SMALL_BODY SMALL_LEGS_STAND

const art_t fa_player_small[PF_NB] = {
    [PF_STAND]  = {16, 16, SMALL_STAND},
    [PF_RUN1]   = {16, 16, SMALL_BODY SMALL_LEGS_RUN1},
    [PF_RUN2]   = {16, 16, SMALL_BODY SMALL_LEGS_RUN2},
    [PF_RUN3]   = {16, 16, SMALL_BODY SMALL_LEGS_RUN3},
    [PF_JUMP]   = {16, 16, SMALL_BODY SMALL_LEGS_JUMP},
    [PF_SKID]   = {16, 16, SMALL_BODY SMALL_LEGS_RUN1},
    [PF_CROUCH] = {16, 16, SMALL_STAND},
    [PF_THROW]  = {16, 16, SMALL_STAND},
    [PF_DEAD]   = {16, 16, SMALL_STAND},
};

/* Grand : 18 lignes de corps + 6 lignes de pattes */
#define BIG_BODY \
    "..........k...k." \
    ".........kok.kok" \
    ".........kOoooOk" \
    "........kyooook." \
    "........koookok." \
    "........kooowwwk" \
    ".........kowwkk." \
    ".....BbbbbbbbBk." \
    "...BbB.kooowwok." \
    "..Bb..koooowwwok" \
    ".....kooooowwwok" \
    "....kyoooooowwok" \
    "....koooooooowok" \
    "kk..kooooooooook" \
    "kwk.kOooooooooOk" \
    "kwwkkOOooooooOk." \
    "kwoooOOOooooOk.." \
    ".kooookOOOOOk..."

#define BIG_THROW_BODY \
    "..........k...k." \
    ".........kok.kok" \
    ".........kOoooOk" \
    "........kyooook." \
    "........koookokk" \
    "........kooowwwk" \
    ".........kowkkzZ" \
    ".....BbbbbbbbBkz" \
    "...BbB.kooowwok." \
    "..Bb..koooowwwok" \
    ".....kooooowwwok" \
    "....kyoooooowwok" \
    "....koooooooowok" \
    "kk..kooooooooook" \
    "kwk.kOooooooooOk" \
    "kwwkkOOooooooOk." \
    "kwoooOOOooooOk.." \
    ".kooookOOOOOk..."

#define BIG_LEGS_STAND \
    "......kNk.kNk..." \
    "......kNk.kNk..." \
    "......kNk.kNk..." \
    "......kNk.kNk..." \
    ".....kNNk.kNNk.." \
    ".....kkkk.kkkk.."

#define BIG_LEGS_RUN1 \
    ".....kNk...kNk.." \
    "....kNk.....kNk." \
    "...kNk.......kNk" \
    "..kNk.........kk" \
    ".kNk............" \
    ".kk............."

#define BIG_LEGS_RUN2 \
    ".......kNNk....." \
    ".......kNNk....." \
    "......kNkkNk...." \
    "......kNkkNk...." \
    ".....kNk..kNk..." \
    ".....kk....kk..."

#define BIG_LEGS_RUN3 \
    "......kNk.kNk..." \
    ".....kNk...kNk.." \
    "....kNk.....kNk." \
    "...kNk.......kNk" \
    "...kk.........kk" \
    "................"

#define BIG_LEGS_JUMP \
    ".....kNk..kNk..." \
    "....kNk....kNk.." \
    "...kNk......kkNk" \
    "...kk..........." \
    "................" \
    "................"

#define BLANK8 \
    "................................................................" \
    "................................................................"

const art_t fa_player_big[PF_NB] = {
    [PF_STAND]  = {16, 24, BIG_BODY BIG_LEGS_STAND},
    [PF_RUN1]   = {16, 24, BIG_BODY BIG_LEGS_RUN1},
    [PF_RUN2]   = {16, 24, BIG_BODY BIG_LEGS_RUN2},
    [PF_RUN3]   = {16, 24, BIG_BODY BIG_LEGS_RUN3},
    [PF_JUMP]   = {16, 24, BIG_BODY BIG_LEGS_JUMP},
    [PF_SKID]   = {16, 24, BIG_BODY BIG_LEGS_RUN1},
    [PF_CROUCH] = {16, 24, BLANK8 SMALL_STAND},
    [PF_THROW]  = {16, 24, BIG_THROW_BODY BIG_LEGS_RUN2},
    [PF_DEAD]   = {16, 24, BIG_BODY BIG_LEGS_STAND},
};

/* ---- Ennemis ---------------------------------------------------------------------- */

const art_t fa_slime[3] = {
    {16, 16,
     "................"
     "................"
     "................"
     "......kkkk......"
     "....kklllgkk...."
     "...klllggggGk..."
     "..kllgggggggGk.."
     "..klgwkgggwkGk.."
     ".klggwkgggwkgGk."
     ".klggggggggggGk."
     ".kgggggrrgggggGk"
     ".kggggggggggggGk"
     "kgggggggggggggGk"
     "kGggggggggggGGGk"
     "kGGGGGGGGGGGGGGk"
     ".kkkkkkkkkkkkkk."},
    {16, 16,
     "................"
     "................"
     "................"
     "................"
     "................"
     ".....kkkkkk....."
     "...kklllgggkk..."
     "..klllggggggGk.."
     ".kllgwkgggwkgGk."
     ".klggwkgggwkgGk."
     "klgggggrrgggggGk"
     "kggggggggggggggk"
     "kgggggggggggggGk"
     "kGgggggggggggGGk"
     "kGGGGGGGGGGGGGGk"
     "kkkkkkkkkkkkkkkk"},
    {16, 16,
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     "...kkkkkkkkkk..."
     ".kklllggggggGkk."
     "klggkkgggkkgggGk"
     "kGGGGGGGGGGGGGGk"
     ".kkkkkkkkkkkkkk."},
};

const art_t fa_hedgehog[2] = {
    {16, 16,
     "................"
     "................"
     "................"
     "....k.k.k......."
     "...kWkWkWk.k...."
     "..kNWNWNWNkW...."
     ".kWNnNnNnNnNk..."
     "kNnNnNnNnNnNtk.."
     "kWnNnNnNnNnttkk."
     "kNnNnNnNnNntkwtk"
     "kWnNnNnNnNtttttk"
     ".kNnNnNnNntttxxk"
     ".kNNNNNNNnttkkk."
     "..kkkkkkkkkkk..."
     "...kNk...kNk...."
     "...kkk...kkk...."},
    {16, 16,
     "................"
     "................"
     "................"
     "....k.k.k......."
     "...kWkWkWk.k...."
     "..kNWNWNWNkW...."
     ".kWNnNnNnNnNk..."
     "kNnNnNnNnNnNtk.."
     "kWnNnNnNnNnttkk."
     "kNnNnNnNnNntkwtk"
     "kWnNnNnNnNtttttk"
     ".kNnNnNnNntttxxk"
     ".kNNNNNNNnttkkk."
     "..kkkkkkkkkkk..."
     "....kNk.kNk....."
     "....kkk.kkk....."},
};

const art_t fa_bird[2] = {
    {16, 16,
     "................"
     "................"
     "...kk..........."
     "..kUuk.........."
     "..kUuuk........."
     "...kUuuk...kkk.."
     "....kUuukkkuuuk."
     ".kk..kkuuuuukwuk"
     "kUuk.kuuuuuuuuYk"
     ".kUukcccuuuuuYk."
     "..kkcccccuuuuk.."
     "....kcccccckk..."
     ".....kkkkkk....."
     "................"
     "................"
     "................"},
    {16, 16,
     "................"
     "................"
     "................"
     "................"
     "................"
     "...........kkk.."
     "........kkkuuuk."
     ".kk..kkuuuuukwuk"
     "kUuk.kuuuuuuuuYk"
     ".kUukcccuuuuuYk."
     "..kkcUuuucuuuk.."
     "...kUuuukcckk..."
     "..kUuuk.kkk....."
     "..kUuk.........."
     "...kk..........."
     "................"},
};

const art_t fa_bat[3] = {
    {16, 16,
     ".......kk......."
     ".......kk......."
     "......kVVk......"
     ".....kVvvVk....."
     ".....kVvvVk....."
     ".....kVvvVk....."
     ".....kvrrvk....."
     ".....kvvvvk....."
     "......kvvk......"
     "......kVVk......"
     ".......kk......."
     "................"
     "................"
     "................"
     "................"
     "................"},
    {16, 16,
     "................"
     "................"
     "kk............kk"
     "kVk..k....k..kVk"
     "kVVk.kk..kk.kVVk"
     ".kVVkvVkkVvkVVk."
     ".kVvVvvvvvvVvVk."
     "..kVvvrvvrvvVk.."
     "..kkVvvvvvvvkk.."
     "....kvwvvwvk...."
     ".....kvvvvk....."
     "......kkkk......"
     "................"
     "................"
     "................"
     "................"},
    {16, 16,
     "................"
     "................"
     "................"
     "................"
     ".....k....k....."
     ".....kk..kk....."
     "....kvVkkVvk...."
     "...kvvrvvrvvk..."
     "..kVvvvvvvvvVk.."
     ".kVVkvwvvwvkVVk."
     "kVVk.kvvvvk.kVVk"
     "kVk...kkkk...kVk"
     "kk............kk"
     "................"
     "................"
     "................"},
};

const art_t fa_beetle[3] = {
    {16, 16,
     "................"
     "................"
     "................"
     "................"
     ".....kkkkkk....."
     "...kkClcCCCkk..."
     "..kClcCCCCCCUk.."
     ".kClCCCCCCCCUkk."
     ".kCCCCCCCCCCUkwk"
     "kCCCCCCCCCCUkxwk"
     "kUCCCCCCCCUUkkkk"
     "kUUUUUUUUUUkdddk"
     ".kkkkkkkkkkkkkk."
     "..kdk.kdk.kdk..."
     ".kdk.kdk.kdk...."
     ".kk..kk..kk....."},
    {16, 16,
     "................"
     "................"
     "................"
     "................"
     ".....kkkkkk....."
     "...kkClcCCCkk..."
     "..kClcCCCCCCUk.."
     ".kClCCCCCCCCUkk."
     ".kCCCCCCCCCCUkwk"
     "kCCCCCCCCCCUkxwk"
     "kUCCCCCCCCUUkkkk"
     "kUUUUUUUUUUkdddk"
     ".kkkkkkkkkkkkkk."
     "...kdk.kdk.kdk.."
     "...kdk.kdk.kdk.."
     "...kk..kk..kk..."},
    {16, 16,
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     ".....kkkkkk....."
     "...kkClcCCCkk..."
     "..kClcCCCCCCUk.."
     ".kClCCCCCCCCCUk."
     ".kCCCCCCCCCCCUk."
     "kCCCCCCCCCCCCCUk"
     "kUCCCCCCCCCCCUUk"
     "kUUUUUUUUUUUUUUk"
     ".kddddddddddddk."
     "..kkkkkkkkkkkk.."},
};

/* ---- Bonus ----------------------------------------------------------------------- */

const art_t fa_berry = {16, 16,
    "................"
    ".......kk......."
    "......kGk.kk...."
    "....kkGgkkglk..."
    "...kglGGgggGk..."
    "...kkkkGGkkkk..."
    "...kprrkkrrrk..."
    "..kprwrrrrrrRk.."
    "..krwwrrrprrRk.."
    "..krrrprrrrrRk.."
    "..krrrrrrrprRk.."
    "..kRrprrrrrRRk.."
    "...kRrrrrprRk..."
    "....kRRrrRRk...."
    ".....kkkkkk....."
    "................"};

const art_t fa_chili = {16, 16,
    "................"
    "..........kk...."
    ".........kGk...."
    "........kGk....."
    "......kkgGkk...."
    ".....kgllgGGk..."
    ".....kkkkkkkk..."
    ".....krwwrrRk..."
    "....krwrrrrRk..."
    "....krrrrrrRk..."
    "...krrrrrrRk...."
    "...krrrrrRRk...."
    "..krrrrrRRk....."
    ".krrrrRRkk......"
    "kRRRRkkk........"
    "kkkkk..........."};

const art_t fa_heart = {16, 16,
    "................"
    "................"
    "..kkkk....kkkk.."
    ".kpppPk..kpppPk."
    "kpwwppPkkpppppPk"
    "kpwppppPPpppppPk"
    "kpppppppppppppPk"
    "kppppppppppppPPk"
    ".kpppppppppppPk."
    "..kpppppppppPk.."
    "...kpppppppPk..."
    "....kpppppPk...."
    ".....kpppPk....."
    "......kpPk......"
    ".......kk......."
    "................"};

const art_t fa_fireball[2] = {
    {8, 8,
     "..kkkk.."
     ".kzzYzk."
     "kzYQQYzk"
     "kzQQQQzk"
     "kZzQQzZk"
     "kZzzzzZk"
     ".kZZZZk."
     "..kkkk.."},
    {8, 8,
     "..kkkk.."
     ".kZzzZk."
     "kzzYYzZk"
     "kzYQQYzk"
     "kzYQQYzk"
     "kZzYYzzk"
     ".kZzzZk."
     "..kkkk.."},
};

const art_t fa_gem[4] = {
    {16, 16,
     "................"
     "....kkkkkkkk...."
     "...kcwwccccCk..."
     "..kcwccccccCCk.."
     ".kkkkkkkkkkkkkk."
     ".kcwcccccccccCk."
     "..kcwccccccCCk.."
     "...kcccccccCk..."
     "....kccccccCk..."
     ".....kcccCCk...."
     "......kccCk....."
     ".......kCk......"
     "........k......."
     "................"
     "................"
     "................"},
    {16, 16,
     "................"
     ".....kkkkkk....."
     "....kcwcccCk...."
     "...kcwccccCCk..."
     "...kkkkkkkkkk..."
     "...kcwcccccCk..."
     "....kcccccCk...."
     "....kccccCCk...."
     ".....kcccCk....."
     ".....kccCCk....."
     "......kcCk......"
     "......kcCk......"
     ".......kk......."
     "................"
     "................"
     "................"},
    {16, 16,
     "................"
     "......kkkk......"
     "......kwCk......"
     "......kcCk......"
     "......kkkk......"
     "......kwCk......"
     "......kcCk......"
     "......kcCk......"
     "......kcCk......"
     "......kcCk......"
     "......kcCk......"
     ".......kk......."
     ".......kk......."
     "................"
     "................"
     "................"},
    {16, 16,
     "................"
     ".....kkkkkk....."
     "....kCcccwck...."
     "...kCCccccwck..."
     "...kkkkkkkkkk..."
     "...kCcccccwck..."
     "....kCcccccck..."
     "....kCCcccck...."
     ".....kCccck....."
     ".....kCCcck....."
     "......kCck......"
     "......kCck......"
     ".......kk......."
     "................"
     "................"
     "................"},
};

const art_t fa_debris = {8, 8,
    "..kkkk.."
    ".k7788k."
    "k778889k"
    "k788889k"
    "k888899k"
    ".k8899k."
    "..k99k.."
    "...kk..."};

const art_t fa_plat = {16, 8,
    "0000000000000000"
    "0aaaaaaaaaaaaaa0"
    "0aAaaaaaaaaaaAa0"
    "0aaaaaaaaaaaaaa0"
    "0AAAAAAAAAAAAAA0"
    "0000000000000000"
    "...0S0....0S0..."
    "....0......0...."};

/* ---- Cases ------------------------------------------------------------------------ */

#define DIRT_ROWS \
    "5545555556555555" \
    "5555655555555545" \
    "5455555565555555" \
    "5555554555565555" \
    "5655555555555555" \
    "5555456555545555" \
    "5555555555555565" \
    "5545555655555555" \
    "5555555555455555" \
    "5655545555555655" \
    "5555555555555555" \
    "5555565555545555"

const art_t fa_tiles[TI_NB] = {
    [TI_GRASS] = {16, 16,
        "1111111111111111"
        "1211221112122111"
        "2222222222222222"
        "2322232223222322"
        "3363353333633533"
        "5636555365556365"
        "5555655555555545"
        "5455555565555555"
        "5555554555565555"
        "5655555555555555"
        "5555456555545555"
        "5555555555555565"
        "5545555655555555"
        "5555555555455555"
        "5655545555555655"
        "5555555555555555"},
    [TI_DIRT] = {16, 16,
        "5555555555555555"
        "5555655555555545"
        "5455555565555555"
        "5555554555565555"
        DIRT_ROWS},
    [TI_GRASS_L] = {16, 16,
        "0111111111111111"
        "0211221112122111"
        "0222222222222222"
        "0322232223222322"
        "0363353333633533"
        "0636555365556365"
        "0555655555555545"
        "0455555565555555"
        "0555554555565555"
        "0655555555555555"
        "0555456555545555"
        "0555555555555565"
        "0545555655555555"
        "0555555555455555"
        "0655545555555655"
        "0555555555555555"},
    [TI_GRASS_R] = {16, 16,
        "1111111111111110"
        "1211221112122110"
        "2222222222222220"
        "2322232223222320"
        "3363353333633530"
        "5636555365556360"
        "5555655555555540"
        "5455555565555550"
        "5555554555565550"
        "5655555555555550"
        "5555456555545550"
        "5555555555555560"
        "5545555655555550"
        "5555555555455550"
        "5655545555555650"
        "5555555555555550"},
    [TI_STONE] = {16, 16,
        "0000000000000000"
        "0hhhhhhhhhhhhhs0"
        "0hsssssssssssSS0"
        "0hshssssssshsSS0"
        "0hsssssssssssSS0"
        "0hssssssssssSSS0"
        "0hsssssssssssSS0"
        "0hssssssssssSSS0"
        "0hsssssssssssSS0"
        "0hssssssssssSSS0"
        "0hsssssssssssSS0"
        "0hshssssssshsSS0"
        "0hssssssssssSSS0"
        "0hsSSSSSSSSSSSS0"
        "0sSSSSSSSSSSSSS0"
        "0000000000000000"},
    [TI_BRICK] = {16, 16,
        "7777777977777779"
        "8888888988888889"
        "8888888988888889"
        "9999999999999999"
        "7779777777797777"
        "8889888888898888"
        "8889888888898888"
        "9999999999999999"
        "7777777977777779"
        "8888888988888889"
        "8888888988888889"
        "9999999999999999"
        "7779777777797777"
        "8889888888898888"
        "8889888888898888"
        "9999999999999999"},
    [TI_Q0] = {16, 16,
        "kkkkkkkkkkkkkkkk"
        "kQYYYYYYYYYYYYqk"
        "kYwYYYYYYYYYYwqk"
        "kYYYYYYkkYYYYYqk"
        "kYYYYYkcwkYYYYqk"
        "kYYYYkcwccCkYYqk"
        "kYYYkkkkkkkkkYqk"
        "kYYYkcwccccCkYqk"
        "kYYYYkcccCCkYYqk"
        "kYYYYYkccCkYYYqk"
        "kYYYYYYkCkYYYYqk"
        "kYYYYYYYkYYYYYqk"
        "kYYYYYYYYYYYYYqk"
        "kYwYYYYYYYYYYwqk"
        "kqqqqqqqqqqqqqqk"
        "kkkkkkkkkkkkkkkk"},
    [TI_Q1] = {16, 16,
        "kkkkkkkkkkkkkkkk"
        "kQQQQQQQQQQQQQYk"
        "kQwQQQQQQQQQQwYk"
        "kQQQQQQkkQQQQQYk"
        "kQQQQQkwwkQQQQYk"
        "kQQQQkwwccckQQYk"
        "kQQQkkkkkkkkkQYk"
        "kQQQkwwccccckQYk"
        "kQQQQkcccccCQQYk"
        "kQQQQQkcccCkQQYk"
        "kQQQQQQkckQQQQYk"
        "kQQQQQQQkQQQQQYk"
        "kQQQQQQQQQQQQQYk"
        "kQwQQQQQQQQQQwYk"
        "kYYYYYYYYYYYYYYk"
        "kkkkkkkkkkkkkkkk"},
    [TI_Q2] = {16, 16,
        "kkkkkkkkkkkkkkkk"
        "kYqqqqqqqqqqqqqk"
        "kqwqqqqqqqqqqwqk"
        "kqqqqqqkkqqqqqqk"
        "kqqqqqkCckqqqqqk"
        "kqqqqkCcCCCkqqqk"
        "kqqqkkkkkkkkkqqk"
        "kqqqkCcCCCCCkqqk"
        "kqqqqkCCCCCkqqqk"
        "kqqqqqkCCCkqqqqk"
        "kqqqqqqkCkqqqqqk"
        "kqqqqqqqkqqqqqqk"
        "kqqqqqqqqqqqqqqk"
        "kqwqqqqqqqqqqwqk"
        "kNNNNNNNNNNNNNNk"
        "kkkkkkkkkkkkkkkk"},
    [TI_USED] = {16, 16,
        "0000000000000000"
        "0TTTTTTTTTTTTTn0"
        "0TNTTTTTTTTTTNn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TTTTTTTTTTTTTn0"
        "0TNTTTTTTTTTTNn0"
        "0nnnnnnnnnnnnnn0"
        "0000000000000000"},
    [TI_PLANK] = {16, 16,
        "0000000000000000"
        "aaaaaaa0aaaaaaaa"
        "aAaaaaa0aaaaaAaa"
        "AAAAAAA0AAAAAAAA"
        "0000000000000000"
        "..0A0......0A0.."
        "...0........0..."
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"},
    [TI_SPIKE] = {16, 16,
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "...k.......k...."
        "..khk.....khk..."
        "..khk..k..khk..."
        ".khsSk.khk.khsSk"
        ".khsSkkhsSkkhsSk"
        "khssSkhssSkhssSk"
        "khssSkhssSkhssSk"
        "kSSSSkSSSSkSSSSk"
        "kkkkkkkkkkkkkkkk"
        "kSSSSSSSSSSSSSSk"},
    [TI_SPRING] = {16, 16,
        "................"
        "................"
        "kkkkkkkkkkkkkkkk"
        "krrrrrrrrrrrrrRk"
        "kRRRRRRRRRRRRRRk"
        "kkkkkkkkkkkkkkkk"
        "....khhhhhhk...."
        ".....kSSSSk....."
        "....khhhhhhk...."
        ".....kSSSSk....."
        "....khhhhhhk...."
        ".....kSSSSk....."
        "....khhhhhhk...."
        "kkkkkkkkkkkkkkkk"
        "kSSSSSSSSSSSSSSk"
        "kkkkkkkkkkkkkkkk"},
    [TI_SPRING_DOWN] = {16, 16,
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "kkkkkkkkkkkkkkkk"
        "krrrrrrrrrrrrrRk"
        "kRRRRRRRRRRRRRRk"
        "kkkkkkkkkkkkkkkk"
        "....khhhhhhk...."
        "....khhhhhhk...."
        "kkkkkkkkkkkkkkkk"
        "kSSSSSSSSSSSSSSk"
        "kkkkkkkkkkkkkkkk"},
    [TI_COL_TOP] = {16, 16,
        "0000000000000000"
        "0hhhhhhhhhhhhhs0"
        "0hssssssssssssS0"
        "0SSSSSSSSSSSSSS0"
        "0000000000000000"
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."},
    [TI_COL] = {16, 16,
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hsSssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssSsSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."
        "..0hhsssssSSS0.."},
    [TI_LAVA_TOP0] = {16, 16,
        "................"
        "................"
        "................"
        "................"
        "....YY......YY.."
        "..YYzzYY..YYzzYY"
        "YYzzzzzzYYzzzzzz"
        "zzzzzzzzzzzzzzzz"
        "zzzZzzzzzzzZzzzz"
        "zzzzzzzzzzzzzzzz"
        "zZzzzzzZzzzzzzzZ"
        "zzzzzzzzzzzzzzzz"
        "ZzzzzZzzzzzzZzzz"
        "zzzzzzzzzZzzzzzz"
        "zzZzzzzzzzzzzzZz"
        "zzzzzzzZzzzzzzzz"},
    [TI_LAVA_TOP1] = {16, 16,
        "................"
        "................"
        "................"
        "................"
        "YY......YY......"
        "zzYY..YYzzYY..YY"
        "zzzzYYzzzzzzYYzz"
        "zzzzzzzzzzzzzzzz"
        "zzzzzzzZzzzzzzzZ"
        "zzzzzzzzzzzzzzzz"
        "zzzZzzzzzzzZzzzz"
        "zzzzzzzzzzzzzzzz"
        "zzzzzzZzzzzzzzZz"
        "zZzzzzzzzzzzzzzz"
        "zzzzzzzzzZzzzzzz"
        "zzzzZzzzzzzzzzzz"},
    [TI_LAVA] = {16, 16,
        "zzzzzzzzzzzzzzzz"
        "zzzZzzzzzzzZzzzz"
        "zzzzzzzzzzzzzzzz"
        "zZzzzzzZzzzzzzzZ"
        "zzzzzzzzzzzzzzzz"
        "ZzzzzZzzzzzzZzzz"
        "zzzzzzzzzZzzzzzz"
        "zzZzzzzzzzzzzzZz"
        "zzzzzzzZzzzzzzzz"
        "zzzzzzzzzzzzzzzz"
        "zZzzzzzzzzZzzzzz"
        "zzzzzZzzzzzzzzzz"
        "zzzzzzzzzzzzzZzz"
        "zzZzzzzzZzzzzzzz"
        "zzzzzzzzzzzzzzzz"
        "zzzzzZzzzzzzZzzz"},
    [TI_CHECK] = {16, 16,
        "......kkkk......"
        ".....kSSSSk....."
        "....kSSSSSSk...."
        "....kdDDDDdk...."
        "....kDdddDDk...."
        "....kDdddDDk...."
        "....kdDDDDdk...."
        "....kSSSSSSk...."
        "......kSSk......"
        "......kAAk......"
        "......kaAk......"
        "......kaAk......"
        "......kaAk......"
        "......kaAk......"
        ".....kaaAAk....."
        "....kkkkkkkk...."},
    [TI_CHECK_ON] = {16, 16,
        "......kkkk......"
        ".....kqqqqk....."
        "....kqYYYqqk...."
        "....kYQQQYYk...."
        "....kYQeQYzk...."
        "....kYQeeYzk...."
        "....kYYQYzzk...."
        "....kqqqqqqk...."
        "......kqqk......"
        "......kAAk......"
        "......kaAk......"
        "......kaAk......"
        "......kaAk......"
        "......kaAk......"
        ".....kaaAAk....."
        "....kkkkkkkk...."},
    [TI_BUSH] = {16, 16,
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "......kkkk......"
        "..kkkk1122kkk..."
        ".k1112222223kk.."
        "k112222212223k.."
        "k1222122222223kk"
        "k12222222212223k"
        "k22223222222333k"
        "k22322223223333k"
        "k33333333333333k"
        ".kkkkkkkkkkkkkk."},
    [TI_TUFT] = {16, 16,
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "................"
        "......w........."
        ".....wYw...k...."
        "......w...k1k..."
        ".k....2..k12k..."
        "k1k.k.2.k12k.k.."
        ".k2k1k2k12k.k1k."
        "..k2k2k22k..k2k."},
    [TI_SIGN] = {16, 16,
        "................"
        "................"
        "................"
        "................"
        "kkkkkkkkkkkk...."
        "kaaaaaaaaaaak..."
        "kaaaakaaaaaaak.."
        "kaaaaakkkkkaaak."
        "kaaaaaaaaaaaaaak"
        "kaaaaakkkkkaaak."
        "kaaaakaaaaaaak.."
        "kAAAAAAAAAAAk..."
        "kkkkkkkkkkkk...."
        ".....kaAk......."
        ".....kaAk......."
        ".....kaAk......."},
};
