#include "bq_game.h"

/* Légende :
 *  .     vide
 *  r o y g c b p w   brique normale (rouge, orange, jaune, vert, cyan, bleu, violet, blanc)
 *  2 3   brique dure, 2 ou 3 coups
 *  #     métal : ne se casse pas, sauf par une explosion (ne compte pas pour finir)
 *  *     explosive : détruit tout autour d'elle, en chaîne
 *  ?     lâche toujours un bonus
 *  i     fantôme : à peine visible, apparaît au premier coup
 *  P     portail (exactement 2 par niveau) : la balle ressort par l'autre
 *
 * Règles : toute brique à casser doit pouvoir être atteinte ; un niveau sur 5
 * est un boss (il occupe les rangées 0 à 3, à laisser vides). */

const bq_level_t bq_levels[] = {
    /* ---- 1 à 5 : découverte ---- */
    {.name = "ARC-EN-CIEL", .rows = {
        "..........",
        "rrrrrrrrrr",
        "oooo?ooooo",
        "yyyyyyyyyy",
        "ggggg?gggg",
        "cccccccccc",
        "bbbbbbbbbb"}},
    {.name = "DAMIER", .rows = {
        "p.p.p.p.p.",
        ".c.c.c.c.c",
        "p.?.p.p.p.",
        ".c.c.c.c.c",
        "p.p.p.p.p.",
        ".c.c.c.?.c",
        "p.p.p.p.p.",
        ".2.2.2.2.2"}},
    {.name = "COEUR", .rows = {
        "..........",
        ".rrr..rrr.",
        "rrwrrrrrrr",
        "rwrrrrrrrr",
        "rrrr??rrrr",
        "rrrrrrrrrr",
        ".rrrrrrrr.",
        "..rrrrrr..",
        "...rrrr...",
        "....rr...."}},
    {.name = "TAPIS ROULANTS", .slide = " > < > <", .rows = {
        "..........",
        "gggg..gggg",
        "..........",
        "yy?yy.yyy.",
        "..........",
        "ooo..ooo?.",
        "..........",
        "rr.rr.rr.."}},
    {.name = "BOSS : ZORG", .boss = 1, .rows = {
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "c.cc??cc.c"}},

    /* ---- 6 à 10 : pièges ---- */
    {.name = "BOUM !", .rows = {
        "oooooooooo",
        "o*oooooo*o",
        "oooo**oooo",
        "yyyyyyyyyy",
        "y*yy??yy*y",
        "yyyyyyyyyy",
        "rrrr**rrrr",
        "r*rrrrrr*r"}},
    {.name = "FORTERESSE", .rows = {
        "b.b.bb.b.b",
        "bbbbbbbbbb",
        "bw?bbbb?wb",
        "bbbbbbbbbb",
        "b22bbbb22b",
        "bbbb..bbbb",
        "#bb#..#bb#"}},
    {.name = "FANTOMES", .rows = {
        "...wwww...",
        "..wwwwww..",
        ".ww.ww.ww.",
        ".ww.ww.ww.",
        ".wwwwwwww.",
        ".wwww?www.",
        ".w.ww.ww..",
        "..........",
        "iiiiiiiiii",
        "i.i.ii.i.i"}},
    {.name = "LA CHUTE", .descend = 1.6f, .rows = {
        "pppppppppp",
        "p2pp?ppp2p",
        "pppppppppp",
        "bbbbbbbbbb",
        "b2bbb?bb2b",
        "bbbbbbbbbb"}},
    {.name = "BOSS : KRABBO", .boss = 2, .slide = "      > ", .rows = {
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "oo?oo.oo?.",
        "2..2..2..2"}},

    /* ---- 11 à 15 : machines ---- */
    {.name = "PORTAILS", .rows = {
        "gggggggggg",
        "gg?gggg?gg",
        "gggggggggg",
        "gggg..gggg",
        "ggg.P..ggg",
        "####..####",
        "..........",
        "cccc.ccccc",
        "cc?c.cc*cc",
        "..........",
        "....P....."}},
    {.name = "SOURIRE", .rows = {
        "..yyyyyy..",
        ".yyyyyyyy.",
        "yy3yyyy3yy",
        "yy3yyyy3yy",
        "yyyyyyyyyy",
        "yryyyyyyry",
        "yyr?rr?ryy",
        ".yyyyyyyy.",
        "..yyyyyy.."}},
    {.name = "COFFRE-FORT", .rows = {
        "..........",
        ".########.",
        ".#??yy??#.",
        ".#yyyyyy#.",
        ".#y?**?y#.",
        ".###**###.",
        "...o**o...",
        "ooo.oo.ooo",
        "o2o....o2o"}},
    {.name = "ENGRENAGES", .slide = "  > <  >", .rows = {
        "cccccccccc",
        "cc?cccc?cc",
        "##..##..#.",
        "pppppppppp",
        ".#..##..##",
        "..........",
        "b2b2bb2b2b",
        "#...#....."}},
    {.name = "BOSS : MAGMOR", .boss = 3, .slide = "      <", .rows = {
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "#..?#..*#.",
        "r2rr*rr2r?"}},

    /* ---- 16 à 20 : experts ---- */
    {.name = "PYRAMIDE", .descend = 1.2f, .rows = {
        "3333333333",
        ".22222222.",
        ".22*22*22.",
        "..oooooo..",
        "..oo??oo..",
        "...yyyy...",
        "...yyyy...",
        "....ww...."}},
    {.name = "ENVAHISSEURS", .descend = 1.5f, .slide = "><><><><", .rows = {
        "gg.gg.gg..",
        "g?.gg.?g..",
        "cc.cc.cc..",
        "cc.?c.cc..",
        "pp.pp.pp..",
        "pp.pp.p?..",
        "22.22.22..",
        "rr.rr.rr.."}},
    {.name = "LABYRINTHE", .rows = {
        "bbbbbbbbbb",
        "b?b####b?b",
        "bbb.P..bbb",
        "bb......bb",
        "###.cc.###",
        "ccc.cc.ccc",
        "c*c.??.c*c",
        "ccc.cc.ccc",
        "#..####..#",
        "..........",
        "....P....."}},
    {.name = "LE CHAOS", .slide = " >  <  > ", .rows = {
        "3i3*33*3i3",
        "o?oo.oo?o.",
        "iiiiiiiiii",
        "g*gg22gg*g",
        "pp#pp.pp#.",
        "2y2y??y2y2",
        "..........",
        "rr.*r.rr..",
        "..#....#.."}},
    {.name = "BOSS : OMEGA", .boss = 4, .slide = "      ><", .rows = {
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "..........",
        "2?2.2?2.2.",
        "#..*.#..*."}},
};

const int bq_nb_levels = sizeof bq_levels / sizeof bq_levels[0];
