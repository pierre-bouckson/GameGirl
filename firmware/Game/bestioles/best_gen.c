/* Bestioles : sprites des bestioles, générés au lieu d'être dessinés.
 *
 * Chaque espèce a un gabarit (moitié gauche 12 x 24, rendue symétrique), une
 * graine et deux couleurs. La graine tire les cases incertaines ('?', 'A'),
 * le motif du pelage et une petite variation de teinte ; le stade
 * d'évolution ajoute les parties '1', 'h', '3', 'H', 'g'. Le résultat 24 x 24
 * est agrandi en 48 x 48 par scale2x (bords arrondis), puis ombré et cerné.
 *
 * Codes des gabarits :
 *   .  vide            #  corps            ?  corps une fois sur deux
 *   a  ventre          A  ventre ou corps  e  blanc de l'œil   p  pupille
 *   m  bouche          c  griffes / bec    1  corps au stade 2+
 *   3  corps au stade 3   h  corne au stade 2+   H  corne au stade 3
 *   g  lueur (couleur du type) au stade 3 */
#pragma GCC optimize("O3")

#include <string.h>
#include "best.h"

#define TW 12
#define TH 24

static const char tpl[P_COUNT][TH][TW + 1] = {
    [P_BLOB] = {
        "............",
        "............",
        "............",
        "............",
        "..........H.",
        "..........H.",
        "...........h",
        ".......?####",
        ".....?######",
        "....?#######",
        "...?########",
        "..?####ee###",
        "..#####ep###",
        ".?#####ep###",
        ".?##########",
        ".?########mm",
        "1?#######aaa",
        "1########aaa",
        ".?######aaaa",
        "..######aaaa",
        "..?#####aaaa",
        "...?#####aaa",
        "....?#######",
        "......?#####",
    },
    [P_BIPED] = {
        "............",
        "......H.....",
        ".......h....",
        "......?##...",
        ".....?####..",
        "......######",
        ".....#######",
        "....?#######",
        "....###ee###",
        "....###ep###",
        "....?######m",
        ".....#######",
        "......?#####",
        "...1?#######",
        "..1?###aaaaa",
        "..#?.##aaaaa",
        "..#..##aaaaa",
        "..c..##aaaaa",
        ".....#######",
        "......###...",
        "......###...",
        "......###...",
        ".....####...",
        ".....####...",
    },
    [P_QUAD] = {
        "............",
        "..H.........",
        "..hh........",
        "..?##.......",
        "...?##..####",
        "....########",
        "....########",
        "...?###ee###",
        "...?###ep###",
        "....#######a",
        "....?####aam",
        ".....###aaaa",
        "...?########",
        "..?#########",
        ".?##########",
        "1###########",
        "1?##A#######",
        "..##A###aaaa",
        "..###..##aaa",
        "..###..###..",
        "..###..###..",
        "..###..###..",
        ".?###..###..",
        ".cccc..ccc..",
    },
    [P_BIRD] = {
        "............",
        ".........H..",
        "..........h.",
        "........?##.",
        "........####",
        ".......#####",
        ".......##ee#",
        ".......##ep#",
        "........##cc",
        "........#ccc",
        "1......#####",
        "?1....######",
        "??#..#######",
        ".?###.###aaa",
        "..?####aaaaa",
        "...?###aaaaa",
        "....?##aaaaa",
        "......#aaaaa",
        ".......#aaaa",
        "........####",
        ".........c..",
        ".........c..",
        "........cc..",
        "............",
    },
    [P_BUG] = {
        "............",
        ".......?....",
        "11......?...",
        "111......#..",
        ".111......#.",
        "..111....###",
        "...11...####",
        "....1..eee##",
        ".......epe##",
        "........####",
        "....c...##mm",
        ".....c.#####",
        "......######",
        "...cc#####aa",
        "......##aaaa",
        ".....###aaaa",
        "..cc.###aaaa",
        "....####aaaa",
        "....?###aaaa",
        "...c.###aaaa",
        "..c..?##aaaa",
        "......###aaa",
        ".......#####",
        ".........?##",
    },
    [P_FISH] = {
        "............",
        "............",
        "..........H.",
        "..........h.",
        "........?###",
        "......######",
        ".....#######",
        "....##ee####",
        "...?##ep####",
        "...###ep####",
        "..?#########",
        "..##########",
        ".?###mmmmmmm",
        ".###aaaaaaaa",
        "?###aaaaaaaa",
        "1?##aaaaaaaa",
        "11?#aaaaaaaa",
        "1..##aaaaaaa",
        "....##aaaaaa",
        "....?##aaaaa",
        ".....?######",
        "....??##..##",
        "...?###.....",
        "............",
    },
    [P_SERPENT] = {
        "............",
        ".......H....",
        "........h...",
        ".......?####",
        "......######",
        "......#ee###",
        "......#ep###",
        ".......####m",
        "........####",
        ".........###",
        "..........##",
        ".........###",
        "......?#####",
        "....?###aaaa",
        "...#####aaaa",
        "..?###..aaaa",
        "..###...aaaa",
        "..?###aaaaaa",
        "...######aaa",
        ".?#######aaa",
        "?##aaa######",
        "##aaaa######",
        ".?##########",
        "...?########",
    },
    [P_GOLEM] = {
        "............",
        "............",
        "........H...",
        "........h...",
        ".......#####",
        "......######",
        "......#ee###",
        "......#ep###",
        "......######",
        "..?###?#mmmm",
        ".?##########",
        "1###########",
        "1###########",
        "1##?##aaaaaa",
        ".##?.#aaaaaa",
        ".##..#aaaaaa",
        ".##..#aaaaaa",
        ".cc..#######",
        ".....#######",
        ".....####...",
        ".....####...",
        "....?####...",
        "....#####...",
        "....#####...",
    },
    [P_GHOST] = {
        "............",
        ".........H..",
        "..........h.",
        "........?###",
        "......######",
        ".....#######",
        "....?#######",
        "....##ee####",
        "....##ep####",
        "....##ep####",
        "...?#####mmm",
        "...########m",
        "1.?#########",
        "11##########",
        ".1##AA######",
        "..##AA######",
        "..?#########",
        "...#########",
        "...?########",
        "....######.#",
        "....?#.##.##",
        "......#.?..#",
        "......?.....",
        "............",
    },
    [P_PLANT] = {
        "............",
        ".......AAA..",
        ".....?AAAAA.",
        "....AAA#####",
        "...AAA######",
        "...AA#######",
        "..?AA##ee###",
        "..AAA##ep###",
        "..?AA##ep###",
        "...AA#####mm",
        "...AAA######",
        "....AAA#####",
        ".....?AAAA##",
        "..........##",
        "....?##...##",
        "...?####..##",
        "..?######.##",
        "...?########",
        ".........###",
        "........####",
        "......?#####",
        ".....#######",
        "....?#######",
        "......?#####",
    },
    [P_BAT] = {
        "............",
        "........?...",
        "........#?..",
        "........##..",
        "........####",
        ".......#####",
        "?......#ee##",
        "#?.....#ep##",
        "##?....#####",
        "###?...###mm",
        "####?..#####",
        "#AAA#?######",
        "#AAAA#######",
        "?AAAAA##aaaa",
        ".?AAAA##aaaa",
        "..?AAA##aaaa",
        "...#.A#aaaaa",
        "..#..?#aaaaa",
        ".......#aaaa",
        "........####",
        "........c...",
        ".......c....",
        "............",
        "............",
    },
    [P_CRAB] = {
        "............",
        "............",
        "............",
        ".cc......H..",
        "c??c.....h..",
        "c..?....ee..",
        "?c..#...ep..",
        ".?##....#...",
        "..?#....#...",
        "...##.######",
        "....########",
        "...?########",
        "..?#########",
        "..##########",
        ".?#####aaaaa",
        ".######aaaaa",
        ".?#####aaaam",
        "..######aaaa",
        "...?########",
        "..?..?######",
        ".?..?...?...",
        "?..?...?....",
        "............",
        "............",
    },
    [P_DRAGON] = {
        "............",
        ".....H......",
        "......h.....",
        ".......h.###",
        "........####",
        ".......#####",
        "1......#ee##",
        "11.....#ep##",
        "111.....####",
        "1111...?##mm",
        "11111..#####",
        ".1111?######",
        "..11?#######",
        "...?####aaaa",
        "...#####aaaa",
        "..?####aaaaa",
        "..c.###aaaaa",
        "....####aaaa",
        "...?########",
        "..g?###..###",
        ".gg.###..###",
        "g...###..###",
        "....cccc....",
        "............",
    },
};

