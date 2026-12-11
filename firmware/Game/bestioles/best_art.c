/* Bestioles : graphismes du monde (tuiles, personnages, objets).
 *
 * Les tuiles sont rendues une fois par art_init() dans un cache RGB565 en
 * SDRAM (4 images d'animation chacune) : un fond procédural (herbe, sable,
 * eau...) recouvert d'un dessin en caractères ('.' = fond visible). */
#pragma GCC optimize("O3")

#include <string.h>
#include "best.h"

/* ---- Couleurs par caractère --------------------------------------------- */

uint16_t art_lut[128];

static void lut_init(void)
{
    static const struct { char c; uint8_t r, g, b; } cols[] = {
        { 'g', 104, 192, 88 },  { 'G', 64, 148, 64 },   { 'l', 156, 222, 112 },
        { 'd', 222, 196, 138 }, { 'D', 186, 154, 100 }, { 'b', 152, 98, 52 },  { 'B', 98, 62, 36 },
        { 'w', 72, 142, 230 },  { 'W', 160, 210, 250 }, { 'n', 44, 92, 182 },
        { 't', 44, 132, 64 },   { 'T', 22, 84, 44 },    { 'L', 96, 184, 92 },
        { 's', 242, 222, 164 }, { 'S', 212, 186, 122 },
        { 'r', 212, 72, 62 },   { 'R', 150, 40, 42 },   { 'u', 72, 112, 204 }, { 'U', 42, 70, 142 },
        { 'c', 246, 236, 212 }, { 'C', 206, 190, 164 },
        { 'k', 32, 30, 42 },    { 'K', 72, 72, 84 },    { 'x', 152, 152, 164 }, { 'X', 204, 204, 214 },
        { 'y', 250, 222, 82 },  { 'Y', 200, 160, 40 },  { 'o', 242, 142, 42 }, { 'p', 246, 132, 172 },
        { 'v', 252, 252, 252 }, { 'i', 204, 240, 255 }, { 'I', 150, 200, 232 },
        { 'e', 240, 246, 252 }, { 'E', 200, 214, 236 },
        { 'm', 242, 92, 32 },   { 'M', 255, 204, 64 },  { 'h', 92, 62, 62 },   { 'H', 60, 40, 46 },
        { 'f', 212, 172, 122 }, { 'F', 180, 140, 96 },
        { 'q', 252, 252, 255 }, { 'Q', 212, 222, 242 },
        { 'z', 122, 82, 162 },  { 'Z', 70, 46, 100 },
        { 'a', 152, 212, 242 }, { 'A', 92, 150, 202 },
        { 'j', 204, 202, 124 }, { 'J', 170, 170, 92 },
        { '1', 230, 60, 60 },   { '2', 60, 200, 90 },   { '3', 80, 120, 240 }, { '4', 250, 200, 40 },
    };
    for (unsigned i = 0; i < sizeof cols / sizeof cols[0]; i++)
        art_lut[(int)cols[i].c] = RGB565(cols[i].r, cols[i].g, cols[i].b);
}

/* Dessin en caractères, '.' transparent, agrandi scale fois */
void art_char(const char *art, int w, int h, int x, int y, int scale, int flip, const uint16_t *lut)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
        {
            char c = art[j * w + (flip ? w - 1 - i : i)];
            if (c == '.' || c == ' ')
                continue;
            int px = x + i * scale, py = y + j * scale;
            if (scale == 1)
            {
                if ((unsigned)px < GFX_W && (unsigned)py < GFX_H)
                    gfx_fb[py][px] = lut[(int)c];
            }
            else
                gfx_fill(px, py, scale, scale, lut[(int)c]);
        }
}

/* ---- Tuiles -------------------------------------------------------------- */

enum { PB_GRASS, PB_SAND, PB_PATH, PB_WATER, PB_CAVE, PB_SNOW, PB_ICE, PB_LAVA, PB_VOLC,
       PB_FLOOR, PB_DOJO, PB_CLOUD, PB_TOWER, PB_VOID, PB_GRAVEL, PB_WALLIN, PB_CAVEWALL,
       PB_MOUNTAIN, PB_ROOF_R, PB_ROOF_U, PB_ROOF_I, PB_ROOF_S, PB_ROOF_D, PB_WALL, PB_TOWERWALL };

typedef struct {
    char c;
    uint8_t base;
    uint8_t solid;
    const char *art;     /* 16 x 16, ou NULL */
    const char *art2;    /* 2e image (animation), ou NULL */
} tile_def_t;

/* Dessins */
static const char A_TALL[] =
    "ggggGgggggggGggg" "gglGlGggglGlGggg" "glGGlGGgglGGlGGg" "lGGlGGlGlGGlGGlG"
    "GGlGGlGGGGlGGlGG" "GlGTlGTlGlGTlGTl" "lGTGlTGlGlTGlTGl" "GTGGTGGTGTGGTGGT"
    "ggggGgggggggGggg" "gglGlGggglGlGggg" "glGGlGGgglGGlGGg" "lGGlGGlGlGGlGGlG"
    "GGlGGlGGGGlGGlGG" "GlGTlGTlGlGTlGTl" "lGTGlTGlGlTGlTGl" "GTGGTGGTGTGGTGGT";
static const char A_TREE[] =
    "....kkkkkkkk...." "..kkLLLtttttkk.." ".kLLLLttttttTtk." ".kLLttttttttTTk."
    "kLLtttttttttTTTk" "kttttttttttTTTTk" "kttLtttttttTTTTk" "ktLttttttTTTTTTk"
    ".kTTttttTTTTTTk." ".kTtTTTTTTTTTTk." "..kkTTTTTTTTkk.." "....kkkbbkkk...."
    "......kbBk......" "......kbBk......" ".....GkbBkG....." "....GGGGGGGG....";
