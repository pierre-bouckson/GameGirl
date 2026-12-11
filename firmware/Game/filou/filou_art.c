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
        {'a', 180, 130, 90}, {'A', 110, 70, 46}, {0, 0, 0, 0}}},    [TH_FOREST] = {{
        {'1', 120, 210, 90}, {'2', 60, 160, 60}, {'3', 30, 100, 50}, {'4', 150, 110, 70}, {'5', 110, 76, 50}, {'6', 70, 48, 34}, {'7', 170, 150, 110}, {'8', 130, 110, 80}, {'9', 60, 50, 36}, {'0', 24, 20, 16}, {'h', 200, 214, 190}, {'s', 136, 150, 130}, {'S', 80, 92, 80}, {'a', 200, 150, 90}, {'A', 120, 80, 46}, {0, 0, 0, 0}}},
    [TH_SNOW] = {{
        {'1', 255, 255, 255}, {'2', 220, 236, 250}, {'3', 170, 200, 230}, {'4', 170, 210, 240}, {'5', 120, 170, 220}, {'6', 80, 120, 180}, {'7', 200, 230, 250}, {'8', 150, 200, 236}, {'9', 70, 110, 160}, {'0', 30, 40, 70}, {'h', 240, 244, 255}, {'s', 180, 196, 220}, {'S', 110, 130, 170}, {'a', 210, 170, 120}, {'A', 130, 90, 60}, {0, 0, 0, 0}}},
    [TH_SKY] = {{
        {'1', 255, 255, 255}, {'2', 240, 246, 255}, {'3', 200, 220, 245}, {'4', 236, 242, 255}, {'5', 214, 226, 250}, {'6', 180, 198, 236}, {'7', 255, 230, 150}, {'8', 240, 190, 90}, {'9', 170, 110, 50}, {'0', 110, 130, 180}, {'h', 255, 255, 255}, {'s', 210, 220, 240}, {'S', 150, 166, 206}, {'a', 250, 220, 160}, {'A', 200, 150, 90}, {0, 0, 0, 0}}},
    [TH_VOLCANO] = {{
        {'1', 120, 80, 80}, {'2', 80, 50, 56}, {'3', 50, 30, 40}, {'4', 90, 60, 60}, {'5', 64, 40, 44}, {'6', 40, 24, 30}, {'7', 180, 90, 60}, {'8', 130, 56, 40}, {'9', 60, 20, 20}, {'0', 20, 8, 10}, {'h', 170, 150, 150}, {'s', 110, 92, 96}, {'S', 64, 50, 56}, {'a', 160, 110, 80}, {'A', 100, 60, 40}, {0, 0, 0, 0}}},
    [TH_FACTORY] = {{
        {'1', 200, 206, 214}, {'2', 150, 158, 170}, {'3', 96, 104, 120},
        {'4', 120, 96, 84}, {'5', 88, 68, 62}, {'6', 58, 44, 44},
        {'7', 200, 96, 70}, {'8', 150, 60, 46}, {'9', 80, 30, 28},
        {'0', 30, 24, 28},
        {'h', 220, 220, 226}, {'s', 150, 150, 164}, {'S', 90, 90, 106},
        {'a', 210, 170, 100}, {'A', 130, 90, 50}, {0, 0, 0, 0}}},
    [TH_CANDY] = {{
        {'1', 255, 210, 236}, {'2', 255, 150, 200}, {'3', 220, 100, 160},
        {'4', 170, 110, 80}, {'5', 130, 80, 58}, {'6', 90, 54, 40},
        {'7', 140, 220, 255}, {'8', 80, 170, 230}, {'9', 40, 90, 160},
        {'0', 70, 30, 60},
        {'h', 255, 240, 250}, {'s', 230, 190, 220}, {'S', 180, 130, 180},
        {'a', 255, 220, 150}, {'A', 210, 150, 90}, {0, 0, 0, 0}}},
    [TH_WATER] = {{
        {'1', 255, 150, 170}, {'2', 236, 96, 130}, {'3', 170, 56, 96},
        {'4', 240, 220, 160}, {'5', 206, 180, 120}, {'6', 150, 124, 84},
        {'7', 150, 110, 80}, {'8', 110, 76, 56}, {'9', 60, 40, 34},
        {'0', 16, 30, 50},
        {'h', 190, 220, 230}, {'s', 110, 150, 170}, {'S', 60, 90, 116},
        {'a', 190, 150, 100}, {'A', 120, 86, 56}, {0, 0, 0, 0}}},
};

static void set_col(const col_t *c)
{
    fa_lut[(uint8_t)c->c & 127] = RGB565(c->r, c->g, c->b);
}

void fa_set_player_colors(int form, int skin)
{
    /* fourrure o O y, pattes f F, crinière ou piques i I */
    static const col_t fur[SKIN_NB + 2][8] = {
        [SKIN_FOX]  = {{'o', 242, 130, 40}, {'O', 182, 78, 26}, {'y', 255, 190, 96},
                       {'f', 60, 36, 30}, {'F', 110, 66, 44}, {'i', 182, 78, 26}, {'I', 120, 50, 20}},
        [SKIN_LION] = {{'o', 240, 186, 84}, {'O', 186, 128, 48}, {'y', 255, 226, 150},
                       {'f', 186, 128, 48}, {'F', 232, 176, 80}, {'i', 176, 92, 34}, {'I', 112, 54, 22}},
        [SKIN_DINO] = {{'o', 104, 196, 84}, {'O', 52, 134, 58}, {'y', 214, 240, 160},
                       {'f', 40, 104, 48}, {'F', 84, 160, 72}, {'i', 255, 196, 60}, {'I', 214, 110, 30}},
        [SKIN_GOLD] = {{'o', 255, 208, 64}, {'O', 196, 140, 24}, {'y', 255, 246, 180},
                       {'f', 160, 110, 16}, {'F', 226, 176, 48}, {'i', 255, 255, 230}, {'I', 236, 200, 110}},
        /* renard grand (baie) : plus vif ; renard de feu : doré */
        [SKIN_NB]     = {{'o', 250, 140, 46}, {'O', 190, 84, 30}, {'y', 255, 204, 120},
                         {'f', 60, 36, 30}, {'F', 110, 66, 44}, {'i', 190, 84, 30}, {'I', 120, 50, 20}},
        [SKIN_NB + 1] = {{'o', 255, 196, 70}, {'O', 214, 120, 30}, {'y', 255, 236, 150},
                         {'f', 90, 50, 26}, {'F', 150, 90, 40}, {'i', 214, 120, 30}, {'I', 140, 70, 20}},
    };
    static const col_t scarf[3][2] = {
        {{'b', 70, 150, 255}, {'B', 34, 80, 180}},     /* petit : bleue */
        {{'b', 255, 70, 120}, {'B', 170, 24, 70}},     /* grand (baie) : couleur fraise */
        {{'b', 255, 120, 20}, {'B', 200, 30, 20}},     /* feu : flammes (animées au dessin) */
    };
    if (skin < 0 || skin >= SKIN_NB)
        skin = SKIN_FOX;
    int f = skin;
    if (skin == SKIN_FOX && form == FORM_BIG)
        f = SKIN_NB;
    else if (skin == SKIN_FOX && form == FORM_FIRE)
        f = SKIN_NB + 1;
    for (int i = 0; i < 7; i++)
        set_col(&fur[f][i]);
    int s = form == FORM_FIRE ? 2 : form == FORM_BIG ? 1 : 0;
    set_col(&scarf[s][0]);
    set_col(&scarf[s][1]);
}

/* Teinte 0..359, saturation et luminosité données par les bornes lo..hi */
uint16_t fa_hue(int hue, int lo, int hi)
{
    hue %= 360;
    if (hue < 0)
        hue += 360;
    int f = (hue % 60) * (hi - lo) / 60;
    int r, g, b;
    switch (hue / 60)
    {
        case 0:  r = hi;     g = lo + f; b = lo;     break;
        case 1:  r = hi - f; g = hi;     b = lo;     break;
        case 2:  r = lo;     g = hi;     b = lo + f; break;
        case 3:  r = lo;     g = hi - f; b = hi;     break;
        case 4:  r = lo + f; g = lo;     b = hi;     break;
        default: r = hi;     g = lo;     b = hi - f; break;
    }
    return RGB565(r, g, b);
}