/* ---- Couleurs ------------------------------------------------------------ */

static const uint8_t base_rgb[C_COUNT][3] = {
    [C_RED] = { 220, 60, 50 },    [C_ORANGE] = { 240, 140, 40 }, [C_YELLOW] = { 245, 210, 60 },
    [C_LIME] = { 160, 220, 60 },  [C_GREEN] = { 70, 170, 80 },   [C_TEAL] = { 40, 150, 140 },
    [C_CYAN] = { 70, 200, 220 },  [C_BLUE] = { 60, 110, 220 },   [C_NAVY] = { 50, 60, 130 },
    [C_PURPLE] = { 140, 80, 200 },[C_PINK] = { 240, 130, 180 },  [C_BROWN] = { 140, 90, 50 },
    [C_TAN] = { 210, 170, 110 },  [C_GRAY] = { 140, 140, 150 },  [C_WHITE] = { 235, 235, 240 },
    [C_BLACK] = { 60, 55, 70 },   [C_CREAM] = { 245, 230, 190 }, [C_GOLD] = { 240, 190, 50 },
    [C_SKY] = { 140, 200, 250 },  [C_MINT] = { 150, 230, 190 },  [C_PLUM] = { 110, 50, 100 },
    [C_RUST] = { 180, 80, 40 },   [C_SLATE] = { 90, 110, 140 },  [C_ICE] = { 190, 235, 250 },
};