static const char A_SNOWTREE[] =
    "....kkkkkkkk...." "..kkeeeeeeeekk.." ".keeeEeeeeeeEek." ".kEtteeeEeeTTEk."
    "keeeeEeeeeeTeeek" "kEtteeeeEeTTTTEk" "keEeeTteeeeeEeek" "ktTtEEeeeEeTTTTk"
    ".kTTttTEETTeTTk." ".kTtTTTTTTTTTTk." "..kkTTTTTTTTkk.." "....kkkbbkkk...."
    "......kbBk......" "......kbBk......" ".....EkbBkE....." "....EEEEEEEE....";
static const char A_PALM[] =
    "......kkkk......" "...kkLLLLLLkk..." ".kkLLtkkkktLLkk." "kLLtkk.bb.kktLLk"
    "kLtk...bB...ktLk" ".kk....bB....kk." "......kbBk......" "......kbBk......"
    ".......bBk......" ".......kbBk....." ".......kbBk....." "........bBk....."
    "........kbBk...." "........kbBk...." ".......SSSSSS..." "......SSSSSSSS..";
static const char A_SMALLTREE[] =
    "................" "......kkkk......" "....kkLLttkk...." "...kLLtttttTk..."
    "..kLLtttttTTTk.." "..kLttttttTTTk.." "..kttttttTTTTk.." "..ktTttTTTTTTk.."
    "...kTTTTTTTTk..." "....kkTTTTkk...." "......kbBk......" "......kbBk......"
    ".....kkbBkk....." "....kGGGGGGk...." "................" "................";
static const char A_CRACKROCK[] =
    "................" "....kkkkkkkk...." "...kXXXXxxxxk..." "..kXXXkxxxxxxk.."
    ".kXXxxxkxxxxxxk." ".kXxxxxkkxxxxKk." "kXxxxxxxxkxxxKKk" "kXxxxxxxkxxxxxKk"
    "kxxxxxxkxxxxxKKk" "kxxxxxxkxxxxKKKk" "kxxxxxxxkxxxxKKk" ".kxxxxxxxkxxKKk."
    ".kKxxxxxxkxKKKk." "..kKKKKKKKKKKk.." "...kkkkkkkkkk..." "................";
static const char A_BOULDER[] =
    "................" "................" ".....kkkkkk....." "...kkXXXXxxkk..."
    "..kXXXXXxxxxxk.." ".kXXXxxxxxxxxKk." ".kXxxxxxxxxxxKk." "kXxxxxxxxxxxxKKk"
    "kxxxxxxxxxxxKKKk" "kxxxxxxxxxxxKKKk" "kxxxxxxxxxxKKKKk" ".kxxxxxxxxKKKKk."
    ".kKxxxxxKKKKKKk." "..kkKKKKKKKKkk.." "....kkkkkkkk...." "................";
static const char A_FLOWER1[] =
    "................" "..vv........p..." ".vyyv......ppp.." "..vv........p..."
    "...G....G......G" "...........vv..." "..........vyyv.." "..p........vv..."
    ".ppp.........G.." "..p....l........" "..G.......p....." "..........ppp..." "....vv.....p...."
    "...vyyv....G...." "....vv.........." ".....G..........";
static const char A_FLOWER2[] =
    "................" "...vv........p.." "..vyyv......ppp." "...vv........p.."
    "....G....G.....G" "............vv.." "...........vyyv." "...p........vv.."
    "..ppp.........G." "...p....l......." "...G.......p...." "...........ppp.." ".....vv.....p..."
    "....vyyv....G..." ".....vv........." "......G.........";
static const char A_FENCE[] =
    "................" "................" "..kk........kk.." ".kccK......kccK."
    "kkccKkkkkkkkccKk" "kcccccccccccccck" "kCCCCCCCCCCCCCCk" "kkccKkkkkkkkccKk"
    ".kccK......kccK." "kkccKkkkkkkkccKk" "kcccccccccccccck" "kCCCCCCCCCCCCCCk"
    "kkccKkkkkkkkccKk" ".kccK......kccK." ".kCCK......kCCK." "..kk........kk..";
static const char A_WINDOW[] =
    "kkkkkkkkkkkkkkkk" "cccccccccccccccc" "cc.kkkkkkkkkk.cc" "cc.kaaaakaaaak.c"
    "cc.kaWaakaWaak.c" "cc.kaaaakaaaak.c" "cc.kkkkkkkkkkk.c" "cc.kaaaakaaaak.c"
    "cc.kAaaakAaaak.c" "cc.kkkkkkkkkkk.c" "cc.CCCCCCCCCCC.c" "cccccccccccccccc"
    "CCCCCCCCCCCCCCCC" "cccccccccccccccc" "cccccccccccccccc" "CCCCCCCCCCCCCCCC";
static const char A_DOOR[] =
    "kkkkkkkkkkkkkkkk" "ccckkkkkkkkkkccc" "cckbbbbbbbbbbkcc" "cckbBBBBBBBBbkcc"
    "cckbBbbbbbbBbkcc" "cckbBbbbbbbBbkcc" "cckbBbbbbbbBbkcc" "cckbBBBBBBBBbkcc"
    "cckbbbbbbbbybkcc" "cckbBBBBBBBBbkcc" "cckbBbbbbbbBbkcc" "cckbBbbbbbbBbkcc"
    "cckbBbbbbbbBbkcc" "cckbBBBBBBBBbkcc" "cckbbbbbbbbbbkcc" "CCkkkkkkkkkkkkCC";
static const char A_SIGN[] =
    "................" "................" ".kkkkkkkkkkkkkk." "kbbbbbbbbbbbbbbk"
    "kbffffffffffffbk" "kbfBBBfBBfBBBfbk" "kbffffffffffffbk" "kbfBBfBBBBfBBfbk"
    "kbffffffffffffbk" "kBBBBBBBBBBBBBBk" ".kkkkkkbbkkkkkk." "......kbBk......"
    "......kbBk......" "......kbBk......" ".....GkbBkG....." "................";