void fa_set_player_rainbow(int hue)
{
    fa_lut['o'] = fa_hue(hue, 90, 255);
    fa_lut['O'] = fa_hue(hue, 30, 170);
    fa_lut['y'] = fa_hue(hue, 190, 255);
    fa_lut['b'] = fa_hue(hue + 180, 120, 255);
    fa_lut['B'] = fa_hue(hue + 180, 40, 170);
}

void fa_set_theme(int theme)
{
    for (unsigned i = 0; i < sizeof fixed_cols / sizeof fixed_cols[0]; i++)
        set_col(&fixed_cols[i]);
    for (int i = 0; i < 16 && theme_cols[theme].c[i].c; i++)
        set_col(&theme_cols[theme].c[i]);
    fa_set_player_colors(FORM_SMALL, SKIN_FOX);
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

/* ---- Filou et ses costumes ------------------------------------------------------- */
/* Généré : corps + jambes. Couleurs propres au joueur (fa_set_player_colors) :
 * o O y fourrure, b B écharpe, f F pattes, i I crinière ou piques. */

#define SL_STAND \
    "....kOooooooOk.." \
    "....kOOk..kOOk.." \
    "....kfFk..kfFk.." \
    "....kfFk..kfFk.." \
    "....kffFk.kffFk." \
    "....kkkkk.kkkkk."

#define SL_RUN1 \
    "....kOooooooOk.." \
    "...kOOk...kOOk.." \
    "..kfFk.....kfFk." \
    ".kfFk.......kfFk" \
    "kffk........kffk" \
    "kkk.........kkkk"

#define SL_RUN2 \
    "....kOooooooOk.." \
    "......kOOOOk...." \
    "......kfFkFk...." \
    ".....kfFkkfFk..." \
    ".....kffk.kffFk." \
    ".....kkk..kkkkk."

#define SL_RUN3 \
    "....kOooooooOk.." \
    "....kOOk.kOOk..." \
    "...kfFk...kfFk.." \
    "..kfFk.....kfFk." \
    "..kffk.....kffFk" \
    "..kkk......kkkkk"

#define SL_JUMP \
    "....kOooooooOk.." \
    "...kOOk..kOOOOk." \
    "..kfFk...kfFFFk." \
    ".kfFk.....kkkkk." \
    ".kffk..........." \
    ".kkk............"

#define BL_STAND \
    ".....kOOk.kOOk.." \
    ".....kOOk.kOOk.." \
    ".....kfFk.kfFk.." \
    ".....kfFk.kfFk.." \
    ".....kffFkkffFk." \
    ".....kkkkkkkkkk."

#define BL_RUN1 \
    ".....kOOk..kOOk." \
    "....kOOk....kOOk" \
    "...kfFk.....kfFk" \
    "..kfFk......kfFk" \
    ".kffk.......kffk" \
    ".kkk........kkkk"

#define BL_RUN2 \
    "......kOOOOk...." \
    "......kOOkOk...." \
    "......kfFkFk...." \
    ".....kfFk.kfk..." \
    ".....kffk.kffFk." \
    ".....kkk..kkkkk."

#define BL_RUN3 \
    ".....kOOk.kOOk.." \
    ".....kOOk..kOOk." \
    "....kfFk...kfFk." \
    "...kfFk.....kfFk" \
    "...kffk.....kffk" \
    "...kkk......kkkk"

#define BL_JUMP \
    ".....kOOk.kOOOk." \
    "....kOOk..kOOOOk" \
    "...kfFk...kfFFFk" \
    "..kfFk.....kkkk." \
    "..kffk.........." \
    "..kkk..........."

#define BLANK6 \
    "................" \
    "................" \
    "................" \
    "................" \
    "................" \
    "................"

#define FOX_S \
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

#define FOX_B \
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

#define FOX_BT \
    "..........k...k." \
    ".........kok.kok" \
    ".........kOoooOk" \
    "........kyooook." \
    "........koookokk" \
    "........kooowwwk" \
    ".........kowwkzZ" \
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

#define LION_S \
    ".....kkkkkkk...." \
    "....kIiiiiiIk..." \
    "...kIiiyoooiIk.." \
    "...kiiyookooik.." \
    "...kiiyooooowwk." \
    "...kIiiyoowwwkk." \
    "kk..kIiiiiIkk..." \
    "kIk.kBbbbbbbBk.." \
    "kIkkkooooowwok.." \
    ".kOOoooooowwwok." \
    "....kOoooooowok." \
    "....kkOooooOOk.."

#define LION_B \
    ".....kkkkkkk...." \
    "....kIiiiiiIk..." \
    "...kIiiyoooiIk.." \
    "..kIiiyookooik.." \
    "..kiiiyooooowwk." \
    "..kIiiiyoowwwkk." \
    "...kIiiiiiiIk..." \
    "....kIiiiIIk...." \
    ".....BbbbbbbBk.." \
    "...BbBkooowwok.." \
    "..Bb.koooowwwok." \
    ".....kooooowwwok" \
    "....kyoooooowwok" \
    "kk..koooooooowok" \
    "kIk.koooooooooOk" \
    "kIIkkOOooooooOk." \
    ".kkOOOOOooooOk.." \
    "....kkkOOOOOk..."

#define LION_BT \
    ".....kkkkkkk...." \
    "....kIiiiiiIk..." \
    "...kIiiyoooiIk.." \
    "..kIiiyookooik.." \
    "..kiiiyooooowwkk" \
    "..kIiiiyoowwwkk." \
    "...kIiiiiiiIkkzZ" \
    "....kIiiiIIk...z" \
    ".....BbbbbbbBk.." \
    "...BbBkooowwok.." \
    "..Bb.koooowwwok." \
    ".....kooooowwwok" \
    "....kyoooooowwok" \
    "kk..koooooooowok" \
    "kIk.koooooooooOk" \
    "kIIkkOOooooooOk." \
    ".kkOOOOOooooOk.." \
    "....kkkOOOOOk..."

#define DINO_S \
    "........kkkkkk.." \
    ".......kooooook." \
    ".......kowkooook" \
    ".......koooooook" \
    "...k...kyyyyyyk." \
    "..kik..kkwkwkk.." \
    ".kiiikkooooyk..." \
    "kOkiBbbbbbbBk..." \
    "kOOkooooyyyok..." \
    ".kOOoooyyyyok..." \
    "..kkOoooyyyok..." \
    "....kkOOooOk...."

#define DINO_B \
    "........kkkkkk.." \
    ".......kooooook." \
    ".......kowkooook" \
    ".......koooooook" \
    ".......kooooooOk" \
    ".......kyyyyyyk." \
    "...k...kkwkwkk.." \
    "..kik.kooooyk..." \
    ".kiiikBbbbbbBk.." \
    "..kiBbkooyyyok.." \
    "..kiikoooyyyyok." \
    "...kikoooyyyyok." \
    "....koooooyyyok." \
    "k...kooooooyyok." \
    "kOk.kOoooooyyok." \
    "kOOkkOOooooooOk." \
    ".kOOOOOOooooOk.." \
    "..kkkkkOOOOOk..."

#define DINO_BT \
    "........kkkkkk.." \
    ".......kooooook." \
    ".......kowkooook" \
    ".......koooooook" \
    ".......kooooooOk" \
    ".......kyyyyyyk." \
    "...k...kkwkwkkzZ" \
    "..kik.kooooyk..z" \
    ".kiiikBbbbbbBk.." \
    "..kiBbkooyyyok.." \
    "..kiikoooyyyyok." \
    "...kikoooyyyyok." \
    "....koooooyyyok." \
    "k...kooooooyyok." \
    "kOk.kOoooooyyok." \
    "kOOkkOOooooooOk." \
    ".kOOOOOOooooOk.." \
    "..kkkkkOOOOOk..."

#define SMALL_SET(n) { \
    [PF_STAND] = {16, 18, n##_S SL_STAND}, \
    [PF_RUN1] = {16, 18, n##_S SL_RUN1}, \
    [PF_RUN2] = {16, 18, n##_S SL_RUN2}, \
    [PF_RUN3] = {16, 18, n##_S SL_RUN3}, \
    [PF_JUMP] = {16, 18, n##_S SL_JUMP}, \
    [PF_SKID] = {16, 18, n##_S SL_RUN1}, \
    [PF_CROUCH] = {16, 18, n##_S SL_STAND}, \
    [PF_THROW] = {16, 18, n##_S SL_STAND}, \
    [PF_DEAD] = {16, 18, n##_S SL_STAND}, \
}
#define BIG_SET(n) { \
    [PF_STAND] = {16, 24, n##_B BL_STAND}, \
    [PF_RUN1] = {16, 24, n##_B BL_RUN1}, \
    [PF_RUN2] = {16, 24, n##_B BL_RUN2}, \
    [PF_RUN3] = {16, 24, n##_B BL_RUN3}, \
    [PF_JUMP] = {16, 24, n##_B BL_JUMP}, \
    [PF_SKID] = {16, 24, n##_B BL_RUN1}, \
    [PF_THROW] = {16, 24, n##_BT BL_RUN2}, \
    [PF_DEAD] = {16, 24, n##_B BL_STAND}, \
    [PF_CROUCH] = {16, 24, BLANK6 n##_S SL_STAND}, \
}

/* [forme du costume][0 petit, 1 grand][dessin] ; le dino d'or reprend le dino */
static const art_t player_art[3][2][PF_NB] = {
    {SMALL_SET(FOX), BIG_SET(FOX)},
    {SMALL_SET(LION), BIG_SET(LION)},
    {SMALL_SET(DINO), BIG_SET(DINO)},
};

const art_t *fa_player(int skin, int big)
{
    static const uint8_t shape[SKIN_NB] = {0, 1, 2, 2};
    return player_art[shape[skin < SKIN_NB ? skin : 0]][big ? 1 : 0];
}

/* ---- Ennemis ---------------------------------------------------------------------- */

const art_t fa_slime[4] = {
    {24, 20,
     "........................"
     "........................"
     "........................"
     "........................"
     "........kkkkkkkk........"
     "......kkllllggggkk......"
     "....kklllllgggggggkk...."
     "...kllllwgggggggggggk..."
     "..kllllwlggggggggggggk.."
     ".klllggggwwwggwwwgggggk."
     ".klggggggwkwggwkwgggggk."
     ".kgggggggwkkggwkkgggggk."
     "kggggggggwwkggwwkgggGGGk"
     ".kggggggpggggggggpGGGGk."
     ".kgggglggggRwRRRGGGGGGk."
     ".kggggggggggRrRGlGGGGGk."
     "..kgggggggggGGGGGGGGGk.."
     "...kgggggggGGGGGGGGGk..."
     "....kkgggGGGGGGGGGkk...."
     "......kkGGGGGGGGkk......"},
    {24, 20,
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........kkkkkkkk........"
     ".....kkkllllggggkkk....."
     "...kklllllgggggggggkk..."
     "..klllllwggggggggggggk.."
     ".klllggwlgggggggggggggk."
     "kllggggggwwwggwwwggggggk"
     "kggggggggwkwggwkwggggggk"
     "gggggggggwkkggwkkggggGGG"
     "kggggggggwwkggwwkgGGGGGk"
     "kggggglgpgggggggGpGGGGGk"
     ".kgggggggggRwRRRlGGGGGk."
     "..kggggggggGRrRGGGGGGk.."
     "...kkggggGGGGGGGGGGkk..."
     ".....kkkGGGGGGGGkkk....."},
    {24, 20,
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "....kkkkkkkkkkkkkkkk...."
     "..kklllllgggggggggggkk.."
     ".klllgggwgggggggggggggk."
     "kggggggwkgkgggkgkggggggk"
     "kggggggggkgggggkggGGGGGk"
     ".kggggggkgkgggkGkGGGGGk."
     "..kkgglgggGGGGGGGGGGkk.."},
    {24, 20,
     "........................"
     "........................"
     ".........kkkkkk........."
     ".......kklllgggkk......."
     "......kllllggggggk......"
     ".....kllwlggggggggk....."
     "....kllwlggggggggggk...."
     "...klllgggggggggggggk..."
     "...klggggwwwggwwwgggk..."
     "..klgggggwkwggwkwggggk.."
     "..kggggggwkkggwkkgggGk.."
     "..kggggggwwkggwwkggGGk.."
     "..kgggggpggggggggpGGGk.."
     "..kggglggggRwRRRGGGGGk.."
     "...kggggggggRrRGlGGGk..."
     "...kgggggggggGGGGGGGk..."
     "....kgggggggGGGGGGGk...."
     ".....kggggGGGGGGGGk....."
     "......kggGGGGGGGGk......"
     ".......kkGGGGGGkk......."}};

const art_t fa_hedgehog[2] = {
    {24, 20,
     "........................"
     "........k..k............"
     ".....k.kWkkWk.k........."
     "....kWkkNkkNkkWk........"
     "...kkNkNNNNNNkNk........"
     "..kWNNNNNNNNNNNNk......."
     "..kNWNNnnnnnnNNNk......."
     ".kNNNnnnnnnnnnnnk......."
     ".kWNNNnnnnnnnnnnnk......"
     ".kNNNNnnnnnnnnnnnnkk...."
     "kNNNnnnnnnnnnnttwkttk..."
     "kNNNnnnnnnnnntttwktttkk."
     "knnnnnnnnnnntttttttttxxk"
     "knnnnnnnnnnntttttttttxk."
     "knnnnnnnnnnnttttttttttk."
     ".knnnnnnnnnNNttptttRRk.."
     "..knnnnnnNNNNNttttttk..."
     "...knnnnNNNNNNNNkkkk...."
     "....kkNNNNNNNNNNk......."
     ".....kNNNkkkkNNNk......."},
    {24, 20,
     "........................"
     "........k..k............"
     ".....k.kWkkWk.k........."
     "....kWkkNkkNkkWk........"
     "...kkNkNNNNNNkNk........"
     "..kWNNNNNNNNNNNNk......."
     "..kNWNNnnnnnnNNNk......."
     ".kNNNnnnnnnnnnnnk......."
     ".kWNNNnnnnnnnnnnnk......"
     ".kNNNNnnnnnnnnnnnnkk...."
     "kNNNnnnnnnnnnnttwkttk..."
     "kNNNnnnnnnnnntttwktttkk."
     "knnnnnnnnnnntttttttttxxk"
     "knnnnnnnnnnntttttttttxk."
     "knnnnnnnnnnnttttttttttk."
     ".knnnnnnnnnNNttptttRRk.."
     "..knnnnnnNNNNNttttttk..."
     "...knnnnNNNNNNNNkkkk...."
     "....kkkNNNNNNkkNNNk....."
     ".......kNNNkk.kNNNk....."}};

const art_t fa_bird[2] = {
    {24, 18,
     ".........k.............."
     "........kPk............."
     ".......kPRRk............"
     ".......kRRRkkk.........."
     "......kRRRRrrrk........."
     ".....krRRRRRrkkkk......."
     ".k..krRRRRRRrrwwrk......"
     "kPkkrrRRRRRRrrwkwrk....."
     "kPRRrrrrrrrrrrwwrrkkk..."
     ".kRRrrrrrrrrrrrrrRYYYk.."
     "..kRrrrrrttttttrRRqqqqk."
     "..kRrrrrttttttttRRkkkk.."
     "...krrrttttttttttRk....."
     "....krrrttttttttRk......"
     ".....krrrttttttRk......."
     "......kkRRRRRRkk........"
     "........kkkkkk.........."
     ".........kqkkqk........."},
    {24, 18,
     "........................"
     "........................"
     "........................"
     "........kkkkkk.........."
     "......kkrrrrrrk........."
     ".....krrrrrrrkkkk......."
     ".k..krrrrrrrrrwwrk......"
     "kPkkrrrrrrrrrrwkwrk....."
     "kPRRrrrrrrrrrrwwrrkkk..."
     ".kRRrrrrrrrrrrrrrRYYYk.."
     "..kRrrRRRRRRRttrRRqqqqk."
     "..kRrrRRRRRRRtttRRkkkk.."
     "...krrrRRRRRRttttRk....."
     "....krrRRRRRttttRk......"
     ".....krrRRRRtttRk......."
     "......kkPRRRRRkk........"
     "........kkkkkk.........."
     ".........kqkkqk........."}};

const art_t fa_bat[3] = {
    {24, 18,
     "...........kkk.........."
     "..........kVkVk........."
     ".........kmmvvk........."
     "........kmmvvvvk........"
     "........kmvvvvvk........"
     ".......kmmvvvvvvk......."
     ".......kmvvvvvvvk......."
     ".......kvvvvvvvvk......."
     ".......kvvvvvvvvk......."
     ".......kvvvvvvvVk......."
     ".......kvvvvvvVVk......."
     ".......kvvvvvVVVk......."
     ".......kvvYvVVYVk......."
     "........kvvvVVVk........"
     "........kvvVVVVk........"
     ".........kVVvVk........."
     "..........kkkk.........."
     "........................"},
    {24, 18,
     "........................"
     "........................"
     "k.........k...k........."
     "mkk......kVk.kVk......kk"
     "VVVkkk...kvkkkvk...kkkVV"
     "VVVmVVkkkmmvvvvkkkkVVmVV"
     "kVVVVVmVVmvvvvvkVVmVVVVV"
     ".kVVVVVVVvvvvvvvVVVVVVVk"
     "..kkkVVVVvvYvYvvVVVVkkk."
     ".....kkkVvvvvvVVVkkk...."
     ".......kvvvvvVVVk......."
     "........kvvwVwVk........"
     "........kvvVVVVk........"
     ".........kkkkkk........."
     "........................"
     "........................"
     "........................"
     "........................"},
    {24, 18,
     "........................"
     "........................"
     "..........k...k........."
     ".........kVk.kVk........"
     ".........kvkkkvk........"
     "........kmmvvvvk........"
     "........kmvvvvvk........"
     ".......kmvvvvvvvk......."
     ".....kkkvvvYvYvvkkkk...."
     ".kkkkVmVVvvvvvVVVVmVkkkk"
     "kVVmVVVVVvvvvVVVVVVVVmVV"
     "mVVVVVVVVvvwVwVkVVVVVVVV"
     "VVVVVVkkVvvVVVVkVkkVVVVV"
     "VkVkkk..kkkkkkk.k..kkkVk"
     "k.k...................k."
     "........................"
     "........................"
     "........................"}};

const art_t fa_beetle[3] = {
    {24, 20,
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "..........k............."
     ".....kkkkkckkkkk.......k"
     "....kcccccUuuuuuk..k..kY"
     "..kkccccuuUuuuuuukkYkkdk"
     ".kccccwuuuUuuucuuuudkdk."
     ".kccucuuuuUuuuuuuudddk.."
     "kcuuuuuuuuUuuuuuudddddk."
     "kuuuuuuuuuUuuuUuddddwwdk"
     "kuuuuuUuuuUuuuuuddddwkdk"
     "kuuuuuuuuuUuuuuUdddddddk"
     ".kuuuuuuuuUuuUUUUdddddk."
     ".kUUUUUUUUUUUUUUUUdddk.."
     "..kkUUUUUUUUUUUUUkkkk..."
     "...kdUUUUdUUUUdUk......."
     "..kdkkkkdkUkkdkk........"},
    {24, 20,
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "..........k............."
     ".....kkkkkckkkkk.......k"
     "....kcccccUuuuuuk..k..kY"
     "..kkccccuuUuuuuuukkYkkdk"
     ".kccccwuuuUuuucuuuudkdk."
     ".kccucuuuuUuuuuuuudddk.."
     "kcuuuuuuuuUuuuuuudddddk."
     "kuuuuuuuuuUuuuUuddddwwdk"
     "kuuuuuUuuuUuuuuuddddwkdk"
     "kuuuuuuuuuUuuuuUdddddddk"
     ".kuuuuuuuuUuuUUUUdddddk."
     ".kUUUUUUUUUUUUUUUUdddk.."
     "..kkUUUUUUUUUUUUUkkkk..."
     "....kdUUUUdUUUUdk......."
     ".....kdkkkUdkkkkdk......"},
    {24, 20,
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "........................"
     "..........k............."
     ".....kkkkkckkkkk........"
     "....kcccccUuuuuuk......."
     "..kkccccuuUuuuuuukk....."
     ".kccccwuuuUuuucuuuuk...."
     ".kccucuuuuUuuuuuuuuk...."
     "kcuuuuuuuuUuuuuuuuuuk..."
     "kuuuuuuuuuUuuuUuuuuUk..."
     "kuuuuuUuuuUuuuuuuUUUk..."
     "kuuuuuuuuuUuuuuUUUUUk..."
     ".kuuuuuuuuUuuUUUUUUk...."
     ".kUUUUUUUUUUUUUUUUUk...."
     "..kkUUUUUUUUUUUwkkk....."
     "....kUUUUUUUUUUUk......."}};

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
    [TI_QGIANT] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kmvvvvvvvvvvvvVk"
     "kvwvvvvvvvvvvwVk"
     "kvvvvvkkkkvvvvVk"
     "kvvvvkNnNnkvvvVk"
     "kvvvkNnNnNnkvvVk"
     "kvvvkkkkkkkkvvVk"
     "kvvvvkYYYqkvvvVk"
     "kvvvvkYwYqkvvvVk"
     "kvvvvkYYYqkvvvVk"
     "kvvvvvkqqkvvvvVk"
     "kvvvvvvkkvvvvvVk"
     "kvvvvvvvvvvvvvVk"
     "kvwvvvvvvvvvvwVk"
     "kVVVVVVVVVVVVVVk"
     "kkkkkkkkkkkkkkkk"},
    [TI_SWITCH] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kwwwwwwwwwwwwwWk"
     "kwrrrrrwwuuuuuWk"
     "kwrRRRrwwuUUUuWk"
     "kwrRwRrwwuUwUuWk"
     "kwrRRRrwwuUUUuWk"
     "kwrrrrrwwuuuuuWk"
     "kwwwwwwwwwwwwwWk"
     "kwwwkwwwwwwkwwWk"
     "kwwkkkkkkkkkkwWk"
     "kwkkwwwwwwwwkkWk"
     "kwwkkkkkkkkkkwWk"
     "kwwwkwwwwwwkwwWk"
     "kwwwwwwwwwwwwwWk"
     "kWWWWWWWWWWWWWWk"
     "kkkkkkkkkkkkkkkk"},
    [TI_RED_ON] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kwwrrrrrrrrrrrrR"
     "kwrrrrrrrrrrrrwR"
     "krrrrrrrrrrrrrrR"
     "krrrrrrrrrrrrrrR"
     "krrrrrrRRrrrrrrR"
     "krrrrrRrrRrrrrrR"
     "krrrrRrrrrRrrrrR"
     "krrrrRrrrrRrrrrR"
     "krrrrrRrrRrrrrrR"
     "krrrrrrRRrrrrrrR"
     "krrrrrrrrrrrrrrR"
     "krrrrrrrrrrrrrrR"
     "krwrrrrrrrrrrwrR"
     "kRRRRRRRRRRRRRRk"
     "kkkkkkkkkkkkkkkk"},
    [TI_RED_OFF] = {16, 16,
     "r.r.r.r.r.r.r.r."
     "...............r"
     "r..............."
     "...............r"
     "r..............."
     "...............r"
     "r..............."
     "...............r"
     "r..............."
     "...............r"
     "r..............."
     "...............r"
     "r..............."
     "...............r"
     "r..............."
     ".r.r.r.r.r.r.r.r"},
    [TI_BLUE_ON] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kccuuuuuuuuuuuuU"
     "kcuuuuuuuuuuuucU"
     "kuuuuuuuuuuuuuuU"
     "kuuuuuuuuuuuuuuU"
     "kuuuuuuUUuuuuuuU"
     "kuuuuuUuuUuuuuuU"
     "kuuuuUuuuuUuuuuU"
     "kuuuuUuuuuUuuuuU"
     "kuuuuuUuuUuuuuuU"
     "kuuuuuuUUuuuuuuU"
     "kuuuuuuuuuuuuuuU"
     "kuuuuuuuuuuuuuuU"
     "kucuuuuuuuuuucuU"
     "kUUUUUUUUUUUUUUk"
     "kkkkkkkkkkkkkkkk"},
    [TI_BLUE_OFF] = {16, 16,
     "u.u.u.u.u.u.u.u."
     "...............u"
     "u..............."
     "...............u"
     "u..............."
     "...............u"
     "u..............."
     "...............u"
     "u..............."
     "...............u"
     "u..............."
     "...............u"
     "u..............."
     "...............u"
     "u..............."
     ".u.u.u.u.u.u.u.u"},
    [TI_WARP] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kaaaaaaaaaaaaaAk"
     "kakkkkkkkkkkkkAk"
     "kakxxxxxxxxxxkAk"
     "kakxxxxxxxxxxkAk"
     "kaakkkkkkkkkkaAk"
     "kkAAAAAAAAAAAAkk"
     ".kNnNnnNnnNnNNk."
     ".knNnnNnnNnnNNk."
     ".kNnnNnnNnnNNNk."
     ".knNnnNnNnnnNNk."
     ".kNnnNnnNnnNNNk."
     ".knNnnNnnNnnNNk."
     ".kNnNnnNnnNnNNk."
     ".knNnnNnnNnnNNk."
     "kkkkkkkkkkkkkkkk"},
    [TI_GATE] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kSSSSSSSSSSSSSSk"
     "kkkkkkkkkkkkkkkk"
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     ".kWk..kWk..kWk.."
     "kkkkkkkkkkkkkkkk"
     "kSSSSSSSSSSSSSSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_PIPE_TL] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kGdddddddddddddd"
     "klwllggggggggggg"
     "klwllggggggggggg"
     "klwllggggggggggg"
     "klwllggggggggggg"
     "kkkkkkkkkkkkkkkk"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"},
    [TI_PIPE_TR] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "ddddddddddddddGk"
     "ggggggggggGGgGGk"
     "ggggggggggGGgGGk"
     "ggggggggggGGgGGk"
     "ggggggggggGGgGGk"
     "kkkkkkkkkkkkkkkk"
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."},
    [TI_PIPE_L] = {16, 16,
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"
     "..klwlgggggggggg"},
    [TI_PIPE_R] = {16, 16,
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."
     "gggggggggGgGGk.."},
    [TI_CANNON] = {16, 16,
     "................"
     "kkkkkkkkkkkkkkkk"
     "kxdDDDDDDDDDDdxk"
     "kxdDwwDDDDDDDdxk"
     "kxddDDDDDDDDddxk"
     "kxddddddddddddxk"
     "kxddddddddddddxk"
     "kxdddddddddddDxk"
     "kkkkkkkkkkkkkkkk"
     "..kssssssssssk.."
     "..kYYkkYYkkYYk.."
     "..kkYYkkYYkkYk.."
     "..kYkkYYkkYYkk.."
     "..kssssssssssk.."
     ".ksSSSSSSSSSSSk."
     "kkkkkkkkkkkkkkkk"},
    [TI_TRAMP] = {16, 16,
     "................"
     "kkkkkkkkkkkkkkkk"
     "kpwpwpwpwpwpwpwk"
     "kPPPPPPPPPPPPPPk"
     "kkkkkkkkkkkkkkkk"
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     "kkYkk......kkYkk"
     "kqqqk......kqqqk"},
    [TI_TRAMP_DOWN] = {16, 16,
     "................"
     "................"
     "................"
     "................"
     "kkk..........kkk"
     "kYkk........kkYk"
     "kYkpkkkkkkkkpkYk"
     ".kYkpwpwpwpwkYk."
     ".kYkkPPPPPPkkYk."
     ".kYk.kkkkkk.kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     ".kYk........kYk."
     "kkYkk......kkYkk"
     "kqqqk......kqqqk"},
    [TI_CLOUD] = {16, 16,
     "....DDDD..DDD..."
     "..DDwwwwDDwwwDD."
     ".DwwwwwwwwwwwwwD"
     "DwwwwwwwwwwwwwwD"
     "DwwwwwwwwwwwwwwD"
     "DWwwwwwwwwwwwwWD"
     ".DWWwwwWWwwwWWD."
     "..DDWWDDDWWWDD.."
     "....DD...DDD...."
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"},
    [TI_FCLOUD] = {16, 16,
     "....mmmm..mmm..."
     "..mmppppmmpppmm."
     ".mpwwppppppppppm"
     "mppppppppppppppm"
     "mppppppppppppppm"
     "mPppppppppppppPm"
     ".mPPpppPPpppPPm."
     "..mmPPmmmPPPmm.."
     "....mm...mmm...."
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"
     "................"},
    [TI_CRUMBLE] = {16, 16,
     "0000000000000000"
     "0777707777777770"
     "0788070788888780"
     "0788807888008780"
     "0788880788808780"
     "0000000000080000"
     "0777707777707770"
     "0788708888070780"
     "0788870880787780"
     "0788887008887780"
     "0000000000000000"
     "0777777707777770"
     "0788807770888780"
     "0788880788088780"
     "0999999099999990"
     "0000000000000000"},
    [TI_FAN0] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "khhhhhhhhhhhhhsk"
     "khkkkkkkkkkkkksk"
     "khwwddddddddwwsk"
     "khdwwddddddwwdsk"
     "khddwwddddwwddsk"
     "khdddwwddwwdddsk"
     "khddddwwwwddddsk"
     "khddddwwwwddddsk"
     "khdddwwddwwdddsk"
     "khddwwddddwwddsk"
     "khdwwddddddwwdsk"
     "khwwddddddddwwsk"
     "khkkkkkkkkkkkksk"
     "kSSSSSSSSSSSSSSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_FAN1] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "khhhhhhhhhhhhhsk"
     "khkkkkkkkkkkkksk"
     "khdddddwwdddddsk"
     "khdddddwwdddddsk"
     "khdddddwwdddddsk"
     "khdddddwwdddddsk"
     "khwwwwwwwwwwwwsk"
     "khwwwwwwwwwwwwsk"
     "khdddddwwdddddsk"
     "khdddddwwdddddsk"
     "khdddddwwdddddsk"
     "khdddddwwdddddsk"
     "khkkkkkkkkkkkksk"
     "kSSSSSSSSSSSSSSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_CONV0] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "YYdddddYYYdddddY"
     "YdddddYYYdddddYY"
     "dddddYYYdddddYYY"
     "ddddYYYdddddYYYd"
     "kkkkkkkkkkkkkkkk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "kssshssshssshssk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "ksshssshssshsssk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "kSSSSSSSSSSSSSSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_CONV1] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "dddddYYYdddddYYY"
     "ddddYYYdddddYYYd"
     "dddYYYdddddYYYdd"
     "ddYYYdddddYYYddd"
     "kkkkkkkkkkkkkkkk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "kssshssshssshssk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "ksshssshssshsssk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "kSSSSSSSSSSSSSSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_CONV2] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "dddYYYdddddYYYdd"
     "ddYYYdddddYYYddd"
     "dYYYdddddYYYdddd"
     "YYYdddddYYYddddd"
     "kkkkkkkkkkkkkkkk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "kssshssshssshssk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "ksshssshssshsssk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "kSSSSSSSSSSSSSSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_CONV3] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "dYYYdddddYYYdddd"
     "YYYdddddYYYddddd"
     "YYdddddYYYdddddY"
     "YdddddYYYdddddYY"
     "kkkkkkkkkkkkkkkk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "kssshssshssshssk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "ksshssshssshsssk"
     "kssssssssssssssk"
     "kssssssssssssssk"
     "kSSSSSSSSSSSSSSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_SPIKE_IN] = {16, 16,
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
     "................"
     "................"
     "kkkkkkkkkkkkkkkk"
     "ksSksSksSksSksSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_SPIKE_HALF] = {16, 16,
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
     ".k...k...k...k.."
     "kWk.kWk.kWk.kWk."
     "kWk.kWk.kWk.kWk."
     "kkkkkkkkkkkkkkkk"
     "ksSksSksSksSksSk"
     "kkkkkkkkkkkkkkkk"},
    [TI_BLINK_A] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kmmmmmmmmmmmmmmk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kmvvvvvvvvvvvvVk"
     "kVVVVVVVVVVVVVVk"
     "kkkkkkkkkkkkkkkk"},
    [TI_BLINK_A_OFF] = {16, 16,
     "v..v..v..v..v..v"
     "................"
     "................"
     "v..............v"
     "................"
     "................"
     "v..............v"
     "................"
     "................"
     "v..............v"
     "................"
     "................"
     "v..............v"
     "................"
     "................"
     "v..v..v..v..v..v"},
    [TI_BLINK_B] = {16, 16,
     "kkkkkkkkkkkkkkkk"
     "kwwwwwwwwwwwwwwk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kwccccccccccccCk"
     "kCCCCCCCCCCCCCCk"
     "kkkkkkkkkkkkkkkk"},
    [TI_BLINK_B_OFF] = {16, 16,
     "c..c..c..c..c..c"
     "................"
     "................"
     "c..............c"
     "................"
     "................"
     "c..............c"
     "................"
     "................"
     "c..............c"
     "................"
     "................"
     "c..............c"
     "................"
     "................"
     "c..c..c..c..c..c"},
    [TI_TRAMP_L] = {16, 16,
     "................"
     "kkkkkkkkkkkkkkkk"
     "kpwwppwwppwwppww"
     "kPPPPPPPPPPPPPPP"
     "kkkkkkkkkkkkkkkk"
     "k..Y....k....Y.."
     "k..k....Y....k.."
     "k..Y....k....Y.."
     "kkkkkkkkkkkkkkkk"
     "kYYYYYYYYYYYYYYY"
     "kkkkkkkkkkkkkkkk"
     ".kYk............"
     ".kYk............"
     ".kYk............"
     ".kYk............"
     ".kqqk..........."},
    [TI_TRAMP_L_DOWN] = {16, 16,
     "................"
     "................"
     "................"
     "................"
     "kkkkkkkkkkkkkkkk"
     "kpwwppwwppwwppww"
     "kPPPPPPPPPPPPPPP"
     "kkkkkkkkkkkkkkkk"
     "kkkkkkkkkkkkkkkk"
     "kYYYYYYYYYYYYYYY"
     "kkkkkkkkkkkkkkkk"
     ".kYk............"
     ".kYk............"
     ".kYk............"
     ".kYk............"
     ".kqqk..........."},
    [TI_TRAMP_M] = {16, 16,
     "................"
     "kkkkkkkkkkkkkkkk"
     "ppwwppwwppwwppww"
     "PPPPPPPPPPPPPPPP"
     "kkkkkkkkkkkkkkkk"
     "...Y....k....Y.."
     "...k....Y....k.."
     "...Y....k....Y.."
     "kkkkkkkkkkkkkkkk"
     "YYYYYYYYYYYYYYYY"
     "kkkkkkkkkkkkkkkk"
     "................"
     "................"
     "................"
     "................"
     "................"},
    [TI_TRAMP_M_DOWN] = {16, 16,
     "................"
     "................"
     "................"
     "................"
     "kkkkkkkkkkkkkkkk"
     "ppwwppwwppwwppww"
     "PPPPPPPPPPPPPPPP"
     "kkkkkkkkkkkkkkkk"
     "kkkkkkkkkkkkkkkk"
     "YYYYYYYYYYYYYYYY"
     "kkkkkkkkkkkkkkkk"
     "................"
     "................"
     "................"
     "................"
     "................"},
    [TI_TRAMP_R] = {16, 16,
     "................"
     "kkkkkkkkkkkkkkkk"
     "ppwwppwwppwwppwk"
     "PPPPPPPPPPPPPPPk"
     "kkkkkkkkkkkkkkkk"
     "...Y....k....Y.k"
     "...k....Y....k.k"
     "...Y....k....Y.k"
     "kkkkkkkkkkkkkkkk"
     "YYYYYYYYYYYYYYYk"
     "kkkkkkkkkkkkkkkk"
     "............kYk."
     "............kYk."
     "............kYk."
     "............kYk."
     "...........kqqk."},
    [TI_TRAMP_R_DOWN] = {16, 16,
     "................"
     "................"
     "................"
     "................"
     "kkkkkkkkkkkkkkkk"
     "ppwwppwwppwwppwk"
     "PPPPPPPPPPPPPPPk"
     "kkkkkkkkkkkkkkkk"
     "kkkkkkkkkkkkkkkk"
     "YYYYYYYYYYYYYYYk"
     "kkkkkkkkkkkkkkkk"
     "............kYk."
     "............kYk."
     "............kYk."
     "............kYk."
     "...........kqqk."},
};

/* ---- Ajouts : gland géant, étoiles, Baron Blaireau ------------------------------ */
const art_t fa_acorn = {16, 16,
     ".......NN......."
     "......kkkk......"
     "....kknNnNkk...."
     "...knNnNnNnNk..."
     "..knNnNnNnNnNk.."
     "..kNNNNNNNNNNk.."
     "..kkkkkkkkkkkk.."
     "...kQYYYYYYqk..."
     "...kYwYYYYYqk..."
     "...kYYYYYYYqk..."
     "...kYYYYYYqqk..."
     "....kYYYYYqk...."
     "....kqYYYqqk...."
     ".....kqqqqk....."
     "......kkkk......"
     "................"};
const art_t fa_star = {16, 16,
     ".......kk......."
     "......kQYk......"
     "......kQYk......"
     ".....kQQYYk....."
     "kkkkkkQwYYkkkkkk"
     "kQQQQQQwYYYYYYqk"
     ".kQQQQQQYYYYYqk."
     "..kQQQYYYYYYqk.."
     "...kQYYYYYYqk..."
     "...kQYYYYYYqk..."
     "..kQYYYqqYYYqk.."
     "..kQYYqkkqYYqk.."
     ".kQYqqk..kqqYqk."
     ".kQqkk....kkqqk."
     ".kkk........kkk."
     "................"};
const art_t fa_star_small = {8, 8,
     "...kk..."
     "..kYYk.."
     "kkYYYYkk"
     "kYYYYYYk"
     ".kYYYYk."
     ".kYkkYk."
     "kYk..kYk"
     "kk....kk"};
const art_t fa_boss[3] = {
    {32, 32,
     "................................"
     "................................"
     "..................k.k.k........."
     ".................kYkYkYk........"
     ".................kYYYYYk........"
     "................kkqqqqqkk......."
     "...............kxxwwwxxxxk......"
     "..............kxxwwwwwxxxxk....."
     "..............kxwwwwwwwxxxxk...."
     ".............kWxxwwwwwxxrxxk...."
     ".............kWxxxwwwxxxrrxxk..."
     ".............kWWxxxwxxxxxxxxxkk."
     "..............kWWxxwxxxxxxxxxxxk"
     "..............kWWWxwxxxxxxxxkkk."
     "...............kWWWxxxxxxxkk...."
     "........kkk.....kkWWWWWWWkk....."
     ".......kVvvkk..kDDkkkkkkkDk....."
     "......kVvvvvvkkDDDDDDDDDDDDk...."
     "......kVvvvvvvkDDDDdDDDDDDDDk..."
     ".....kVvvvvvvkDDDDDdDDDDDWWDDk.."
     ".....kVvvvvvvkDDDDdDDDDDWWWWkWk."
     ".....kVvvvvvkDDDDDdDDDDDWWWkWWk."
     ".....kVvvvvvkDDDDDdDDDDDDDDkkk.."
     "......kVvvvvkDDDDDDdDDDDDDDk...."
     "......kVVvvvkdDDDDDDdDDDDDdk...."
     ".......kVVVkkddDDDDDDDDDddk....."
     "........kkk..kddddddddddddk....."
     "..............kdddk..kdddk......"
     ".............kddddk..kddddk....."
     ".............kxxxxk...kxxxxk...."
     ".............kkkkk....kkkkk....."
     "................................"},
    {32, 32,
     "................................"
     "................................"
     "..................k.k.k........."
     ".................kYkYkYk........"
     ".................kYYYYYk........"
     "................kkqqqqqkk......."
     "...............kxxwwwxxxxk......"
     "..............kxxwwwwwxxxxk....."
     "..............kxwwwwwwwxxxxk...."
     ".............kWxxwwwwwxxrxxk...."
     ".............kWxxxwwwxxxrrxxk..."
     ".............kWWxxxwxxxxxxxxxkk."
     "..............kWWxxwxxxxxxxxxxxk"
     "..............kWWWxwxxxxxxxxkkk."
     "...............kWWWxxxxxxxkk...."
     "........kkk.....kkWWWWWWWkk....."
     ".......kVvvkk..kDDkkkkkkkDk....."
     "......kVvvvvvkkDDDDDDDDDDDDk...."
     "......kVvvvvvvkDDDDdDDDDDDDDk..."
     ".....kVvvvvvvkDDDDDdDDDDDWWDDk.."
     ".....kVvvvvvvkDDDDdDDDDDWWWWkWk."
     ".....kVvvvvvkDDDDDdDDDDDWWWkWWk."
     ".....kVvvvvvkDDDDDdDDDDDDDDkkk.."
     "......kVvvvvkDDDDDDdDDDDDDDk...."
     "......kVVvvvkdDDDDDDdDDDDDdk...."
     ".......kVVVkkddDDDDDDDDDddk....."
     "........kkk..kddddddddddddk....."
     "...............kdddkkdddk......."
     "...............kddddddddk......."
     "..............kxxxxkkxxxxk......"
     "..............kkkkk..kkkkk......"
     "................................"},
    {32, 32,
     "................................"
     "................................"
     "..................k.k.k........."
     ".................kYkYkYk........"
     ".................kYYYYYk........"
     "................kkqqqqqkk......."
     "...............kxxwwwxxxxk......"
     "..............kxxwwwwwxxxxk....."
     "..............kxwwwwwwwxxxxk...."
     ".............kWxxwwwwwxxwxxk...."
     ".............kWxxxwwwxxxwwxxk..."
     ".............kWWxxxwxxxxxxxxxkk."
     "..............kWWxxwxxxxxxxxxxxk"
     "..............kWWWxwxxxxxxxxkkk."
     "...............kWWWxxxxxxxkk...."
     "........kkk.....kkWWWWWWWkk....."
     ".......kVvvkk..kDDkkkkkkkDk....."
     "......kVvvvvvkkDDDDDDDDDDDDk...."
     "......kVvvvvvvkDDDDdDDDDDDDDk..."
     ".....kVvvvvvvkDDDDDdDDDDDWWDDk.."
     ".....kVvvvvvvkDDDDdDDDDDWWWWkWk."
     ".....kVvvvvvkDDDDDdDDDDDWWWkWWk."
     ".....kVvvvvvkDDDDDdDDDDDDDDkkk.."
     "......kVvvvvkDDDDDDdDDDDDDDk...."
     "......kVVvvvkdDDDDDDdDDDDDdk...."
     ".......kVVVkkddDDDDDDDDDddk....."
     "........kkk..kddddddddddddk....."
     "..............kdddk..kdddk......"
     ".............kddddk..kddddk....."
     ".............kxxxxk...kxxxxk...."
     ".............kkkkk....kkkkk....."
     "................................"},
};

/* ---- Ajouts : roquette, plante carnivore ---------------------------------------- */
const art_t fa_rocket = {16, 10,
     "..kkk..........."
     "..kRRkkkkkkkk..."
     "...kkdDDDDDDdkk."
     "..kkddDDDDwwkdrk"
     "kRRkddddddwkkdrk"
     "kRRkddddddwwwdrk"
     "..kkddddddddddrk"
     "...kkdddddddkkk."
     "..kRRkkkkkkkk..."
     "..kkk..........."};
const art_t fa_plant[2] = {
    {16, 24,
     "....kkkkkkkk...."
     "..kkrrrrrrrrkk.."
     ".krrwrrrrrwrrrk."
     ".krwwrrrrrrrwrk."
     "krrrrrrrrrrrrrrk"
     "kkwkwkwkwkwkwkkk"
     "kRRRRRRRRRRRRRRk"
     "kRRRRRRRRRRRRRRk"
     "kkwkwkwkwkwkwkkk"
     "krrrrwrrrrrwrrrk"
     ".krrrrrrrrrrrrk."
     "..kkkkkkkkkkkk.."
     ".......kgk......"
     ".......kgk......"
     "..kk...kgk...kk."
     ".kglk..kgk..klgk"
     "kgllgk.kgk.kgllk"
     "kgggggkkgkkggggk"
     ".kGGGGkkgkkGGGk."
     "..kkkk.kgk.kkkk."
     ".......kgk......"
     ".......kGk......"
     ".......kgk......"
     ".......kGk......"},
    {16, 24,
     "....kkkkkkkk...."
     "..kkrrrrrrrrkk.."
     ".krrwrrrrrwrrrk."
     ".krwwrrrrrrrwrk."
     "krrrrrrrrrrrrrrk"
     "krrrrrrrrrrrrrrk"
     "kkwkwkwkwkwkwkkk"
     "kwkwkwkwkwkwkwkk"
     "krrrrrrrrrrrrrrk"
     "krrrrwrrrrrwrrrk"
     ".krrrrrrrrrrrrk."
     "..kkkkkkkkkkkk.."
     ".......kgk......"
     ".......kgk......"
     "..kk...kgk...kk."
     ".kglk..kgk..klgk"
     "kgllgk.kgk.kgllk"
     "kgggggkkgkkggggk"
     ".kGGGGkkgkkGGGk."
     "..kkkk.kgk.kkkk."
     ".......kgk......"
     ".......kGk......"
     ".......kgk......"
     ".......kGk......"},
};

/* ---- Ajouts : écraseur, chaîne de feu, boule de lave, fantôme, grenouille, orage ---- */
const art_t fa_crusher[2] = {{24, 24,
     ".kkkkkkkkkkkkkkkkkkkkkk."
     "khhhhhhhhhhhhhhhhhhhhhhk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssskkkkksssskkkkksssSk"
     "khssswwwwwsssswwwwwsssSk"
     "khssswwkkwsssswkkwwsssSk"
     "khssswwkkwsssswkkwwsssSk"
     "khssswwkkwsssswkkwwsssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khsssskkkkkkkkkkkkssssSk"
     "khsssswkwkwkwkwkwkssssSk"
     "khsssskwkwkwkwkwkwssssSk"
     "khsssskkkkkkkkkkkkssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khSSSSSSSSSSSSSSSSSSSSSk"
     ".kkkkkkkkkkkkkkkkkkkkkk."},
{24, 24,
     ".kkkkkkkkkkkkkkkkkkkkkk."
     "khhhhhhhhhhhhhhhhhhhhhhk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssskksssssssssskksssSk"
     "khssskkkksssssskkkksssSk"
     "khssswwkkksssskkkwwsssSk"
     "khssswwkkksssskkkwwsssSk"
     "khssswwkkwsssswkkwwsssSk"
     "khssswwkkwsssswkkwwsssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khsssskkkkkkkkkkkkssssSk"
     "khsssswkwkwkwkwkwkssssSk"
     "khsssskwkwkwkwkwkwssssSk"
     "khsssskkkkkkkkkkkkssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khssssssssssssssssssssSk"
     "khSSSSSSSSSSSSSSSSSSSSSk"
     ".kkkkkkkkkkkkkkkkkkkkkk."}};
const art_t fa_flame[2] = {{8, 8,
     "..zzzz.."
     ".zYYYYz."
     "zYYwwYYz"
     "zYwwwwYz"
     "zYwwwwYz"
     "zYYwwYYz"
     ".zYYYYz."
     "..zzzz.."},
{8, 8,
     "...zz..."
     "..zYYz.."
     ".zYwwYz."
     "zYwwwwYz"
     "zYwwwwYz"
     ".zYwwYz."
     "..zYYz.."
     "...zz..."}};
const art_t fa_lavaball[2] = {{12, 12,
     "....zzzz...."
     "..zzYYYYzz.."
     ".zYYYYYYYYz."
     ".zYwwYYwwYz."
     "zYYwkYYwkYYz"
     "zYYYYYYYYYYz"
     "zYYYkkkkYYYz"
     "zYYYYYYYYYYz"
     ".zYYYYYYYYz."
     ".zZYYYYYYZz."
     "..zzZZZZzz.."
     "....zzzz...."},
{12, 12,
     "....YYYY...."
     "..YYzzzzYY.."
     ".YzzzzzzzzY."
     ".YzwwzzwwzY."
     "YzzwkzzwkzzY"
     "YzzzzzzzzzzY"
     "YzzzkkkkzzzY"
     "YzzzzzzzzzzY"
     ".YzzzzzzzzY."
     ".YZzzzzzzZY."
     "..YYZZZZYY.."
     "....YYYY...."}};
const art_t fa_ghost[2] = {{16, 16,
     "....kkkkkk......"
     "...kwwwwwwk....."
     "..kwwwwwwwwk...."
     ".kwwwwwwwwwwk..."
     ".kwwkwwwkwwwk..."
     ".kwwkwwwkwwwk..."
     ".kwwwwwwwwwwk..."
     ".kwwwkkkwwwwkk.."
     ".kwwwwwwwwwwwwk."
     ".kwwwwwwwwwwwk.."
     ".kWwwwwwwwwwk..."
     ".kWWwwwwwwwWk..."
     ".kWWWwWwwWWWk..."
     ".kWkWWkWWkWWk..."
     ".kk.kk.kk.kkk..."
     "................"},
{16, 16,
     "....kkkkkk......"
     "...kwwwwwwk....."
     "..kwwwwwwwwk...."
     ".kwwwwwwwwwwk..."
     ".kwwwwwwwwwwk..."
     ".kwkkwwwkkwwk..."
     ".kkwwkwkwwkwk..."
     ".kwwwwwwwwwwkk.."
     ".kwwwwwwwwwwwwk."
     ".kwwwwwwwwwwwk.."
     ".kWwwwwwwwwwk..."
     ".kWWwwwwwwwWk..."
     ".kWWWwWwwWWWk..."
     ".kWkWWkWWkWWk..."
     ".kk.kk.kk.kkk..."
     "................"}};
const art_t fa_frog[2] = {{16, 12,
     "..kkk....kkk...."
     ".kwkwk..kwkwk..."
     ".kwwwkkkkwwwk..."
     "kggggggggggggk.."
     "kgggggggggggggk."
     "kgkkkkgggggggk.."
     "kglllllgggggggk."
     "kglllllllggggGk."
     ".kllllllllgGGk.."
     "kkGGkkkkkGGkkk.."
     "kGGk.....kGGGk.."
     "kkkk.....kkkkk.."},
{16, 12,
     "..kkk....kkk...."
     ".kwkwk..kwkwk..."
     ".kwwwkkkkwwwk..."
     "kggggggggggggk.."
     "kgggggggggggggk."
     "kgkkkkgggggggk.."
     "kglllllgggggggk."
     "kglllllllggggGk."
     ".kllllllllgGGk.."
     "..kGGk...kGGk..."
     ".kGGk.....kGGk.."
     "kkk.........kkk."}};
const art_t fa_storm[2] = {{24, 16,
     "......kkkk.............."
     "....kkDDDDkk..kkkk......"
     "...kDDDDDDDDkkDDDDk....."
     "..kDDDDDDDDDDDDDDDDkk..."
     ".kDDDDDDDDDDDDDDDDDDDk.."
     ".kDDwwwDDDDDDDwwwDDDDk.."
     "kDDDwkwDDDDDDDwkwDDDDDk."
     "kDDDDDDDDDDDDDDDDDDDDDk."
     "kDDDDDDkkkkkkDDDDDDDDDk."
     "kdDDDDDDDDDDDDDDDDDDDdk."
     ".kddDDDDDDDDDDDDDDDddk.."
     "..kkddddddddddddddkk...."
     "....kkkkkkkkkkkkkk......"
     "........................"
     "........................"
     "........................"},
{24, 16,
     "......kkkk.............."
     "....kkddddkk..kkkk......"
     "...kddddddddkkddddk....."
     "..kddddddddddddddddkk..."
     ".kdddddddddddddddddddk.."
     ".kddwwwdddddddwwwddddk.."
     "kdddwkwdddddddwkwdddddk."
     "kdddddddddddddddddddddk."
     "kddddddkkkkkkdddddddddk."
     "kdddddddddddddddddddddk."
     ".kdddddddddddddddddddk.."
     "..kkddddddddddddddkk...."
     "....kkkkkkkkkkkkkk......"
     ".....Y.....Y......Y....."
     "......Y...Y......Y......"
     "........................"}};
const art_t fa_bolt = {8, 16,
     "...YY..."
     "..YwY..."
     "..YwY..."
     ".YwY...."
     ".YwY...."
     "YwwYYYY."
     "YYYYwwY."
     "...YwY.."
     "...YwY.."
     "..YwY..."
     "..YwY..."
     ".YwYYY.."
     ".YYwwY.."
     "...YwY.."
     "...YY..."
     "....Y..."};

/* ---- Océan : poisson (tourné vers la gauche), méduse ---- */
const art_t fa_fish[2] = {{20, 12,
     "......kkkk.........."
     "....kkYYYYkk....kk.."
     "..kkYYYYYYYYk..kYk.."
     ".kYYwkYYzYYYYkkYYk.."
     "kYYYkkYYzYYYYYYYYk.."
     "kYYYYYYYzYYYYYYYk..."
     "kzYYYYYYzYYYYYYYYk.."
     ".kzzYYYYzYYYYkkYYk.."
     "..kkzzzzzzzzk..kYk.."
     "....kkzzzzkk....kk.."
     "......kkkk.........."
     "...................."},
{20, 12,
     "......kkkk.........."
     "....kkYYYYkk........"
     "..kkYYYYYYYYk...kk.."
     ".kYYwkYYzYYYYkkkYk.."
     "kYYYkkYYzYYYYYYYYk.."
     "kYYYYYYYzYYYYYYYk..."
     "kzYYYYYYzYYYYYYYYk.."
     ".kzzYYYYzYYYYkkkYk.."
     "..kkzzzzzzzzk...kk.."
     "....kkzzzzkk........"
     "......kkkk.........."
     "...................."}};
const art_t fa_jelly[2] = {{16, 16,
     "....kkkkkkkk...."
     "..kkppppppppkk.."
     ".kppwwppppppppk."
     "kppwwppppppppppk"
     "kpppppppppppppPk"
     "kPPkPPkPPkPPkPPk"
     ".k.k.k..k.k.k.k."
     ".p.p.p..p.p.p.p."
     "..p.p..p..p.p.p."
     ".p..p..p.p..p.p."
     ".p.p...p.p.p..p."
     "..p.p..p..p.p.p."
     ".p..p.p..p..p..."
     "..p...p..p.p...."
     "..p..p....p....."
     "................"},
{16, 16,
     "................"
     "....kkkkkkkk...."
     "..kkppppppppkk.."
     ".kppwwppppppppk."
     "kppwwppppppppppk"
     "kPPkPPkPPkPPkPPk"
     ".k.k.k..k.k.k.k."
     "..p.p.p..p.p.p.."
     "..p.p.p..p.p.p.."
     "..p.p.p..p.p.p.."
     "...p.p..p.p.p..."
     "...p.p..p.p.p..."
     "...p..p.p..p...."
     "....p.p..p......"
     "....p....p......"
     "................"}};