static int clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

static uint16_t shade(const int rgb[3], int mul, int add)
{
    return RGB565(clamp8(rgb[0] * mul / 16 + add), clamp8(rgb[1] * mul / 16 + add),
                  clamp8(rgb[2] * mul / 16 + add));
}

static uint32_t gseed;
static uint32_t grnd(void)
{
    gseed = gseed * 1103515245u + 12345u;
    return gseed >> 16;
}

/* ---- Génération ---------------------------------------------------------- */

enum { L_EMPTY, L_BODY, L_ACC, L_EYE, L_PUPIL, L_MOUTH, L_CLAW, L_HORN, L_GLOW };

static void generate(int sp, int back, uint8_t out[MON_PX * MON_PX], uint16_t pal[16])
{
    const species_t *s = &species[sp];
    uint8_t g[TH][TH];        /* 24 x 24 */
    uint8_t b[MON_PX][MON_PX];
    int stage = s->stage;

    gseed = s->seed * 2654435761u + s->plan * 40503u + 7;

    for (int y = 0; y < TH; y++)
        for (int x = 0; x < TW; x++)
        {
            char c = tpl[s->plan][y][x];
            uint8_t l = L_EMPTY;
            uint32_t r = grnd() & 255;
            switch (c)
            {
                case '#': l = L_BODY; break;
                case '?': l = r < 128 ? L_BODY : L_EMPTY; break;
                case 'a': l = L_ACC; break;
                case 'A': l = r < 128 ? L_ACC : L_BODY; break;
                case 'e': l = back ? L_BODY : L_EYE; break;
                case 'p': l = back ? L_BODY : L_PUPIL; break;
                case 'm': l = back ? L_BODY : L_MOUTH; break;
                case 'c': l = L_CLAW; break;
                case '1': l = stage >= 2 ? L_BODY : L_EMPTY; break;
                case '3': l = stage >= 3 ? L_BODY : L_EMPTY; break;
                case 'h': l = stage >= 2 ? L_HORN : L_EMPTY; break;
                case 'H': l = stage >= 3 ? L_HORN : L_EMPTY; break;
                case 'g': l = stage >= 3 ? L_GLOW : L_EMPTY; break;
                default: break;
            }
            /* de dos, le ventre ne se voit pas */
            if (back && l == L_ACC)
                l = L_BODY;
            g[y][x] = l;
            g[y][TH - 1 - x] = l;
        }

    /* scale2x (EPX) : 24 x 24 -> 48 x 48 */
    for (int y = 0; y < TH; y++)
        for (int x = 0; x < TH; x++)
        {
            uint8_t P = g[y][x];
            uint8_t A = y > 0 ? g[y - 1][x] : 0;
            uint8_t B = x < TH - 1 ? g[y][x + 1] : 0;
            uint8_t C = x > 0 ? g[y][x - 1] : 0;
            uint8_t D = y < TH - 1 ? g[y + 1][x] : 0;
            uint8_t e0 = P, e1 = P, e2 = P, e3 = P;
            if (C == A && C != D && A != B) e0 = A;
            if (A == B && A != C && B != D) e1 = B;
            if (D == C && D != B && C != A) e2 = C;
            if (B == D && B != A && D != C) e3 = D;
            b[2 * y][2 * x] = e0;
            b[2 * y][2 * x + 1] = e1;
            b[2 * y + 1][2 * x] = e2;
            b[2 * y + 1][2 * x + 1] = e3;
        }

    /* Palette */
    int c1[3], c2[3], tc[3];
    for (int i = 0; i < 3; i++)
    {
        int j = (int)(grnd() % 25) - 12;
        c1[i] = clamp8(base_rgb[s->color1][i] + j);
        c2[i] = clamp8(base_rgb[s->color2][i] + j / 2);
    }
    uint16_t t = type_color[s->type1];
    tc[0] = (t >> 8) & 0xF8; tc[1] = (t >> 3) & 0xFC; tc[2] = (t << 3) & 0xF8;

    pal[0] = 0;
    pal[1] = shade(c1, 5, 0);         /* contour */
    pal[2] = shade(c1, 11, 0);        /* corps ombré */
    pal[3] = shade(c1, 16, 0);        /* corps */
    pal[4] = shade(c1, 14, 50);       /* corps éclairé */
    pal[5] = shade(c2, 12, 0);
    pal[6] = shade(c2, 16, 0);
    pal[7] = shade(c2, 14, 45);
    pal[8] = RGB565(250, 250, 250);   /* œil */
    pal[9] = RGB565(25, 20, 40);      /* pupille */
    pal[10] = RGB565(120, 30, 40);    /* bouche */
    pal[11] = stage >= 3 ? RGB565(250, 220, 90) : RGB565(240, 235, 215);   /* cornes */
    pal[12] = stage >= 3 ? RGB565(190, 140, 40) : RGB565(170, 160, 140);
    pal[13] = shade(tc, 16, 30);      /* lueur */
    pal[14] = shade(c1, 12, 20);      /* motif */
    pal[15] = shade(c2, 10, 10);

    int pattern = s->seed % 4;   /* 0 uni, 1 taches, 2 rayures, 3 dégradé */

    for (int y = 0; y < MON_PX; y++)
        for (int x = 0; x < MON_PX; x++)
        {
            uint8_t l = b[y][x];
            uint8_t up = y > 0 ? b[y - 1][x] : 0;
            uint8_t dn = y < MON_PX - 1 ? b[y + 1][x] : 0;
            uint8_t lf = x > 0 ? b[y][x - 1] : 0;
            uint8_t rt = x < MON_PX - 1 ? b[y][x + 1] : 0;
            uint8_t o = 0;
            switch (l)
            {
                case L_EMPTY:
                    o = (up || dn || lf || rt) ? 1 : 0;
                    break;
                case L_BODY:
                    if (!up || !lf) o = 4;
                    else if (!dn || !rt) o = 2;
                    else
                    {
                        o = 3;
                        if (pattern == 1 && (((x / 6) * 7 + (y / 6) * 13 + s->seed) % 5) == 0 &&
                            (x % 6) > 1 && (y % 6) > 1)
                            o = 14;
                        else if (pattern == 2 && ((y / 4) % 3) == 0)
                            o = 14;
                        else if (pattern == 3 && y > 30)
                            o = 2;
                    }
                    break;
                case L_ACC:
                    if (!up) o = 7;
                    else if (!dn || !rt || dn == L_BODY) o = 5;
                    else o = 6;
                    break;
                case L_EYE:
                    o = 8;
                    break;
                case L_PUPIL:
                    o = 9;   /* le reflet est ajouté après le contour */
                    break;
                case L_MOUTH: o = 10; break;
                case L_CLAW: o = up == L_CLAW ? 12 : 11; break;
                case L_HORN: o = dn == L_HORN ? 11 : 12; break;
                case L_GLOW: o = 13; break;
            }
            out[y * MON_PX + x] = o;
        }

    /* Reflet dans la pupille : premier pixel de pupille de chaque œil */
    if (!back)
        for (int y = 1; y < MON_PX; y++)
            for (int x = 1; x < MON_PX / 2; x++)
                if (out[y * MON_PX + x] == 9 && out[(y - 1) * MON_PX + x] == 8 &&
                    out[y * MON_PX + x - 1] == 8)
                {
                    out[(y - 1) * MON_PX + x] = 8;
                    out[y * MON_PX + x] = 8;   /* éclat blanc */
                    out[y * MON_PX + MON_PX - 1 - x] = 8;
                    y = MON_PX;   /* une fois */
                    break;
                }
}