static const char A_LEDGE[] =
    "................" "................" "................" "................"
    "................" "................" "................" "................"
    "GGGGGGGGGGGGGGGG" "lllllllllllllll." "DDDDDDDDDDDDDDDD" "DdDDDdDDDDdDDDdD"
    "BBBBBBBBBBBBBBBB" "................" "................" "................";
static const char A_BRIDGE[] =
    "kkkkkkkkkkkkkkkk" "BbbbbbbbbbbbbbbB" "fffffffffffffffF" "FFFFFFFFFFFFFFFF"
    "kkkkkkkkkkkkkkkk" "ffffffffffffffff" "fffffffffffffffF" "FFFFFFFFFFFFFFFF"
    "kkkkkkkkkkkkkkkk" "ffffffffffffffff" "fffffffffffffffF" "FFFFFFFFFFFFFFFF"
    "kkkkkkkkkkkkkkkk" "BbbbbbbbbbbbbbbB" "BBBBBBBBBBBBBBBB" "kkkkkkkkkkkkkkkk";
static const char A_STAIRS[] =
    "kkkkkkkkkkkkkkkk" "kHHHHHHHHHHHHHHk" "kkkkkkkkkkkkkkkk" "kKKKKKKKKKKKKKKk"
    "kxxxxxxxxxxxxxxk" "kkkkkkkkkkkkkkkk" "kKKKKKKKKKKKKKKk" "kxxxxxxxxxxxxxxk"
    "kXXXXXXXXXXXXXXk" "kkkkkkkkkkkkkkkk" "kKKKKKKKKKKKKKKk" "kxxxxxxxxxxxxxxk"
    "kXXXXXXXXXXXXXXk" "kkkkkkkkkkkkkkkk" "kXXXXXXXXXXXXXXk" "kXXXXXXXXXXXXXXk";
static const char A_CAVEDOOR[] =
    "................" "....kkkkkkkk...." "..kkHHHHHHHHkk.." ".kHHHHkkkkHHHHk."
    ".kHHkkkkkkkkHHk." "kHHkkkkkkkkkkHHk" "kHkkkkkkkkkkkkHk" "kHkkkkkkkkkkkkHk"
    "kHkkkkkkkkkkkkHk" "kHkkkkkkkkkkkkHk" "kHkkkkkkkkkkkkHk" "kHkkkkkkkkkkkkHk"
    "kHkkkkkkkkkkkkHk" "kHkkkkkkkkkkkkHk" "kHkkkkkkkkkkkkHk" "kKkkkkkkkkkkkkKk";
static const char A_MAT[] =
    "................" "................" "................" "................"
    "................" "................" "................" "................"
    "..kkkkkkkkkkkk.." "..k1111111111k.." "..k1rrrrrrrr1k.." "..k1rRRRRRRr1k.."
    "..k1rrrrrrrr1k.." "..k1111111111k.." "..kkkkkkkkkkkk.." "................";
static const char A_SHELF[] =
    "kkkkkkkkkkkkkkkk" "kBBBBBBBBBBBBBBk" "kBrrRuuUyykvvBBk" "kBrrRuuUyykvvBBk"
    "kBrrRuuUyykvvBBk" "kBBBBBBBBBBBBBBk" "kB22kyyYrrRuuBBk" "kB22kyyYrrRuuBBk"
    "kB22kyyYrrRuuBBk" "kBBBBBBBBBBBBBBk" "kBvvkuuU22krrBBk" "kBvvkuuU22krrBBk"
    "kBvvkuuU22krrBBk" "kBBBBBBBBBBBBBBk" "kkkkkkkkkkkkkkkk" "FFFFFFFFFFFFFFFF";
static const char A_COUNTER[] =
    "kkkkkkkkkkkkkkkk" "kccccccccccccccc" "kcvvvvvvvvvvvvvc" "kCCCCCCCCCCCCCCC"
    "kbbbbbbbbbbbbbbb" "kbBBBBBBBBBBBBBb" "kbBbbbbbbbbbbbBb" "kbBbbbbbbbbbbbBb"
    "kbBbbbbbbbbbbbBb" "kbBbbbbbbbbbbbBb" "kbBbbbbbbbbbbbBb" "kbBBBBBBBBBBBBBb"
    "kbbbbbbbbbbbbbbb" "kkkkkkkkkkkkkkkk" "FFFFFFFFFFFFFFFF" "ffffffffffffffff";
static const char A_BED[] =
    "kkkkkkkkkkkkkkkk" "kbbbbbbbbbbbbbbk" "kbvvvvvvvvvvvvbk" "kbvvvvvvvvvvvvbk"
    "kbvvvvvvvvvvvvbk" "kbEEEEEEEEEEEEbk" "kb333333333333bk" "kb3uu3uu3uu3u3bk"
    "kb333333333333bk" "kb3uu3uu3uu3u3bk" "kb333333333333bk" "kb3uu3uu3uu3u3bk"
    "kbUUUUUUUUUUUUbk" "kbbbbbbbbbbbbbbk" "kBkkkkkkkkkkkkBk" "kk............kk";
static const char A_POT[] =
    "................" "......kkk......." "....kkLtLkk....." "...kLLtttLtk...."
    "..kLttLttttTk..." "..ktttttLttTk..." "...ktTttttTk...." "....kkTTTkk....."
    "......kbk......." "....kkkkkkk....." "...koooooook...." "...kooOoooOk...."
    "....kooooOk....." "....koooook....." ".....kkkkk......" "................";
static const char A_PC[] =
    "................" ".kkkkkkkkkkkkkk." ".kxxxxxxxxxxxxk." ".kxkkkkkkkkkkxk."
    ".kxk3333333kxk.." ".kxk3aa33a3kxk.." ".kxk3333333kxk.." ".kxk33a3a33kxk.."
    ".kxkkkkkkkkkkxk." ".kxxxxxxxxx2xxk." ".kkkkkkkkkkkkkk." "...kxxxxxxxxk..."
    "..kXXXXXXXXXXk.." "..kxkxkxkxkxxk.." "..kkkkkkkkkkkk.." "................";
static const char A_TABLE[] =
    "................" "................" ".kkkkkkkkkkkkkk." "kbffffffffffffbk"
    "kbfffvvfffffffbk" "kbffvyyvffffffbk" "kbfffvvfffffffbk" "kbffffffffffffbk"
    "kBBBBBBBBBBBBBBk" ".kkkkkkkkkkkkkk." ".kBk........kBk." ".kBk........kBk."
    ".kBk........kBk." ".kkk........kkk." "................" "................";
static const char A_STATUE[] =
    "......kkkk......" ".....kXXXxk....." "....kXXxxxxk...." "....kXkxxkxk...."
    "....kxxxxxxk...." ".....kxxxxk....." "...kkXXxxxxkk..." "..kXXXxxxxxxxk.."
    "..kXxxxxxxxxKk.." "..kxxkxxxxkxKk.." "...kkxxxxxxkk..." "....kxxxxxxk...."
    "...kkkkkkkkkk..." "..kXXXXXXXXXXk.." "..kxxxxxxxxxKk.." "..kkkkkkkkkkkk..";
static const char A_CRYSTAL[] =
    "................" ".......k........" "......kak......." "......kaAk...k.."
    ".....kaaAk..kak." ".k...kaWAk..kaAk" "kak..kaWAAk.kaAk" "kaAk.kaaAAkkaWAk"
    "kWAk.kaaAAkkaAAk" "kaAAkkaaAAkkaAAk" ".kaAkkaaAAkkaAk." "..kkkkaaAAkkkk.."
    "....kHkkkkHHk..." "...kHHHHHHHHHk.." "................" "................";
static const char A_PAD[] =
    "................" "...kkkkkkkkkk..." "..kzzzzzzzzzzk.." ".kzZZZZZZZZZZzk."
    ".kzZaaaaaaaaZzk." ".kzZaWWWWWWaZzk." ".kzZaWvvvvWaZzk." ".kzZaWvvvvWaZzk."
    ".kzZaWvvvvWaZzk." ".kzZaWWWWWWaZzk." ".kzZaaaaaaaaZzk." ".kzZZZZZZZZZZzk."
    "..kzzzzzzzzzzk.." "...kkkkkkkkkk..." "................" "................";
static const char A_RUG[] =
    "1111111111111111" "1rrrrrrrrrrrrrr1" "1r44444444444r1." "1r4rrrrrrrrr4r1."
    "1r4r444444r4r1.." "1r4r4rrrr4r4r1.." "1r4r4r44r4r4r1.." "1r4r4r44r4r4r1.."
    "1r4r4rrrr4r4r1.." "1r4r444444r4r1.." "1r4rrrrrrrrr4r1." "1r44444444444r1."
    "1rrrrrrrrrrrrrr1" "1111111111111111" "1111111111111111" "1111111111111111";
static const char A_WALLIN[] =
    "cccccccccccccccc" "cCcccccccCcccccc" "cCcccccccCcccccc" "cCcccccccCcccccc"
    "cccccccccccccccc" "cccccCcccccccCcc" "cccccCcccccccCcc" "cccccCcccccccCcc"
    "cccccccccccccccc" "cCcccccccCcccccc" "cCcccccccCcccccc" "BBBBBBBBBBBBBBBB"
    "bbbbbbbbbbbbbbbb" "bBbbbbbBbbbbbbBb" "bBbbbbbBbbbbbbBb" "kkkkkkkkkkkkkkkk";