/* ---- Cache --------------------------------------------------------------- */

#define SLOTS 8
static uint8_t cache_px[SLOTS][MON_PX * MON_PX] CCM_BSS;
static uint16_t cache_pal[SLOTS][16];
static uint8_t cache_sp[SLOTS], cache_back[SLOTS];
static uint32_t cache_use[SLOTS], use_clock;

const uint8_t *mon_sprite(int sp, int back, const uint16_t **pal)
{
    int lru = 0;
    for (int i = 0; i < SLOTS; i++)
    {
        if (cache_use[i] && cache_sp[i] == sp && cache_back[i] == back)
        {
            cache_use[i] = ++use_clock;
            *pal = cache_pal[i];
            return cache_px[i];
        }
        if (cache_use[i] < cache_use[lru])
            lru = i;
    }
    generate(sp, back, cache_px[lru], cache_pal[lru]);
    cache_sp[lru] = sp;
    cache_back[lru] = back;
    cache_use[lru] = ++use_clock;
    *pal = cache_pal[lru];
    return cache_px[lru];
}

int mon_draw_size(int sp, int size)
{
    static const uint8_t pct[4] = { 100, 70, 85, 100 };
    int st = species[sp].stage;
    int sz = size * pct[st & 3] / 100;
    if (species[sp].catch_rate <= 3)
        sz = size * 112 / 100;   /* légendaires */
    return sz & ~1;
}

void mon_draw(int sp, int back, int cx, int by, int size, int flip, uint16_t fog_color, uint32_t fog)
{
    const uint16_t *pal;
    const uint8_t *px = mon_sprite(sp, back, &pal);
    int sz = mon_draw_size(sp, size);
    gfx_sprite(px, MON_PX, MON_PX, cx - sz / 2, by - sz, sz, sz, flip, pal, fog_color, fog);
}