static const tile_def_t tdefs[] = {
    { ' ', PB_GRASS, 0, NULL, NULL },
    { '.', PB_GRASS, 0, NULL, NULL },
    { ',', PB_GRASS, 0, A_TALL, NULL },
    { ':', PB_PATH, 0, NULL, NULL },
    { 'T', PB_GRASS, 1, A_TREE, NULL },
    { 'N', PB_SNOW, 1, A_SNOWTREE, NULL },
    { '@', PB_SAND, 1, A_PALM, NULL },
    { 't', PB_GRASS, 1, A_SMALLTREE, NULL },
    { 'R', PB_GRAVEL, 1, A_CRACKROCK, NULL },
    { 'O', PB_GRASS, 1, A_BOULDER, NULL },
    { 'o', PB_GRAVEL, 1, A_BOULDER, NULL },
    { '~', PB_WATER, 1, NULL, NULL },
    { 'B', PB_WATER, 0, A_BRIDGE, NULL },
    { 's', PB_SAND, 0, NULL, NULL },
    { 'F', PB_GRASS, 0, A_FLOWER1, A_FLOWER2 },
    { 'f', PB_GRASS, 1, A_FENCE, NULL },
    { '^', PB_ROOF_R, 1, NULL, NULL },
    { 'u', PB_ROOF_U, 1, NULL, NULL },
    { 'I', PB_ROOF_I, 1, NULL, NULL },
    { 'U', PB_ROOF_S, 1, NULL, NULL },
    { 'n', PB_ROOF_D, 1, NULL, NULL },
    { '#', PB_WALL, 1, NULL, NULL },
    { 'W', PB_WALL, 1, A_WINDOW, NULL },
    { 'D', PB_WALL, 0, A_DOOR, NULL },
    { 'P', PB_GRASS, 1, A_SIGN, NULL },
    { 'L', PB_GRASS, 1, A_LEDGE, NULL },
    { 'M', PB_MOUNTAIN, 1, NULL, NULL },
    { 'c', PB_CAVE, 0, NULL, NULL },
    { 'C', PB_CAVEWALL, 1, NULL, NULL },
    { 'x', PB_CAVE, 0, A_STAIRS, NULL },
    { 'H', PB_MOUNTAIN, 0, A_CAVEDOOR, NULL },
    { '*', PB_SNOW, 0, NULL, NULL },
    { 'i', PB_ICE, 0, NULL, NULL },
    { 'l', PB_LAVA, 1, NULL, NULL },
    { 'v', PB_VOLC, 0, NULL, NULL },
    { 'G', PB_GRAVEL, 0, NULL, NULL },
    { '=', PB_FLOOR, 0, NULL, NULL },
    { '-', PB_WALLIN, 1, A_WALLIN, NULL },
    { 'k', PB_FLOOR, 1, A_SHELF, NULL },
    { 'd', PB_FLOOR, 1, A_COUNTER, NULL },
    { 'h', PB_FLOOR, 1, A_BED, NULL },
    { 'p', PB_FLOOR, 1, A_POT, NULL },
    { 'Q', PB_FLOOR, 1, A_PC, NULL },
    { 'r', PB_FLOOR, 0, A_RUG, NULL },
    { 'E', PB_FLOOR, 0, A_MAT, NULL },
    { 'm', PB_DOJO, 0, NULL, NULL },
    { 'Y', PB_FLOOR, 1, A_TABLE, NULL },
    { 'g', PB_DOJO, 1, A_STATUE, NULL },
    { '%', PB_VOID, 1, NULL, NULL },
    { 'q', PB_CLOUD, 0, NULL, NULL },
    { 'K', PB_TOWER, 0, NULL, NULL },
    { 'z', PB_TOWERWALL, 1, NULL, NULL },
    { 'X', PB_TOWER, 0, A_PAD, NULL },
    { '+', PB_CAVE, 1, A_CRYSTAL, NULL },
    { 'e', PB_SAND, 0, A_MAT, NULL },
    { 'w', PB_WATER, 0, NULL, NULL },      /* eau peu profonde praticable (pas utilisée) */
    { 'S', PB_SNOW, 1, A_BOULDER, NULL },
    { 'V', PB_VOLC, 1, A_BOULDER, NULL },
    { 'j', PB_CLOUD, 1, A_STATUE, NULL },
};
#define NB_TDEFS ((int)(sizeof tdefs / sizeof tdefs[0]))

static int8_t tile_index[128];
#define ANIM 4

#ifdef __arm__
/* Après les 2 framebuffers et leurs 2 sauvegardes (display.c) : 600 Ko */
#define TILE_CACHE ((uint16_t (*)[ANIM][TILE * TILE])0xD00A0000UL)
#else
static uint16_t tile_cache_buf[NB_TDEFS][ANIM][TILE * TILE];
#define TILE_CACHE tile_cache_buf
#endif

static uint32_t hash2(int x, int y, int s)
{
    uint32_t h = (uint32_t)x * 374761393u + (uint32_t)y * 668265263u + (uint32_t)s * 2246822519u;
    h = (h ^ (h >> 13)) * 1274126177u;
    return h ^ (h >> 16);
}

#define C(ch) art_lut[(int)(ch)]

/* Fond procédural d'une tuile */
static void draw_base(uint16_t *t, int base, int frame, int id)
{
    for (int y = 0; y < TILE; y++)
        for (int x = 0; x < TILE; x++)
        {
            uint32_t h = hash2(x, y, base * 7 + 1) & 255;
            uint16_t c = 0;
            switch (base)
            {
                case PB_GRASS:
                    c = h < 18 ? C('G') : h < 30 ? C('l') : C('g');
                    if ((x == 3 && (y == 4 || y == 5)) || (x == 11 && (y == 11 || y == 12)))
                        c = C('G');
                    break;
                case PB_SAND:   c = h < 30 ? C('S') : h < 40 ? C('c') : C('s'); break;
                case PB_PATH:   c = h < 30 ? C('D') : h < 38 ? C('s') : C('d'); break;
                case PB_GRAVEL: c = h < 40 ? C('x') : h < 70 ? C('D') : C('d'); break;
                case PB_WATER:
                {
                    int xx = (x + frame * 4) & 15;
                    int wave = ((xx + (y / 4) * 5) & 15);
                    c = (wave < 3 && (y & 3) == 1) ? C('W') : (y & 7) == 6 && wave > 9 ? C('n') : C('w');
                    break;
                }
                case PB_CAVE:   c = h < 30 ? RGB565(120, 100, 90) : h < 45 ? RGB565(170, 150, 130) : RGB565(150, 128, 110); break;
                case PB_SNOW:   c = h < 25 ? C('E') : C('e'); break;
                case PB_ICE:
                    c = ((x + y) % 11 == 0 || (x - y + 16) % 13 == 0) ? C('v') : h < 40 ? C('I') : C('i');
                    break;
                case PB_LAVA:
                {
                    int xx = (x + frame * 2) & 15;
                    uint32_t hh = hash2(xx / 2, y / 2, 99) & 255;
                    c = hh < 60 ? C('M') : hh < 90 ? RGB565(200, 50, 20) : C('m');
                    break;
                }
                case PB_VOLC:   c = h < 40 ? C('H') : h < 60 ? RGB565(140, 70, 50) : C('h'); break;
                case PB_FLOOR:
                    c = (y % 8 == 7) ? C('F') : ((x + (y / 8) * 8) % 16 == 0) ? C('F') : C('f');
                    break;
                case PB_DOJO:
                    c = (x == 0 || y == 0) ? C('J') : (y % 4 == 3) ? C('J') : C('j');
                    break;
                case PB_CLOUD:  c = h < 40 ? C('Q') : C('q'); break;
                case PB_TOWER:
                    c = (x == 0 || y == 0) ? C('Z') : h < 30 ? RGB565(80, 70, 100) : RGB565(100, 90, 120);
                    break;
                case PB_VOID:   c = RGB565(16, 14, 22); break;
                case PB_CAVEWALL:
                {
                    int ry = y % 8, rx = (x + (y / 8) * 5) % 10;
                    c = (ry == 7 || rx == 0) ? RGB565(60, 46, 40) : h < 50 ? RGB565(120, 92, 74) : RGB565(100, 76, 62);
                    break;
                }
                case PB_MOUNTAIN:
                {
                    int ry = y % 6, rx = (x + (y / 6) * 7) % 12;
                    c = (ry == 5 || rx == 0) ? RGB565(110, 84, 60) : h < 50 ? RGB565(200, 160, 110) : RGB565(176, 136, 92);
                    break;
                }
                case PB_ROOF_R: case PB_ROOF_U: case PB_ROOF_I: case PB_ROOF_S: case PB_ROOF_D:
                {
                    static const uint8_t rc[5][3][3] = {
                        { { 220, 80, 64 }, { 160, 44, 44 }, { 240, 130, 110 } },
                        { { 80, 120, 210 }, { 44, 72, 146 }, { 130, 170, 240 } },
                        { { 240, 110, 60 }, { 180, 60, 30 }, { 255, 170, 110 } },
                        { { 60, 160, 210 }, { 30, 100, 150 }, { 140, 210, 245 } },
                        { { 140, 80, 180 }, { 90, 46, 120 }, { 190, 140, 220 } },
                    };
                    int k = base - PB_ROOF_R;
                    int ry = y % 4, rx = (x + (y / 4) * 4) % 8;
                    int sel = (ry == 3 || rx == 0) ? 1 : (ry == 0 ? 2 : 0);
                    c = RGB565(rc[k][sel][0], rc[k][sel][1], rc[k][sel][2]);
                    if (base == PB_ROOF_I && ((x >= 6 && x <= 9 && y >= 3 && y <= 12) || (y >= 6 && y <= 9 && x >= 3 && x <= 12)))
                        c = C('v');   /* croix de l'auberge */
                    if (base == PB_ROOF_S && y >= 5 && y <= 10 && x >= 2 && x <= 13)
                        c = (x / 2 + y) % 2 ? C('v') : C('y');   /* enseigne */
                    break;
                }
                case PB_WALL:
                    c = (y % 4 == 3) ? C('C') : C('c');
                    break;
                case PB_TOWERWALL:
                {
                    int ry = y % 8, rx = (x + (y / 8) * 8) % 16;
                    c = (ry == 7 || rx == 0) ? C('Z') : h < 60 ? RGB565(100, 66, 140) : C('z');
                    break;
                }
                case PB_WALLIN: c = C('c'); break;
            }
            t[y * TILE + x] = c;
        }
    (void)id;
}

static void draw_overlay(uint16_t *t, const char *art, int shift)
{
    for (int y = 0; y < TILE; y++)
        for (int x = 0; x < TILE; x++)
        {
            int sx = x - shift;
            if (sx < 0 || sx >= TILE)
                continue;
            char c = art[y * TILE + sx];
            if (c != '.' && c != ' ')
                t[y * TILE + x] = art_lut[(int)c];
        }
}

void art_init(void)
{
    lut_init();
    memset(tile_index, -1, sizeof tile_index);
    for (int i = 0; i < NB_TDEFS; i++)
    {
        const tile_def_t *d = &tdefs[i];
        tile_index[(int)d->c] = i;
        for (int f = 0; f < ANIM; f++)
        {
            uint16_t *t = TILE_CACHE[i][f];
            draw_base(t, d->base, f, i);
            if (d->art)
            {
                const char *a = (d->art2 && (f & 2)) ? d->art2 : d->art;
                draw_overlay(t, a, 0);
            }
        }
    }
}

bool tile_solid(char t)
{
    int i = tile_index[(int)(t & 127)];
    return i < 0 ? true : tdefs[i].solid;
}

void art_tile(char t, int x, int y, uint32_t anim)
{
    int i = tile_index[(int)(t & 127)];
    if (i < 0)
        i = 0;
    const uint16_t *src = TILE_CACHE[i][(anim / 16) & (ANIM - 1)];
    int x0 = 0, x1 = TILE, y0 = 0, y1 = TILE;
    if (x < 0) x0 = -x;
    if (y < 0) y0 = -y;
    if (x + TILE > GFX_W) x1 = GFX_W - x;
    if (y + TILE > GFX_H) y1 = GFX_H - y;
    if (x0 >= x1 || y0 >= y1)
        return;
    for (int j = y0; j < y1; j++)
        memcpy(&gfx_fb[y + j][x + x0], &src[j * TILE + x0], (size_t)(x1 - x0) * 2);
}

/* ---- Personnages --------------------------------------------------------- */

/* Moitié gauche (8 colonnes) de la tête et du corps, face et dos ; lignes 0..12 */
static const char P_DOWN[13][9] = {
    "........", ".....kkk", "...kkaaa", "..kaaaaa", "..kAAAAA", "..khhsss",
    "..khsess", "...kssss", "....kkkk", "...kcccc", "..kcCccc", "..ksCccc", "...kpppp",
};
static const char P_UP[13][9] = {
    "........", ".....kkk", "...kkaaa", "..kaaaaa", "..kaaaaa", "..khhhhh",
    "..khhhhh", "...khhhh", "....kkkk", "...kcccc", "..kcCccc", "..ksCccc", "...kpppp",
};
static const char P_LEGS[2][3][17] = {
    { "...kppPkkPppk...", "...kbbbkkbbbk...", "....kkk..kkk...." },
    { "...kppPkkPppk...", "...kbbbk.kkk....", "....kkk........." },
};
static const char P_SIDE[2][16][17] = {
    {
        "................", "......kkkkk.....", ".....kaaaaak....", "....kaaaaaaak...",
        "..kkAAAAAaaak...", "....ksshhhhhk...", "....kseshhhk....", "....ksssshhk....",
        ".....kkkkkk.....", ".....kccccck....", ".....kcCCcck....", ".....kcsCcck....",
        ".....kpppppk....", ".....kpppPpk....", ".....kbbkbbk....", "......kk.kk.....",
    },
    {
        "................", "......kkkkk.....", ".....kaaaaak....", "....kaaaaaaak...",
        "..kkAAAAAaaak...", "....ksshhhhhk...", "....kseshhhk....", "....ksssshhk....",
        ".....kkkkkk.....", ".....kccccck....", ".....kcCCcck....", ".....kcsCcck....",
        ".....kpppppk....", "....kppk.kppk...", "...kbbk...kbbk..", "...kk.......kk..",
    },
};

/* Apparences : peau, cheveux, chapeau, chemise, pantalon, chaussures */
static const uint8_t looks[LOOK_COUNT][6][3] = {
    [LOOK_PLAYER]  = { { 250, 210, 170 }, { 110, 70, 40 }, { 220, 50, 50 }, { 60, 100, 210 }, { 50, 50, 70 }, { 200, 60, 50 } },
    [LOOK_PLAYER2] = { { 250, 210, 170 }, { 230, 170, 60 }, { 250, 120, 170 }, { 250, 250, 250 }, { 70, 90, 180 }, { 230, 90, 140 } },
    [LOOK_MOM]     = { { 250, 210, 170 }, { 150, 80, 50 }, { 150, 80, 50 }, { 240, 140, 160 }, { 120, 80, 160 }, { 120, 60, 40 } },
    [LOOK_PROF]    = { { 245, 205, 165 }, { 210, 210, 210 }, { 210, 210, 210 }, { 245, 245, 245 }, { 120, 100, 80 }, { 90, 60, 40 } },
    [LOOK_RIVAL]   = { { 245, 205, 165 }, { 60, 50, 80 }, { 60, 50, 80 }, { 120, 60, 170 }, { 40, 40, 50 }, { 30, 30, 30 } },
    [LOOK_KID]     = { { 250, 215, 180 }, { 90, 60, 30 }, { 60, 170, 230 }, { 250, 210, 60 }, { 60, 90, 170 }, { 230, 230, 230 } },
    [LOOK_GIRL]    = { { 250, 215, 180 }, { 240, 200, 80 }, { 240, 200, 80 }, { 250, 130, 160 }, { 250, 130, 160 }, { 200, 60, 90 } },
    [LOOK_HIKER]   = { { 220, 170, 130 }, { 80, 50, 30 }, { 120, 140, 60 }, { 190, 120, 60 }, { 90, 80, 50 }, { 70, 50, 30 } },
    [LOOK_SWIM]    = { { 240, 190, 150 }, { 250, 220, 120 }, { 250, 80, 80 }, { 240, 190, 150 }, { 250, 80, 80 }, { 240, 190, 150 } },
    [LOOK_FISHER]  = { { 230, 180, 140 }, { 90, 90, 90 }, { 240, 220, 100 }, { 80, 140, 90 }, { 60, 70, 110 }, { 60, 50, 40 } },
    [LOOK_SCIENT]  = { { 245, 210, 175 }, { 70, 70, 80 }, { 70, 70, 80 }, { 245, 245, 245 }, { 70, 80, 120 }, { 40, 40, 40 } },
    [LOOK_RODEUR]  = { { 240, 200, 165 }, { 40, 40, 50 }, { 50, 40, 60 }, { 70, 60, 90 }, { 40, 30, 50 }, { 200, 50, 60 } },
    [LOOK_MASTER]  = { { 220, 170, 130 }, { 30, 30, 30 }, { 230, 60, 50 }, { 240, 240, 230 }, { 40, 40, 40 }, { 40, 40, 40 } },
    [LOOK_MASTER2] = { { 245, 210, 180 }, { 90, 40, 120 }, { 90, 40, 120 }, { 230, 230, 240 }, { 90, 40, 120 }, { 40, 40, 40 } },
    [LOOK_ELDER]   = { { 230, 190, 160 }, { 230, 230, 230 }, { 230, 230, 230 }, { 150, 110, 80 }, { 110, 90, 70 }, { 70, 50, 40 } },
    [LOOK_NURSE]   = { { 250, 215, 185 }, { 250, 140, 170 }, { 250, 250, 250 }, { 250, 250, 250 }, { 250, 170, 200 }, { 250, 250, 250 } },
    [LOOK_CLERK]   = { { 245, 205, 165 }, { 70, 50, 30 }, { 60, 140, 220 }, { 60, 140, 220 }, { 50, 60, 90 }, { 40, 40, 40 } },
    [LOOK_BOSS]    = { { 240, 205, 175 }, { 180, 30, 60 }, { 180, 30, 60 }, { 40, 30, 50 }, { 40, 30, 50 }, { 180, 30, 60 } },
    [LOOK_SKIER]   = { { 250, 215, 185 }, { 100, 60, 40 }, { 240, 240, 250 }, { 80, 200, 220 }, { 240, 240, 250 }, { 80, 200, 220 } },
    [LOOK_PILOT]   = { { 240, 200, 160 }, { 60, 40, 30 }, { 120, 90, 60 }, { 130, 110, 70 }, { 90, 80, 60 }, { 60, 40, 30 } },
    [LOOK_MYSTIC]  = { { 240, 210, 190 }, { 40, 40, 70 }, { 90, 60, 160 }, { 90, 60, 160 }, { 60, 40, 120 }, { 40, 30, 60 } },
    [LOOK_GUARD]   = { { 235, 195, 160 }, { 40, 40, 40 }, { 40, 60, 120 }, { 40, 60, 120 }, { 30, 40, 80 }, { 20, 20, 20 } },
    [LOOK_LADY]    = { { 250, 215, 185 }, { 200, 120, 60 }, { 220, 200, 80 }, { 120, 190, 120 }, { 220, 200, 120 }, { 120, 80, 50 } },
};

static uint16_t person_lut[128];
static int person_lut_look = -1;

static void set_look(int look)
{
    if (look == person_lut_look)
        return;
    person_lut_look = look;
    const uint8_t (*l)[3] = looks[look];
    person_lut['k'] = RGB565(30, 26, 36);
    person_lut['s'] = RGB565(l[0][0], l[0][1], l[0][2]);
    person_lut['S'] = RGB565(l[0][0] * 4 / 5, l[0][1] * 4 / 5, l[0][2] * 4 / 5);
    person_lut['e'] = RGB565(30, 26, 36);
    person_lut['h'] = RGB565(l[1][0], l[1][1], l[1][2]);
    person_lut['H'] = RGB565(l[1][0] * 3 / 4, l[1][1] * 3 / 4, l[1][2] * 3 / 4);
    person_lut['a'] = RGB565(l[2][0], l[2][1], l[2][2]);
    person_lut['A'] = RGB565(l[2][0] * 3 / 4, l[2][1] * 3 / 4, l[2][2] * 3 / 4);
    person_lut['c'] = RGB565(l[3][0], l[3][1], l[3][2]);
    person_lut['C'] = RGB565(l[3][0] * 3 / 4, l[3][1] * 3 / 4, l[3][2] * 3 / 4);
    person_lut['p'] = RGB565(l[4][0], l[4][1], l[4][2]);
    person_lut['P'] = RGB565(l[4][0] * 3 / 4, l[4][1] * 3 / 4, l[4][2] * 3 / 4);
    person_lut['b'] = RGB565(l[5][0], l[5][1], l[5][2]);
    person_lut['w'] = RGB565(250, 250, 250);
}

/* Personnage dont les pieds sont en bas de la tuile (x, y) ; frame 0 = immobile,
 * 1 et 2 = pas (pied gauche, pied droit) */
void art_person(int look, int dir, int frame, int x, int y)
{
    char buf[16 * 16];
    if (look >= LOOK_COUNT)
        return;
    set_look(look);
    gfx_shadow(x + 8, y + 14, 6, 2, 10);
    y -= 3 + (frame ? 1 : 0);
    if (dir == DIR_LEFT || dir == DIR_RIGHT)
    {
        for (int r = 0; r < 16; r++)
            memcpy(&buf[r * 16], P_SIDE[frame ? 1 : 0][r], 16);
        art_char(buf, 16, 16, x, y, 1, dir == DIR_RIGHT, person_lut);
        return;
    }
    const char (*half)[9] = dir == DIR_UP ? P_UP : P_DOWN;
    for (int r = 0; r < 13; r++)
        for (int c = 0; c < 8; c++)
        {
            buf[r * 16 + c] = half[r][c];
            buf[r * 16 + 15 - c] = half[r][c];
        }
    for (int r = 0; r < 3; r++)
        memcpy(&buf[(13 + r) * 16], P_LEGS[frame ? 1 : 0][r], 16);
    art_char(buf, 16, 16, x, y, 1, frame == 2, person_lut);
}

/* Personnage de face, agrandi (intro des combats de dresseur) */
void art_person_big(int look, int x, int y, int scale)
{
    char buf[16 * 16];
    if (look >= LOOK_COUNT)
        return;
    set_look(look);
    for (int r = 0; r < 13; r++)
        for (int c = 0; c < 8; c++)
        {
            buf[r * 16 + c] = P_DOWN[r][c];
            buf[r * 16 + 15 - c] = P_DOWN[r][c];
        }
    for (int r = 0; r < 3; r++)
        memcpy(&buf[(13 + r) * 16], P_LEGS[0][r], 16);
    art_char(buf, 16, 16, x, y, scale, 0, person_lut);
}

/* ---- Objets -------------------------------------------------------------- */

static const char A_BOCAL[] =
    "................" "....kkkkkkkk...." "...kyyyyyyyyk..." "...kYYYYYYYYk..."
    "....kkkkkkkk...." "....kaWaaaak...." "...kaWaaaaaak..." "..kaWaaaaaaaak.."
    "..kaWaaaaaaaak.." "..kaaaaaaaaaAk.." "..kaaaaaaaaaAk.." "..kaaaaaaaaAAk.."
    "...kaaaaaaAAk..." "....kkkkkkkk...." "................" "................";
static const char A_BOCAL_OPEN[] =
    "..kkkkkkkk......" ".kyyyyyyyyk....." ".kYYYYYYYYk....." "..kkkkkkkk......"
    "....kkkkkkkk...." "....kaWaaaak...." "...kaWaaaaaak..." "..kaWaaaaaaaak.."
    "..kaWaaaaaaaak.." "..kaaaaaaaaaAk.." "..kaaaaaaaaaAk.." "..kaaaaaaaaAAk.."
    "...kaaaaaaAAk..." "....kkkkkkkk...." "................" "................";

void art_bocal(int x, int y, int scale, int open)
{
    art_char(open ? A_BOCAL_OPEN : A_BOCAL, 16, 16, x, y, scale, 0, art_lut);
}

void art_item(int x, int y)
{
    gfx_shadow(x + 8, y + 13, 5, 2, 10);
    art_char(A_BOCAL, 16, 16, x, y - 1, 1, 0, art_lut);
}

/* Écusson : disque à la couleur du type du dojo, avec un reflet */
void art_badge(int i, int x, int y)
{
    uint16_t c = type_color[dojo_type[i]];
    gfx_disc(x + 7, y + 7, 7, RGB565(40, 30, 30));
    gfx_disc(x + 7, y + 7, 6, c);
    gfx_disc(x + 7, y + 7, 3, gfx_blend(c, COLOR_WHITE, 18));
    gfx_fill(x + 4, y + 3, 2, 2, COLOR_WHITE);
}
