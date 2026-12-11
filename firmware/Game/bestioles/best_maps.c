/* Bestioles : cartes du Val d'Ambre.
 *
 * Légende des tuiles (voir best_art.c) :
 *   .  herbe        ,  hautes herbes (rencontres)   :  chemin     F  fleurs
 *   T  arbre        t  arbuste (Hachette)           O  rocher     R  roche fendue (Pioche)
 *   ~  eau (Bouee)  B  pont        s  sable         @  palmier    f  barrière
 *   ^ u I U n  toits (maison rouge, bleue, auberge, boutique, dojo)
 *   #  mur          W  fenêtre     D  porte         P  panneau    L  corniche (saut vers le bas)
 *   M  falaise      H  entrée de grotte             c  sol de grotte   C  paroi   x  escalier
 *   *  neige        N  sapin enneigé                i  glace (on glisse)   S  rocher de neige
 *   l  lave         v  sol volcanique  V  rocher volcanique   G  gravier   o  rocher sur gravier
 *   =  parquet      -  mur intérieur   k  bibliothèque   d  comptoir   h  lit   p  plante
 *   Q  terminal     r  tapis           E  paillasson (sortie)   Y  table   m  tatami   g  statue
 *   q  nuage        j  statue de nuage K  dalle de la tour   z  mur de la tour   X  téléporteur
 *   +  cristal      %  vide */

#include <stddef.h>
#include "best.h"

#define ROWS(a) (uint8_t)(sizeof(a[0]) - 1), (uint8_t)(sizeof(a) / sizeof(a[0])), a[0]
#define LIST(a) a, (uint8_t)(sizeof(a) / sizeof(a[0]))
#define NOLIST NULL, 0

#define TALK(x, y, look, dir, text) { x, y, look, dir, NK_TALK, 0, 0, 0, 0, 0, 0, text }
#define WANDER(x, y, look, text) { x, y, look, DIR_DOWN, NK_TALK, 0, NPCF_WANDER, 0, 0, 0, 0, text }
#define SIGN(x, y, text) { x, y, LOOK_COUNT, DIR_DOWN, NK_SIGN, 0, 0, 0, 0, 0, 0, text }
#define TRAINER(x, y, id, dir, sight, text) { x, y, 0xFF, dir, NK_TRAINER, id, 0, 0, 0, sight, 0, text }
#define ITEM(x, y, item, flag) { x, y, LOOK_ITEM, DIR_DOWN, NK_ITEM, item, 0, flag, 0, 0, 0, NULL }
#define EVENT(x, y, look, dir, ev, hide, show, text) { x, y, look, dir, NK_EVENT, ev, 0, hide, show, 0, 0, text }
#define NURSE(x, y) { x, y, LOOK_NURSE, DIR_DOWN, NK_NURSE, 0, NPCF_STILL, 0, 0, 0, 0, NULL }
#define CLERK(x, y) { x, y, LOOK_CLERK, DIR_RIGHT, NK_SHOP, 0, NPCF_STILL, 0, 0, 0, 0, NULL }

/* ---- Bourg-Mousse -------------------------------------------------------- */

static const char bourg_rows[][21] = {
    "TTTTTTTTT::TTTTTTTTT",
    "T.......F::F.......T",
    "T.^^^^...::...^^^^.T",
    "T.^^^^...::...^^^^.T",
    "T.#WD#...::...#DW#.T",
    "T........::........T",
    "T.P......::.....F..T",
    "T::::::::::::::::..T",
    "T.:.....F..........T",
    "T.:...uuuuuuuu.....T",
    "T.:...uuuuuuuu..F..T",
    "T.:...#W#WD#W#.....T",
    "T.:.......:........T",
    "T.::::::::::....FF.T",
    "T....F.....f.f.....T",
    "T.~~~~~~...ffff....T",
    "T.~~~~~~..........TT",
    "TTTTTTTTTTTTTTTTTTTT",
};
static const warp_t bourg_warps[] = {
    { 4, 4, MAP_HOME, 4, 6, 0 },
    { 15, 4, MAP_HOUSE, 4, 5, 0 },
    { 10, 11, MAP_LAB, 5, 9, 0 },
};
static const npc_def_t bourg_npcs[] = {
    SIGN(2, 6, "BOURG-MOUSSE\nLa ou tout commence."),
    WANDER(12, 8, LOOK_KID, "Les bestioles vivent dans les hautes herbes. Il faut un bocal pour les attraper !"),
    TALK(16, 14, LOOK_LADY, DIR_LEFT, "Le Pr. Tilleul etudie les bestioles depuis trente ans. Son labo est au milieu du village."),
};
static const enc_t bourg_water[] = { { SP_GLUON, 20, 25, 50 }, { SP_RAINETTE, 20, 25, 50 } };

/* ---- Route 1 ------------------------------------------------------------- */

static const char route1_rows[][17] = {
    "TTTTTTT::TTTTTTT",
    "T,,,,..::....,,T",
    "T,,,,..::....,,T",
    "T,,,,..::.TT.,,T",
    "T......::.TT...T",
    "TLLLLLL::LLLLLLT",
    "T.....F::......T",
    "T.,,,,,::,,,,,.T",
    "T.,,,,,::,,,,,.T",
    "T.,,,,,::,,,,,.T",
    "T......::......T",
    "TTTT...::...TTTT",
    "T......::......T",
    "T.P....::...O..T",
    "T,,,...::...,,,T",
    "T,,,,..::..,,,,T",
    "T,,,,..::..,,,,T",
    "T......::......T",
    "TLLLL..::..LLLLT",
    "T......::......T",
    "T..TT..::..TT..T",
    "T..TT..::..TT..T",
    "T,,,,,.::.,,,,,T",
    "T,,,,,.::.,,,,,T",
    "T,,,,,.::.,,,,,T",
    "T......::......T",
    "T.F....::....F.T",
    "T......::......T",
    "TTTTTT.::.TTTTTT",
    "TTTTTTT::TTTTTTT",
};
static const enc_t route1_grass[] = {
    { SP_MULOT, 2, 4, 40 }, { SP_PIAF, 2, 4, 35 }, { SP_CHENILLOU, 3, 4, 15 }, { SP_LAPINOU, 3, 5, 10 },
};
static const npc_def_t route1_npcs[] = {
    TRAINER(4, 10, 0, DIR_RIGHT, 3, "He ! Tu as une bestiole ? Moi aussi ! Combat !"),
    TRAINER(12, 17, 1, DIR_LEFT, 3, "Mon Chenillou est trop mignon. Tu veux voir ?"),
    TRAINER(11, 25, 2, DIR_LEFT, 3, "Je m'entraine pour le dojo de Ville-Galet !"),
    SIGN(2, 13, "ROUTE 1\nNord : Ville-Galet\nSud : Bourg-Mousse"),
    ITEM(14, 26, IT_TISANE, F_ITEMS + 0),
    TALK(9, 3, LOOK_HIKER, DIR_DOWN, "Tu ne peux pas remonter une corniche. Il faut faire le tour !"),
};

/* ---- Ville-Galet --------------------------------------------------------- */

static const char galet_rows[][23] = {
    "TTTTTTTTTTTTTTTTTTTTTT",
    "T....................T",
    "T.IIIII....nnnnnnn...T",
    "T.IIIII....nnnnnnn...T",
    "T.#W#D#....nnnnnnn...T",
    "T..........#W#D#W#...T",
    "T....:::::::::::.....T",
    "T....:.........:.....T",
    "T.UUUUU..F.....:..P..T",
    "T.UUUUU........::::::.",
    "T.#DW#W........::::::.",
    "T..:...........:.....T",
    "T..:::::::::::::.....T",
    "T..........:.........T",
    "T.uuuu.....:...FFFF..T",
    "T.uuuu.....:...FFFF..T",
    "T.#DW#.....:...FFFF..T",
    "T..:.......:.........T",
    "T..:::::::::.........T",
    "TTTTTTTTTT::TTTTTTTTTT",
};
static const warp_t galet_warps[] = {
    { 5, 4, MAP_INN, 6, 7, 0 },
    { 14, 5, MAP_DOJO, 6, 14, 0 },
    { 3, 10, MAP_SHOP, 5, 6, 0 },
    { 3, 16, MAP_HOUSE, 4, 5, 1 },
};
static const npc_def_t galet_npcs[] = {
    SIGN(18, 8, "VILLE-GALET\nDojo de Roche : Maitre Brique"),
    TALK(8, 12, LOOK_ELDER, DIR_DOWN, "Le Maitre Brique ne joue qu'avec des bestioles de roche. L'eau et les plantes en viennent a bout."),
    EVENT(17, 12, LOOK_SCIENT, DIR_LEFT, EV_LANTERNE, F_LANTERNE, 0, NULL),
    WANDER(9, 17, LOOK_GIRL, "Si tes bestioles sont fatiguees, va a l'auberge ! Le toit avec la croix blanche."),
    TALK(17, 7, LOOK_KID, DIR_DOWN, "La boutique vend des bocaux. Le toit bleu raye !"),
};

/* ---- Route 2 ------------------------------------------------------------- */

static const char route2_rows[][31] = {
    "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
    "T,,,,,....TT....,,,,,,...TT..T",
    "T,,,,,....TT....,,,,,,...TT..T",
    "T.........TT.................T",
    "T....F.............O.........T",
    "::::::::::::::::::::::::::::::",
    "::::::::::::::::::::::::::::::",
    "T.......LLLLLL.......,,,,,...T",
    "T..,,,,.......P......,,,,,...T",
    "T..,,,,..TT..........,,,,,...T",
    "T..,,,,..TT..~~~~...........FT",
    "TTTTTTTTTTTTTTTTTTTTTTTTTTTTTT",
};
static const enc_t route2_grass[] = {
    { SP_MULOT, 5, 7, 25 }, { SP_PIAF, 5, 7, 25 }, { SP_FOUISSE, 6, 8, 15 }, { SP_FLEURETTE, 6, 8, 15 },
    { SP_CAILLOU, 6, 7, 10 }, { SP_LAPINOU, 6, 8, 10 },
};
static const enc_t route2_water[] = { { SP_GLUON, 15, 20, 60 }, { SP_RAINETTE, 15, 20, 40 } };
static const npc_def_t route2_npcs[] = {
    TRAINER(6, 3, 4, DIR_DOWN, 2, "Un randonneur ne recule jamais !"),
    TRAINER(17, 8, 5, DIR_LEFT, 3, "Tu marches sur mes fleurs ! Combat !"),
    TRAINER(12, 9, 6, DIR_DOWN, 2, "Chut, tu fais fuir les poissons. Bon, combat !"),
    SIGN(14, 8, "ROUTE 2\nEst : Bois Murmure, Port-Ruisseau"),
    ITEM(27, 1, IT_BOCAL, F_ITEMS + 1),
    ITEM(28, 9, IT_ANTIDOTE, F_ITEMS + 2),
};

/* ---- Bois Murmure -------------------------------------------------------- */

static const char bois_rows[][25] = {
    "TTTTTTTTTTTTTTTTTTTTTTTT",
    "TTTTT,,,,TTTTTTT,,,,,TTT",
    "TTTT,,,,,,TTTTT,,,,,,,TT",
    "TT..,,TT,,,,TTT,,TTT,,TT",
    "T...TTTT.,,,..,,,TTT..TT",
    "::::TTTT...........T..TT",
    ":::....,,,,,TTTT...T,,TT",
    "TT.....,,,,,TTTT,,,,,,TT",
    "TTTT,,TTTTTTTTT,,,TTTTTT",
    "TTTT,,,,,,,,,,,,,,TTTTTT",
    "TTTTTTTTTT,,TTTTTTTTTTTT",
    "TT,,,,,,,,,,,,,,,,,,,,TT",
    "TT,,TTTTTTTTTTTTTTT,,,TT",
    "TT,,T.........F....T,,TT",
    "TT,,T.TTTTTtTTTT...T,,TT",
    "TT,,T.T........T...T,,TT",
    "TT,,...T..TTTT.T...,,,TT",
    "TT,,TTTT..T..T.TTTTT,,TT",
    "TT,,,,,,..T..T.....:::::",
    "TTTTTT,,.....T.....:::::",
    "TTTTTT,,,,TTTTT,,,,TTTTT",
    "TTTTTTT,,,,,,,,,,,TTTTTT",
    "TTTTTTTTTTTTTTTTTTTTTTTT",
    "TTTTTTTTTTTTTTTTTTTTTTTT",
};
static const enc_t bois_grass[] = {
    { SP_CHENILLOU, 8, 10, 20 }, { SP_COCOUF, 9, 10, 15 }, { SP_BOURDIN, 9, 11, 15 }, { SP_CHAMPI, 9, 11, 15 },
    { SP_VIPEREAU, 10, 11, 12 }, { SP_FLEURETTE, 9, 10, 13 }, { SP_NOCTULE, 10, 11, 7 }, { SP_PIAF, 9, 10, 3 },
};
static const npc_def_t bois_npcs[] = {
    TRAINER(9, 9, 8, DIR_DOWN, 2, "Les insectes du bois sont les plus forts !"),
    TRAINER(14, 11, 9, DIR_LEFT, 4, "Tu t'es perdu ? Moi aussi. Combat ?"),
    TRAINER(3, 14, 10, DIR_DOWN, 3, "Les Rodeurs prennent les bestioles du bois. Degage !"),
    TRAINER(8, 5, 12, DIR_RIGHT, 4, "J'etudie les bestioles electriques. Montre-moi les tiennes !"),
    TRAINER(17, 15, 13, DIR_DOWN, 2, "Ce bois cache des tresors."),
    EVENT(19, 18, LOOK_BOSS, DIR_LEFT, EV_BOIS_CHEF, F_BOIS_RODEURS, 0, NULL),
    EVENT(19, 19, LOOK_RODEUR, DIR_LEFT, EV_BOIS_CHEF, F_BOIS_RODEURS, 0, NULL),
    ITEM(17, 1, IT_SUPER_TISANE, F_ITEMS + 3),
    ITEM(10, 15, IT_PLUME, F_ITEMS + 4),
    ITEM(1, 4, IT_PARFUM, F_ITEMS + 5),
};

/* ---- Port-Ruisseau ------------------------------------------------------- */

static const char port_rows[][23] = {
    "TTTTTTTTTT::TTTTTTTTTT",
    "T.........::.........T",
    "T.IIIII...::...UUUUU.T",
    "T.IIIII...::...UUUUU.T",
    "T.#D#W#...::...#W#D#.T",
    "T..:......::......:..T",
    "T..::::::::::::::::..T",
    "T.........::.........T",
    "T.uuuu....::...nnnnn.T",
    "T.uuuu....::...nnnnn.T",
    "::#WD#....::...#WDW#.T",
    "::::::::::::::::::::.T",
    "T.........::.....P...T",
    "T..F......::......F..T",
    "TssssssssssssssssssssT",
    "T~~~~~~~~~BB~~~~~~~~~T",
    "T~~~~~~~~~BB~~~~~~~~~T",
    "T~~~~~~~~~BB~~~~~~~~~T",
    "T~~~~~~~~~~~~~~~~~~~~T",
    "TTTTTTTTTTTTTTTTTTTTTT",
};
static const warp_t port_warps[] = {
    { 3, 4, MAP_INN, 6, 7, 1 },
    { 18, 4, MAP_SHOP, 5, 6, 1 },
    { 4, 10, MAP_HOUSE, 4, 5, 2 },
    { 17, 10, MAP_DOJO, 6, 14, 1 },
};
static const enc_t port_water[] = {
    { SP_GLUON, 24, 28, 30 }, { SP_PINCETTE, 24, 28, 25 }, { SP_MEDULINE, 25, 28, 25 }, { SP_PINGOUILLE, 26, 28, 10 },
    { SP_ANGUILEC, 26, 29, 10 },
};
static const npc_def_t port_npcs[] = {
    SIGN(17, 12, "PORT-RUISSEAU\nDojo d'Eau : Maitresse Neree"),
    TALK(11, 16, LOOK_FISHER, DIR_DOWN, "Au large, il y a des bestioles qu'on ne voit nulle part ailleurs. Il faut une bouee pour y aller."),
    EVENT(5, 13, LOOK_FISHER, DIR_DOWN, EV_PORT_GIFT, F_PORT_GIFT, 0, NULL),
    WANDER(14, 7, LOOK_SWIM, "La Maitresse Neree adore l'eau. Les plantes et la foudre la font fuir !"),
    TALK(7, 1, LOOK_GUARD, DIR_DOWN, "Au nord, la Route 3 est bouchee par des arbustes. Il faudrait une hachette..."),
};

/* ---- Route 3 ------------------------------------------------------------- */

static const char route3_rows[][17] = {
    "MMMMMMMHMMMMMMMM",
    "MMMMM..:..MMMMMM",
    "MM,,,..:...,,,MM",
    "M,,,,..:...,,,,M",
    "M,,,,..:...,,,,M",
    "M......:.......M",
    "MLLLL..:..LLLLLM",
    "T......:.......T",
    "T.,,,,,:,,,,,..T",
    "T.,,,,,:,,,,,..T",
    "T.,,,,,:,,,,,..T",
    "T......::......T",
    "T..O....:...O..T",
    "T.......:......T",
    "TTT.....:....TTT",
    "T,,,,,..:..,,,,T",
    "T,,,,,..:..,,,,T",
    "T.......:......T",
    "T..P....:......T",
    "TTTTTTTttTTTTTTT",
    "T......::......T",
    "T.F....::....F.T",
    "T......::......T",
    "TT.....::.....TT",
    "TTT....::....TTT",
    "TTTT...::...TTTT",
    "TTTTT..::..TTTTT",
    "TTTTTTT::TTTTTTT",
};
static const warp_t route3_warps[] = { { 7, 0, MAP_GROTTE, 9, 28, 0 } };
static const enc_t route3_grass[] = {
    { SP_FOUISSE, 14, 16, 18 }, { SP_SABLON, 14, 16, 16 }, { SP_ETINCEL, 14, 16, 16 }, { SP_LAPINOU, 15, 16, 14 },
    { SP_RAPACE, 15, 17, 14 }, { SP_BOURDIN, 14, 15, 12 }, { SP_LUCINE, 15, 16, 10 },
};
static const npc_def_t route3_npcs[] = {
    TRAINER(13, 13, 16, DIR_LEFT, 4, "La montagne m'a rendu solide comme un roc !"),
    TRAINER(2, 17, 17, DIR_RIGHT, 5, "Tu as l'air fort. Voyons ca !"),
    TRAINER(10, 5, 18, DIR_LEFT, 3, "C'est mon coin d'herbes ! Combat !"),
    TRAINER(5, 21, 19, DIR_RIGHT, 2, "Mes calculs predisent ma victoire."),
    SIGN(3, 18, "ROUTE 3\nNord : Grotte Echo, Ville-Forge"),
    ITEM(14, 22, IT_SUPER_BOCAL, F_ITEMS + 6),
    ITEM(2, 2, IT_BOCAL, F_ITEMS + 7),
};

/* ---- Grotte Echo --------------------------------------------------------- */

static const char grotte_rows[][21] = {
    "CCCCCCCCCxCCCCCCCCCC",
    "CCCcccccccccccCCCCCC",
    "CCcccRcccCCccccccCCC",
    "Cccc+ccccCCcccC+cCCC",
    "CcccCcccCCCCcccccCCC",
    "CCCCCCCCCCCCccccccCC",
    "CCcccCcccccccccccCCC",
    "CccccCcCCCCCCCCcccCC",
    "CcccccccCcccccCcccCC",
    "CCCCCCccCcCCCcCcccCC",
    "C~~~~CccCcccccccccCC",
    "C~~~~CccCCCCCCCCcCCC",
    "C~~~~cccccccccCccccC",
    "C~~~~CCCCCCccCCcCCcC",
    "C~~~~CcccccccccccCcC",
    "CccccC+ccCCCCCCccccC",
    "CccccCcccccccCCCCccC",
    "CCCCCCcccCCcccccccCC",
    "CcccccccCCcCCCCCccCC",
    "CcCCCCccccccccccccCC",
    "CcC+ccccCCCCCCCCccCC",
    "CcCcccccC~~~~~CCccCC",
    "CccccRccC~~~~~CcccCC",
    "CCCCccccC~~~~~CcccCC",
    "CccccccccccccccccCCC",
    "Ccc+cccccccccc+ccCCC",
    "CCcccccccccccccccCCC",
    "CCCCCCcccccccCCCCCCC",
    "CCCCCCCCCcCCCCCCCCCC",
    "CCCCCCCCCxCCCCCCCCCC",
};
static const warp_t grotte_warps[] = {
    { 9, 29, MAP_ROUTE3, 7, 1, 0 },
    { 9, 0, MAP_FORGE, 11, 16, 0 },
};
static const enc_t grotte_grass[] = {
    { SP_NOCTULE, 18, 21, 22 }, { SP_CAILLOU, 18, 21, 18 }, { SP_FOUISSE, 18, 20, 14 }, { SP_SPECTREL, 19, 21, 14 },
    { SP_COLIMOU, 19, 21, 12 }, { SP_ROCABIL, 20, 22, 10 }, { SP_COFFROU, 21, 22, 5 }, { SP_FEUFOLLET, 19, 21, 5 },
};
static const enc_t grotte_water[] = { { SP_GLUON, 22, 26, 50 }, { SP_PINCETTE, 22, 26, 30 }, { SP_ANGUILEC, 24, 27, 20 } };
static const npc_def_t grotte_npcs[] = {
    TRAINER(12, 6, 20, DIR_LEFT, 4, "L'echo de la grotte repete mes victoires."),
    TRAINER(3, 16, 21, DIR_RIGHT, 3, "Les esprits de la grotte m'ont parle de toi..."),
    TRAINER(12, 24, 22, DIR_DOWN, 3, "Encore un qui veut passer ? Combat !"),
    TRAINER(16, 14, 23, DIR_UP, 3, "Ces cristaux produisent de l'electricite !"),
    ITEM(1, 8, IT_PIOCHE, F_PIOCHE),
    ITEM(16, 3, IT_HYPER_BOCAL, F_ITEMS + 8),
    ITEM(1, 19, IT_REMEDE, F_ITEMS + 9),
    ITEM(6, 21, IT_HUILE, F_ITEMS + 10),
    { 2, 3, LOOK_MON, DIR_DOWN, NK_LEGEND, SP_TECTONOR, NPCF_STILL, F_LEGEND3, F_CHAMPION, 0, 0, NULL },
};

/* ---- Ville-Forge --------------------------------------------------------- */

static const char forge_rows[][23] = {
    "MMMMMMMMMM::MMMMMMMMMM",
    "M.........::.........M",
    "M.IIIII...::..nnnnnnnM",
    "M.IIIII...::..nnnnnnnM",
    "M.#W#D#...::..#W#D#W#M",
    "M....:....::.....:...M",
    "M....::::::::::::::..M",
    "M.........::.........M",
    "M.UUUUU...::...uuuu..M",
    "M.UUUUU...::...uuuu..M",
    "M.#D#W#...::...#WD#..M",
    "M..:......::.....:...M",
    "M..::::::::::::::::..M",
    "M.......P.::.........M",
    "M..GGG.....:.....GGG.M",
    "M..GoG.....:.....GoG.M",
    "M..........:.........M",
    "MMMMMMMMMMMHMMMMMMMMMM",
};
static const warp_t forge_warps[] = {
    { 5, 4, MAP_INN, 6, 7, 2 },
    { 17, 4, MAP_DOJO, 6, 14, 2 },
    { 3, 10, MAP_SHOP, 5, 6, 2 },
    { 17, 10, MAP_HOUSE, 4, 5, 3 },
    { 11, 17, MAP_GROTTE, 9, 1, 0 },
};
static const npc_def_t forge_npcs[] = {
    SIGN(8, 13, "VILLE-FORGE\nDojo de Foudre : Maitre Ferrand"),
    TALK(13, 14, LOOK_HIKER, DIR_DOWN, "Au nord, la Route 4 est bloquee par des roches fendues. Une pioche ferait l'affaire."),
    WANDER(6, 7, LOOK_SCIENT, "Le Maitre Ferrand construit des robots. Ses bestioles detestent la roche !"),
    TALK(19, 16, LOOK_KID, DIR_LEFT, "Les bestioles de foudre ne peuvent rien contre la roche."),
};

/* ---- Route 4 ------------------------------------------------------------- */

static const char route4_rows[][17] = {
    "MMMMMMMHMMMMMMMM",
    "MMMMM..G..MMMMMM",
    "MMM,,,.G.,,,,MMM",
    "MM,,,,.G.,,,,,MM",
    "MM....GGG.....MM",
    "MMMLLLGGGLLLLMMM",
    "MM.....G......MM",
    "MM.O...G..,,,.MM",
    "MM.....G..,,,.MM",
    "MMMMMMRRMMMMMMMM",
    "MM....GG......MM",
    "MM,,,.G.,,,,..MM",
    "MM,,,.G.,,,,..MM",
    "MM....G.......MM",
    "MMLLL.G..LLLLLMM",
    "MM....G.......MM",
    "MM..o.G...o...MM",
    "MM....G.......MM",
    "MMMM..G...MMMMMM",
    "MM,,,,G,,,,,,,MM",
    "MM,,,,G,,,,,,,MM",
    "MM....G.......MM",
    "MM.P..G.......MM",
    "MMM...G......MMM",
    "MMMM..GG....MMMM",
    "MMMMM..G...MMMMM",
    "MMMMMM.GG.MMMMMM",
    "MMMMMMMGGMMMMMMM",
};
static const warp_t route4_warps[] = { { 7, 0, MAP_GIVRE, 9, 24, 0 } };
static const enc_t route4_grass[] = {
    { SP_ROCABIL, 24, 27, 16 }, { SP_SABLON, 24, 26, 14 }, { SP_CACTOU, 24, 26, 14 }, { SP_RAPACE, 25, 27, 14 },
    { SP_ETINCEL, 24, 26, 12 }, { SP_FOUISSOR, 25, 27, 10 }, { SP_LUCINE, 24, 26, 10 }, { SP_VOLTARO, 27, 28, 5 },
    { SP_YETINOU, 25, 27, 5 },
};
static const npc_def_t route4_npcs[] = {
    TRAINER(4, 13, 27, DIR_RIGHT, 3, "Le sommet du Mont Givre est glace. Prepare-toi !"),
    TRAINER(10, 7, 29, DIR_LEFT, 3, "Je cherche des adversaires dignes de ce nom."),
    TRAINER(9, 21, 31, DIR_LEFT, 3, "Je descends du mont. Un dernier combat ?"),
    SIGN(3, 22, "ROUTE 4\nNord : Mont Givre"),
    ITEM(12, 12, IT_HUILE, F_ITEMS + 11),
    ITEM(2, 7, IT_SUPER_PARFUM, F_ITEMS + 12),
};

/* ---- Mont Givre ---------------------------------------------------------- */

static const char givre_rows[][21] = {
    "NNNNNNNNN**NNNNNNNNN",
    "N*******..*********N",
    "N*NNNNN*..*NNNNNNN*N",
    "N*N***N*..*N*****N*N",
    "N*N*S*N*..*N*iiii*N*",
    "N***S***..**iiiiiN*N",
    "NNNNNNN*..*NiiSiiN*N",
    "N*******..*NiiiiiN*N",
    "N*NNNNNNNN*NSiiiiN*N",
    "N*N*******NNiiiiSN*N",
    "N*N*NNNNN*NNiiiiiN*N",
    "N*N*N***N*N*iiiii**N",
    "N*N*N*S*N*N*NNNNNN*N",
    "N*N*N***N*N********N",
    "N*N*NN*NN*NNNNNNNNNN",
    "N***N****..........N",
    "NNNNN*NNNNNNNNNNNN*N",
    "N*****,,,,,,,,,,,**N",
    "N*,,,,,,,,,,,,,,,,*N",
    "N*,,,,NNNN,,,,NNN,*N",
    "N****NNNNN****NNN**N",
    "N******************N",
    "NNNNNN****..**NNNNNN",
    "NNNNNNNN**..**NNNNNN",
    "NNNNNNNNN..NNNNNNNNN",
    "NNNNNNNNNHNNNNNNNNNN",
};
static const warp_t givre_warps[] = { { 9, 25, MAP_ROUTE4, 7, 1, 0 } };
static const enc_t givre_grass[] = {
    { SP_FLOCONNE, 26, 29, 22 }, { SP_PINGOUILLE, 26, 29, 20 }, { SP_YETINOU, 27, 29, 18 }, { SP_CUMULO, 26, 28, 14 },
    { SP_NOCTULE, 26, 28, 12 }, { SP_GIVRELLE, 30, 31, 4 }, { SP_BLIZZARO, 30, 32, 4 }, { SP_DRAKELET, 28, 30, 6 },
};
static const npc_def_t givre_npcs[] = {
    TRAINER(14, 17, 26, DIR_LEFT, 4, "Attention, ca glisse par ici !"),
    TRAINER(5, 19, 28, DIR_UP, 1, "Le froid rend mes bestioles plus fortes."),
    TRAINER(3, 7, 30, DIR_RIGHT, 4, "Je medite au sommet. Tu me deranges."),
    ITEM(5, 11, IT_GRANDE_TISANE, F_ITEMS + 13),
    ITEM(16, 4, IT_BONBON, F_ITEMS + 14),
    ITEM(1, 13, IT_ELIXIR, F_ITEMS + 15),
    { 13, 11, LOOK_MON, DIR_DOWN, NK_LEGEND, SP_ZEPHYRION, NPCF_STILL, F_LEGEND2, F_CHAMPION, 0, 0, NULL },
    TALK(10, 22, LOOK_HIKER, DIR_DOWN, "La glace, c'est piegeux : on glisse jusqu'au prochain obstacle !"),
};

/* ---- Village-Flocon ------------------------------------------------------ */

static const char flocon_rows[][21] = {
    "NNNNNNNNN**NNNNNNNNN",
    "N********..********N",
    "N*IIIII**..**nnnnn*N",
    "N*IIIII**..**nnnnn*N",
    "N*#D#W#**..**#WDW#*N",
    "N**:*****..****:***N",
    "N**::::::::::::::**N",
    "N********..********N",
    "N*UUUUU**..*uuuu***N",
    "N*UUUUU**..*uuuu*:::",
    "N*#W#D#**..*#WD#*:::",
    "N****:***..***:**:*N",
    "N****:::::::::::::*N",
    "N**N****..*****N***N",
    "N*NNN***..****NNN**N",
    "N**N****P.*****N***N",
    "N********..********N",
    "NNNNNNNNN**NNNNNNNNN",
};
static const warp_t flocon_warps[] = {
    { 3, 4, MAP_INN, 6, 7, 3 },
    { 15, 4, MAP_DOJO, 6, 14, 3 },
    { 5, 10, MAP_SHOP, 5, 6, 3 },
    { 14, 10, MAP_HOUSE, 4, 5, 4 },
};
static const npc_def_t flocon_npcs[] = {
    SIGN(8, 15, "VILLAGE-FLOCON\nDojo de Glace : Maitresse Hiverne"),
    WANDER(6, 13, LOOK_SKIER, "Le feu et la roche font fondre les bestioles de glace."),
    TALK(17, 12, LOOK_ELDER, DIR_LEFT, "A l'est, c'est le Lac Miroir. On le traverse a la nage... avec une bouee."),
    TALK(10, 1, LOOK_KID, DIR_DOWN, "Plus haut, il n'y a que de la neige."),
};

/* ---- Lac Miroir ---------------------------------------------------------- */

static const char lac_rows[][31] = {
    "NNNNNNNNNNNNNNNNNNNNNNNNNNNNNN",
    "N****~~~~~~~~~~~~~~~~~~~~~~ssT",
    "N***~~~~~~~~~~~~~~~~~~~~~~~ssT",
    "N**~~~~~~~ss~~~~~~~~~~~~~~~ssT",
    "N**~~~~~~ssss~~~~~~~~~~~~~~ssT",
    "N*~~~~~~~s@ss~~~~~~ss~~~~~~ssT",
    "N*~~~~~~~ssss~~~~~ssss~~~~~ss:",
    "**~~~~~~~~ss~~~~~~ss@s~~~~~ss:",
    "**~~~~~~~~~~~~~~~~ssss~~~~~ssT",
    "N*~~~~~~~~~~~~~~~~~ss~~~~~~ssT",
    "N*~~~~~~~~~~~~~~~~~~~~~~~~~ssT",
    "N**~~~~~ss~~~~~~~~~~~~~~~~~ssT",
    "N**~~~~ssss~~~~~~~~~~~~~~~~ssT",
    "N***~~~s@ss~~~~~~~~~ss~~~~~ssT",
    "N***~~~ssss~~~~~~~~ssss~~~~ssT",
    "N****~~~ss~~~~~~~~~~ss~~~~~ssT",
    "N****~~~~~~~~~~~~~~~~~~~~~~ssT",
    "N*****~~~~~~~~~~~~~~~~~~~~~ssT",
    "N******~~~~~~~~~~~~~~~~~~~~ssT",
    "NNNNNNNTTTTTTTTTTTTTTTTTTTTTTT",
};
static const enc_t lac_water[] = {
    { SP_GLUON, 30, 33, 16 }, { SP_MEDULINE, 30, 33, 16 }, { SP_ANGUILEC, 30, 33, 16 }, { SP_PINCETTE, 30, 33, 14 },
    { SP_PINGOUILLE, 30, 33, 12 }, { SP_RAINETTE, 30, 33, 12 }, { SP_GLUTANTE, 32, 34, 7 }, { SP_MEDUSIA, 33, 35, 4 },
    { SP_CRAPAUDOR, 33, 35, 3 },
};
static const npc_def_t lac_npcs[] = {
    TRAINER(8, 8, 32, DIR_RIGHT, 4, "Plouf ! Un nageur ! Combat dans l'eau !"),
    TRAINER(15, 4, 33, DIR_DOWN, 3, "Ici, je peche des bestioles geantes."),
    TRAINER(16, 12, 34, DIR_LEFT, 4, "Je fais le tour du lac tous les matins."),
    TRAINER(24, 15, 35, DIR_UP, 4, "Tu ne passeras pas sans combattre !"),
    ITEM(10, 4, IT_HYPER_BOCAL, F_ITEMS + 16),
    ITEM(21, 7, IT_PIERRE_EAU, F_ITEMS + 17),
    ITEM(9, 12, IT_GRANDE_TISANE, F_ITEMS + 18),
    TALK(2, 8, LOOK_SWIM, DIR_RIGHT, "Avec la bouee, mets-toi face a l'eau et appuie sur A."),
};

/* ---- Ile-Braise ---------------------------------------------------------- */

static const char braise_rows[][21] = {
    "MMMMMMMMMGGMMMMMMMMM",
    "Mvvvvvvvv::vvvvvvvvM",
    "MvIIIIIvv::vvnnnnnvM",
    "MvIIIIIvv::vvnnnnnvM",
    "Mv#D#W#vv::vv#WDW#vM",
    "Mvv:vvvvv::vvvv:vvvM",
    "Mvv::::::::::::::vvM",
    "Mvvvvvvvv::vvvvvvvvM",
    "MvUUUUUvv::vvuuuuvvM",
    "MvUUUUUvv::vvuuuuvvM",
    ":v#W#D#vv::vv#WD#vvM",
    "::::::::::::::::vvvM",
    "MvvvvvvvvvvvvvvvvvvM",
    "MvvVvvvvlllvvvPvvvvM",
    "MvvvvvvllllllvvvvVvM",
    "MMMMMMvvvvvvvvMMMMMM",
    "MMMMMMMMMHMMMMMMMMMM",
};
static const warp_t braise_warps[] = {
    { 3, 4, MAP_INN, 6, 7, 4 },
    { 15, 4, MAP_DOJO, 6, 14, 4 },
    { 5, 10, MAP_SHOP, 5, 6, 4 },
    { 15, 10, MAP_HOUSE, 4, 5, 5 },
    { 9, 16, MAP_VOLCAN, 9, 22, 0 },
};
static const npc_def_t braise_npcs[] = {
    SIGN(14, 13, "ILE-BRAISE\nDojo de Feu : Maitre Ardent"),
    EVENT(9, 1, LOOK_GUARD, DIR_DOWN, EV_BRAISE_GUARD, F_VOLCAN_RODEURS, 0, NULL),
    EVENT(10, 1, LOOK_GUARD, DIR_DOWN, EV_BRAISE_GUARD, F_VOLCAN_RODEURS, 0, NULL),
    WANDER(6, 12, LOOK_HIKER, "Des Rodeurs sont entres dans le volcan. Ils cherchent quelque chose..."),
    TALK(14, 14, LOOK_LADY, DIR_UP, "L'eau et la roche eteignent les bestioles de feu."),
};

/* ---- Volcan -------------------------------------------------------------- */

static const char volcan_rows[][21] = {
    "MMMMMMMMMMMMMMMMMMMM",
    "MMMMMMMvvvvvvMMMMMMM",
    "MMMMMvvvvvvvvvvMMMMM",
    "MMMMvvlllvvlllvvMMMM",
    "MMMvvvlllvvlllvvvMMM",
    "MMvvvvvvvvvvvvvvvvMM",
    "MMvllllllvvllllllvMM",
    "MMvvvvvvlvvlvvvvvvMM",
    "MMllllvvlvvlvvllllMM",
    "MMvvvvvvlvvlvvvvvvMM",
    "MMvVllllllvllllVvvMM",
    "MMvvvvvvvvvvvvvvvvMM",
    "MMlllvvllllllvvlllMM",
    "MMvvvvvvvvvvvvvvvvMM",
    "MMvlllllvvvvlllllvMM",
    "MMvvvvvlvvvvlvvvvvMM",
    "MMllllvlvvvvlvllllMM",
    "MMvvvvvvvvvvvvvvvvMM",
    "MMMvvvlllvvlllvvvMMM",
    "MMMMvvvvvvvvvvvvMMMM",
    "MMMMMMvvvvvvvvMMMMMM",
    "MMMMMMMMvvvvMMMMMMMM",
    "MMMMMMMMMvvMMMMMMMMM",
    "MMMMMMMMMHMMMMMMMMMM",
};
static const warp_t volcan_warps[] = { { 9, 23, MAP_BRAISE, 9, 15, 0 } };
static const enc_t volcan_grass[] = {
    { SP_MAGMOU, 33, 36, 30 }, { SP_FEUFOLLET, 33, 36, 25 }, { SP_NOCTULE, 33, 35, 15 }, { SP_ROCABIL, 33, 36, 15 },
    { SP_BRASILLON, 36, 37, 8 }, { SP_VOLCANOR, 36, 38, 7 },
};
static const npc_def_t volcan_npcs[] = {
    TRAINER(4, 9, 38, DIR_RIGHT, 4, "Les Rodeurs sont chez eux ici !"),
    TRAINER(15, 9, 39, DIR_LEFT, 4, "On cherche la Pierre de Feu. Degage !"),
    TRAINER(9, 5, 40, DIR_DOWN, 3, "Personne ne passe !"),
    TRAINER(6, 15, 41, DIR_RIGHT, 3, "Ce magma est fascinant. Ah, un intrus !"),
    EVENT(10, 2, LOOK_BOSS, DIR_DOWN, EV_VOLCAN_CHEF, F_VOLCAN_RODEURS, 0, NULL),
    ITEM(3, 13, IT_PIERRE_FEU, F_ITEMS + 19),
    ITEM(16, 17, IT_PLUME, F_ITEMS + 20),
    ITEM(7, 2, IT_ELIXIR, F_ITEMS + 21),
};

/* ---- Route 5 ------------------------------------------------------------- */

static const char route5_rows[][17] = {
    "qqqqqqq..qqqqqqq",
    "qqqqqqq..qqqqqqq",
    "qq,,,..q..,,,,qq",
    "qq,,,.qq...,,,qq",
    "qq...qqq.....qqq",
    "MMMMMMMx.MMMMMMM",
    "MM.....:......MM",
    "MM.,,,,:,,,,..MM",
    "MM.,,,,:,,,,..MM",
    "MMLLLL.:.LLLLLMM",
    "MM.....:......MM",
    "MM.O...:...O..MM",
    "MM.....:......MM",
    "MMMM,,,:,,,MMMMM",
    "MM,,,,,:,,,,,,MM",
    "MM,,,,,:,,,,,,MM",
    "MM.....::.....MM",
    "MM.P....:.....MM",
    "MMLLLLL.:.LLLLMM",
    "MM......:.....MM",
    "MM......:.....MM",
    "MMM.....:....MMM",
    "MMMM....::..MMMM",
    "MMMMM....:.MMMMM",
    "MMMMMM...::MMMMM",
    "MMMMMMMMM::MMMMM",
};
static const enc_t route5_grass[] = {
    { SP_RAPACE, 36, 39, 18 }, { SP_CUMULO, 36, 39, 18 }, { SP_NOCTULE, 36, 38, 10 }, { SP_PSYLIS, 37, 39, 12 },
    { SP_PAPILUME, 37, 39, 12 }, { SP_NIMBUS, 38, 40, 10 }, { SP_DRAKELET, 36, 38, 10 }, { SP_LAPINOX, 38, 40, 10 },
};
static const npc_def_t route5_npcs[] = {
    TRAINER(10, 3, 46, DIR_LEFT, 3, "A cette altitude, mes bestioles volent mieux !"),
    TRAINER(4, 11, 47, DIR_RIGHT, 3, "Je m'envole vers la Cite Celeste."),
    TRAINER(11, 15, 48, DIR_LEFT, 4, "Tu vises la Ligue ? Prouve-le !"),
    TRAINER(4, 20, 49, DIR_RIGHT, 4, "Les nuages murmurent ton nom."),
    SIGN(3, 17, "ROUTE 5\nNord : Cite Celeste"),
    ITEM(13, 7, IT_HYPER_BOCAL, F_ITEMS + 22),
    ITEM(2, 2, IT_PIERRE_FOUDRE, F_ITEMS + 23),
};

/* ---- Cité Céleste -------------------------------------------------------- */

static const char celeste_rows[][21] = {
    "qqqqqqqqqqqqqqqqqqqq",
    "qq.....qnnnnnq.....q",
    "qq.....qnnnnnq.....q",
    "qq.....q#WDW#q.....q",
    "qqIIIIIqq:qqqqUUUUUq",
    "qqIIIIIqq:qqqqUUUUUq",
    "qq#D#W#qq:qqqq#W#D#q",
    "qqq:qqqqq:qqqqqqq:qq",
    "::::::::::::::::::qq",
    "::::::::::::::::::qq",
    "qqqqqqqq:qqqqqqqqqqq",
    "qquuuuqq:qqq^^^^^qqq",
    "qquuuuqq:qqq^^^^^qqq",
    "qq#WD#qq:qqq#WDW#qqq",
    "qqqq:qqq:qqqqq:qqqqq",
    "qqqq:::::::::::qqjqq",
    "qqjqqqqq:qqqqqqqqqqq",
    "qqqqqqqq..qqqqqqqqqq",
    "qqqqqqqq..qqqqqqqqqq",
};
static const warp_t celeste_warps[] = {
    { 10, 3, MAP_DOJO, 6, 14, 5 },
    { 3, 6, MAP_INN, 6, 7, 5 },
    { 17, 6, MAP_SHOP, 5, 6, 5 },
    { 4, 13, MAP_HOUSE, 4, 5, 6 },
    { 14, 13, MAP_SANCTUAIRE, 5, 9, 0 },
};
static const npc_def_t celeste_npcs[] = {
    TALK(5, 9, LOOK_PILOT, DIR_DOWN, "Bienvenue a la Cite Celeste, au-dessus des nuages !"),
    TALK(12, 10, LOOK_MYSTIC, DIR_DOWN, "Le Sanctuaire a l'est garde un secret. Seul le Champion peut y entrer."),
    WANDER(3, 16, LOOK_GIRL, "La glace et la foudre font tomber les bestioles volantes."),
    TALK(1, 8, LOOK_GUARD, DIR_RIGHT, "A l'ouest, la Ville-Brume. Un endroit inquietant..."),
};

/* ---- Ville-Brume --------------------------------------------------------- */

static const char brume_rows[][21] = {
    "TTTTTTTTzzzzzTTTTTTT",
    "T.......zzzzz......T",
    "T.IIIII.zzzzz.nnnnnT",
    "T.IIIII.zzXzz.nnnnnT",
    "T.#D#W#.zzDzz.#WDW#T",
    "T..:......:.....:..T",
    "T..::::::::::::::..:",
    "T.........:........:",
    "T.UUUUU...:...uuuu.T",
    "T.UUUUU...:...uuuu.T",
    "T.#W#D#...:...#WD#.T",
    "T....:....:.....:..T",
    ":::::::::::::::::..T",
    ":..................T",
    "T.F......P......F..T",
    "TTTTTTTTTTTTTTTTTTTT",
};
static const warp_t brume_warps[] = {
    { 3, 4, MAP_INN, 6, 7, 6 },
    { 10, 4, MAP_TOUR, 7, 13, 0 },
    { 16, 4, MAP_DOJO, 6, 14, 6 },
    { 5, 10, MAP_SHOP, 5, 6, 6 },
    { 16, 10, MAP_HOUSE, 4, 5, 7 },
};
static const npc_def_t brume_npcs[] = {
    SIGN(9, 14, "VILLE-BRUME\nDojo d'Ombre : Maitre Corbin"),
    EVENT(16, 5, LOOK_GUARD, DIR_DOWN, EV_BRUME_GUARD, F_TOUR_DONE, 0, NULL),
    TALK(12, 7, LOOK_ELDER, DIR_DOWN, "Les Rodeurs ont pris la Tour Sombre. Le Maitre Corbin refuse de combattre tant qu'ils sont la."),
    WANDER(6, 13, LOOK_MYSTIC, "Les insectes et l'esprit font peur aux bestioles d'ombre... non, attends. Les insectes, oui."),
};

/* ---- Tour Sombre (3 étages, var = étage) --------------------------------- */

static const char tour_rows[][16] = {
    "zzzzzzzzzzzzzzz",
    "zKKKKKKzKKKKKXz",
    "zKzzzzKzKzzzKKz",
    "zKzKKKKKKKKzKKz",
    "zKzKzzzzzzKzKKz",
    "zKKKzKKKKzKKKKz",
    "zzzKzKzzKzzzzKz",
    "zKKKKKzKKKKKKKz",
    "zKzzzKzKzzzzzKz",
    "zKzKKKKKKKKKzKz",
    "zKzKzzzzzzzKzKz",
    "zKKKzKKKKKzKKKz",
    "zzzKzKzzzKzzzKz",
    "zXKKKKKKKKKKKKz",
    "zzzzzzzEzzzzzzz",
};
static const warp_t tour_warps[] = {
    { 13, 1, MAP_TOUR, 2, 13, 0xFF },   /* étage suivant */
    { 1, 13, MAP_TOUR, 12, 1, 0xFE },   /* étage précédent */
    { 7, 14, MAP_RETURN, 0, 0, 0 },
};
static const enc_t tour_grass[] = {
    { SP_SPECTREL, 38, 41, 25 }, { SP_OMBRAGE, 39, 42, 20 }, { SP_NOCTULE, 38, 40, 15 }, { SP_FEUFOLLET, 38, 41, 15 },
    { SP_VIPEREINE, 40, 42, 10 }, { SP_COFFROU, 40, 42, 10 }, { SP_CAUCHEMAR, 42, 43, 5 },
};
static const npc_def_t tour_npcs[] = {
    { 5, 3, 0xFF, DIR_RIGHT, NK_TRAINER, 52, NPCF_VAR, 0, 0, 4, 0, "Les Rodeurs sont les maitres de cette tour !" },
    { 13, 9, 0xFF, DIR_UP, NK_TRAINER, 53, NPCF_VAR, 0, 0, 4, 3, "Tu ne monteras pas plus haut !" },
    { 12, 1, LOOK_BOSS, DIR_DOWN, NK_EVENT, EV_MORGANE, 0, F_TOUR_DONE, 0, 0, 4, NULL },
    { 12, 1, LOOK_MON, DIR_DOWN, NK_LEGEND, SP_NOCTALIS, NPCF_STILL, F_LEGEND1, F_TOUR_DONE, 0, 4, NULL },
    { 3, 7, LOOK_ITEM, DIR_DOWN, NK_ITEM, IT_ELIXIR, 0, F_ITEMS + 24, 0, 0, 1, NULL },
    { 7, 9, LOOK_ITEM, DIR_DOWN, NK_ITEM, IT_BONBON, 0, F_ITEMS + 25, 0, 0, 2, NULL },
    { 3, 11, LOOK_ITEM, DIR_DOWN, NK_ITEM, IT_HYPER_BOCAL, 0, F_ITEMS + 26, 0, 0, 4, NULL },
};

/* ---- Val-Lumière --------------------------------------------------------- */

static const char lumiere_rows[][21] = {
    "TTTTTTTTTHTTTTTTTTTT",
    "T........::........T",
    "T.IIIII..::..nnnnn.T",
    "T.IIIII..::..nnnnn.T",
    "T.#D#W#..::..#WDW#.T",
    "T..:.....::....:...T",
    "T..:::::::::::::...T",
    "T........::........T",
    "T.UUUUU..::..uuuu..T",
    "T.UUUUU..::..uuuu..T",
    "T.#W#D#..::..#WD#..T",
    "T....:...::....:...T",
    "T....:::::::::::::::",
    "T..F.....P.......F.:",
    "T..................T",
    "TTTTTTTTTTTTTTTTTTTT",
};
static const warp_t lumiere_warps[] = {
    { 9, 0, MAP_VICTOIRE, 7, 20, 0 },
    { 3, 4, MAP_INN, 6, 7, 7 },
    { 15, 4, MAP_DOJO, 6, 14, 7 },
    { 5, 10, MAP_SHOP, 5, 6, 7 },
    { 15, 10, MAP_HOUSE, 4, 5, 8 },
};
static const npc_def_t lumiere_npcs[] = {
    SIGN(9, 13, "VAL-LUMIERE\nDojo d'Esprit : Maitresse Sibylle"),
    EVENT(9, 1, LOOK_GUARD, DIR_DOWN, EV_LIGUE_GUARD, 0, 0, NULL),
    WANDER(6, 14, LOOK_LADY, "Au nord, le Col des Braves mene a la Ligue. Il faut les huit ecussons."),
    TALK(12, 7, LOOK_MYSTIC, DIR_DOWN, "L'ombre et les insectes troublent les bestioles d'esprit."),
};

/* ---- Col des Braves --------------------------------------------------------- */

static const char victoire_rows[][17] = {
    "CCCCCCCxCCCCCCCC",
    "CCCCCcccccCCCCCC",
    "CCcccccCccccccCC",
    "Cccc+ccCcc+ccccC",
    "CccCCCcCcCCCCccC",
    "CccC~~ccccc~~CcC",
    "CccC~~cCCcc~~CcC",
    "CcccccCCCCcccccC",
    "CCCcccccccccccCC",
    "CcccCCCRRCCCcccC",
    "CcCcccccccccccCC",
    "CcCcCCCCCCCCcccC",
    "CccccccccccCcccC",
    "CCCCCCCcCCCcCCcC",
    "Cc+cccccccccccCC",
    "CcccCCCCCCCCcccC",
    "CcccC~~~~~~CcccC",
    "CcccC~~~~~~CcccC",
    "CcccccccccccccCC",
    "CCcccc+ccccccCCC",
    "CCCCcccccccCCCCC",
    "CCCCCCCxCCCCCCCC",
};
static const warp_t victoire_warps[] = {
    { 7, 21, MAP_LUMIERE, 9, 1, 0 },
    { 7, 0, MAP_PLATEAU, 7, 12, 0 },
};
static const enc_t victoire_grass[] = {
    { SP_ROCABIL, 44, 47, 14 }, { SP_FOUISSOR, 44, 47, 14 }, { SP_VAMPIRELLE, 44, 47, 14 }, { SP_COFFROU, 45, 47, 10 },
    { SP_DRAKEON, 45, 47, 8 }, { SP_MONTAGOR, 46, 48, 8 }, { SP_CAUCHEMAR, 46, 48, 8 }, { SP_SPIRALOR, 45, 47, 12 },
    { SP_TITANOX, 46, 48, 6 }, { SP_BLIZZARO, 45, 47, 6 },
};
static const enc_t victoire_water[] = { { SP_MEDUSIA, 45, 48, 40 }, { SP_ANGUITOR, 45, 48, 30 }, { SP_CARAPINCE, 45, 48, 30 } };
static const npc_def_t victoire_npcs[] = {
    TRAINER(2, 3, 60, DIR_DOWN, 3, "Le Col des Braves separe les forts des faibles."),
    TRAINER(13, 8, 61, DIR_LEFT, 4, "Seuls les meilleurs arrivent jusqu'ici."),
    TRAINER(4, 12, 62, DIR_RIGHT, 4, "Ces rochers ne m'arretent pas. Toi non plus !"),
    TRAINER(13, 15, 63, DIR_UP, 3, "J'ai vu ton avenir. Il commence par une defaite."),
    TRAINER(8, 2, 64, DIR_DOWN, 3, "Derniere epreuve avant la Ligue !"),
    ITEM(3, 14, IT_ELIXIR, F_ITEMS + 27),
    ITEM(12, 3, IT_GRANDE_PLUME, F_ITEMS + 28),
    ITEM(1, 17, IT_BONBON, F_ITEMS + 29),
};

/* ---- Plateau de la Ligue ------------------------------------------------- */

static const char plateau_rows[][17] = {
    "MMMMMMMMMMMMMMMM",
    "MM...nnnnnn...MM",
    "MM...nnnnnn...MM",
    "MM...nnnnnn...MM",
    "MM...#W#DW#...MM",
    "MM......:.....MM",
    "MM.F....:...F.MM",
    "MMIIIII.:.....MM",
    "MMIIIII.:.....MM",
    "MM#D#W#.:.....MM",
    "MM..:...:.....MM",
    "MM..:::::.....MM",
    "MM.....G......MM",
    "MMMMMMMxMMMMMMMM",
};
static const warp_t plateau_warps[] = {
    { 8, 4, MAP_LIGUE, 5, 12, 0 },
    { 3, 9, MAP_INN, 6, 7, 8 },
    { 7, 13, MAP_VICTOIRE, 7, 1, 0 },
};
static const npc_def_t plateau_npcs[] = {
    EVENT(8, 5, LOOK_GUARD, DIR_DOWN, EV_PASSE, F_PASSE, 0, NULL),
    TALK(12, 8, LOOK_ELDER, DIR_LEFT, "Trois Elites et le Champion t'attendent. Tu ne pourras pas te reposer entre eux."),
};

/* ---- Intérieurs ---------------------------------------------------------- */

static const char home_rows[][11] = {
    "----------",
    "----------",
    "kk====p=h=",
    "==========",
    "==rrr=====",
    "==rYr=====",
    "==rrr=====",
    "====EE====",
};
static const warp_t home_warps[] = { { 4, 7, MAP_RETURN, 0, 0, 0 }, { 5, 7, MAP_RETURN, 0, 0, 0 } };
static const npc_def_t home_npcs[] = {
    EVENT(6, 4, LOOK_MOM, DIR_LEFT, EV_MOM, 0, 0, NULL),
};

static const char lab_rows[][13] = {
    "------------",
    "------------",
    "kkkk==kkkkkk",
    "============",
    "==Y======Q==",
    "====YYY=====",
    "============",
    "=kk======kk=",
    "============",
    "==p======p==",
    "=====EE=====",
};
static const warp_t lab_warps[] = { { 5, 10, MAP_RETURN, 0, 0, 0 }, { 6, 10, MAP_RETURN, 0, 0, 0 } };
static const npc_def_t lab_npcs[] = {
    EVENT(5, 3, LOOK_PROF, DIR_DOWN, EV_PROF, 0, 0, NULL),
    EVENT(4, 5, LOOK_ITEM, DIR_DOWN, EV_STARTER0, F_STARTER, 0, NULL),
    EVENT(5, 5, LOOK_ITEM, DIR_DOWN, EV_STARTER1, F_STARTER, 0, NULL),
    EVENT(6, 5, LOOK_ITEM, DIR_DOWN, EV_STARTER2, F_STARTER, 0, NULL),
    EVENT(8, 3, LOOK_RIVAL, DIR_LEFT, EV_RIVAL_LAB, F_RIVAL1, 0, NULL),
    TALK(10, 8, LOOK_SCIENT, DIR_LEFT, "Le professeur est le plus grand expert des bestioles. Il note tout dans son Carnet."),
};

static const char house_rows[][11] = {
    "----------",
    "----------",
    "k===p==Y==",
    "==========",
    "==rrr=====",
    "==rrr=====",
    "====EE====",
};
static const warp_t house_warps[] = { { 4, 6, MAP_RETURN, 0, 0, 0 }, { 5, 6, MAP_RETURN, 0, 0, 0 } };
static const npc_def_t house_npcs[] = {
    { 6, 4, LOOK_LADY, DIR_LEFT, NK_HOUSE, 0, 0, 0, 0, 0, 0, NULL },
};

static const char inn_rows[][15] = {
    "--------------",
    "--------------",
    "k====p==p===Qk",
    "====dddddd====",
    "==============",
    "=Y===rrrr===Y=",
    "=====rrrr=====",
    "==============",
    "=p====EE====p=",
};
static const warp_t inn_warps[] = { { 6, 8, MAP_RETURN, 0, 0, 0 }, { 7, 8, MAP_RETURN, 0, 0, 0 } };
static const npc_def_t inn_npcs[] = {
    NURSE(7, 2),
    TALK(11, 6, LOOK_HIKER, DIR_LEFT, "Le terminal, la-bas, sert a ranger tes bestioles en trop."),
};

static const char shop_rows[][13] = {
    "------------",
    "------------",
    "kk=kk==kk=kk",
    "=d==========",
    "=d=====YY===",
    "=d=====YY===",
    "============",
    "=p===EE===p=",
};
static const warp_t shop_warps[] = { { 5, 7, MAP_RETURN, 0, 0, 0 }, { 6, 7, MAP_RETURN, 0, 0, 0 } };
static const npc_def_t shop_npcs[] = {
    CLERK(0, 4),
    WANDER(9, 6, LOOK_KID, "Les bocaux marchent mieux si la bestiole est fatiguee ou endormie !"),
};

static const char dojo_rows[][14] = {
    "-------------",
    "-------------",
    "mmmmmmmmmmmmm",
    "mgmmmmmmmmmgm",
    "mmmmmmmmmmmmm",
    "mmmmmmmmmmmmm",
    "mmmmmmmmmmmmm",
    "mgmmmmmmmmmgm",
    "mmmmmmmmmmmmm",
    "mmmmmmmmmmmmm",
    "mmmmmmmmmmmmm",
    "mmmmmmmmmmmmm",
    "mgmmmmmmmmmgm",
    "mmmmmmmmmmmmm",
    "mmmmmmmmmmmmm",
    "mmmmmEEmmmmmm",
};
static const warp_t dojo_warps[] = { { 5, 15, MAP_RETURN, 0, 0, 0 }, { 6, 15, MAP_RETURN, 0, 0, 0 } };
static const npc_def_t dojo_npcs[] = {
    { 6, 3, 0xFF, DIR_DOWN, NK_MASTER, TR_MASTER_BASE, NPCF_STILL, 0, 0, 0, 0, NULL },
    { 3, 8, 0xFF, DIR_RIGHT, NK_TRAINER, TR_DOJO_BASE, NPCF_VAR, 0, 0, 4, 0, "Pour voir le Maitre, il faut d'abord me battre !" },
    { 9, 11, 0xFF, DIR_LEFT, NK_TRAINER, TR_DOJO_BASE + 1, NPCF_VAR, 0, 0, 4, 0, "Le Maitre est trop fort pour toi !" },
    EVENT(8, 14, LOOK_GUARD, DIR_LEFT, EV_DOJO_HINT, 0, 0, NULL),
};

static const char ligue_rows[][12] = {
    "zzzzzzzzzzz",
    "zzzzzXzzzzz",
    "zKKKKKKKKKz",
    "zKKKKKKKKKz",
    "zKgKKKKKgKz",
    "zKKKKKKKKKz",
    "zKKKKKKKKKz",
    "zKgKKKKKgKz",
    "zKKKKKKKKKz",
    "zKKKKKKKKKz",
    "zKgKKKKKgKz",
    "zKKKKKKKKKz",
    "zKKKKKKKKKz",
    "zzzzzEzzzzz",
};
static const warp_t ligue_warps[] = {
    { 5, 1, MAP_LIGUE, 5, 12, 0xFF },
    { 5, 13, MAP_RETURN, 0, 0, 0 },
};
static const npc_def_t ligue_npcs[] = {
    { 5, 2, 0xFF, DIR_DOWN, NK_MASTER, TR_ELITE_BASE, NPCF_STILL, 0, 0, 0, 0, NULL },
};

static const char sanct_rows[][12] = {
    "qqqqqqqqqqq",
    "qqqqjqjqqqq",
    "qqKKKKKKKqq",
    "qqKKKKKKKqq",
    "qjKKKKKKKjq",
    "qqKKKKKKKqq",
    "qqKKKKKKKqq",
    "qjKKKKKKKjq",
    "qqKKKKKKKqq",
    "qqKKKKKKKqq",
    "qqqqqEqqqqq",
};
static const warp_t sanct_warps[] = { { 5, 10, MAP_RETURN, 0, 0, 0 } };
static const npc_def_t sanct_npcs[] = {
    { 5, 3, LOOK_MON, DIR_DOWN, NK_LEGEND, SP_AURORAX, NPCF_STILL, F_LEGEND4, F_CHAMPION, 0, 0, NULL },
    TALK(3, 8, LOOK_MYSTIC, DIR_RIGHT, "L'oiseau de l'aube n'apparait qu'a ceux qui ont tout accompli."),
};

/* ---- Table des cartes ---------------------------------------------------- */

#define OUT(dn, up, lf, rt) { dn, up, lf, rt }

const map_t maps[MAP_COUNT] = {
    [MAP_BOURG] = { "Bourg-Mousse", ROWS(bourg_rows), 'T', TH_TOWN, MUS_TOWN, 0, NOLIST, LIST(bourg_water),
        LIST(bourg_warps), LIST(bourg_npcs), OUT(-1, MAP_ROUTE1, -1, -1), OUT(0, -2, 0, 0), 0 },
    [MAP_ROUTE1] = { "Route 1", ROWS(route1_rows), 'T', TH_ROUTE, MUS_ROUTE, 0, LIST(route1_grass), NOLIST,
        NOLIST, LIST(route1_npcs), OUT(MAP_BOURG, MAP_GALET, -1, -1), OUT(2, 3, 0, 0), 0 },
    [MAP_GALET] = { "Ville-Galet", ROWS(galet_rows), 'T', TH_TOWN, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(galet_warps), LIST(galet_npcs), OUT(MAP_ROUTE1, -1, -1, MAP_ROUTE2), OUT(-3, 0, 0, -4), 0 },
    [MAP_ROUTE2] = { "Route 2", ROWS(route2_rows), 'T', TH_ROUTE, MUS_ROUTE, 0, LIST(route2_grass), LIST(route2_water),
        NOLIST, LIST(route2_npcs), OUT(-1, -1, MAP_GALET, MAP_BOIS), OUT(0, 0, 4, 0), 0 },
    [MAP_BOIS] = { "Bois Murmure", ROWS(bois_rows), 'T', TH_FOREST, MUS_CAVE, 0, LIST(bois_grass), NOLIST,
        NOLIST, LIST(bois_npcs), OUT(-1, -1, MAP_ROUTE2, MAP_PORT), OUT(0, 0, 0, -8), 0 },
    [MAP_PORT] = { "Port-Ruisseau", ROWS(port_rows), 'T', TH_BEACH, MUS_TOWN, 0, NOLIST, LIST(port_water),
        LIST(port_warps), LIST(port_npcs), OUT(-1, MAP_ROUTE3, MAP_BOIS, -1), OUT(0, -3, 8, 0), 0 },
    [MAP_ROUTE3] = { "Route 3", ROWS(route3_rows), 'T', TH_ROUTE, MUS_ROUTE, 0, LIST(route3_grass), NOLIST,
        LIST(route3_warps), LIST(route3_npcs), OUT(MAP_PORT, -1, -1, -1), OUT(3, 0, 0, 0), 0 },
    [MAP_GROTTE] = { "Grotte Echo", ROWS(grotte_rows), 'C', TH_CAVE, MUS_CAVE, 0, LIST(grotte_grass), LIST(grotte_water),
        LIST(grotte_warps), LIST(grotte_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 1 },
    [MAP_FORGE] = { "Ville-Forge", ROWS(forge_rows), 'M', TH_TOWN, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(forge_warps), LIST(forge_npcs), OUT(-1, MAP_ROUTE4, -1, -1), OUT(0, -3, 0, 0), 0 },
    [MAP_ROUTE4] = { "Route 4", ROWS(route4_rows), 'M', TH_ROUTE, MUS_ROUTE, 0, LIST(route4_grass), NOLIST,
        LIST(route4_warps), LIST(route4_npcs), OUT(MAP_FORGE, -1, -1, -1), OUT(3, 0, 0, 0), 0 },
    [MAP_GIVRE] = { "Mont Givre", ROWS(givre_rows), 'N', TH_SNOW, MUS_CAVE, 0, LIST(givre_grass), NOLIST,
        LIST(givre_warps), LIST(givre_npcs), OUT(-1, MAP_FLOCON, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_FLOCON] = { "Village-Flocon", ROWS(flocon_rows), 'N', TH_SNOW, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(flocon_warps), LIST(flocon_npcs), OUT(MAP_GIVRE, -1, -1, MAP_LAC), OUT(0, 0, 0, -2), 0 },
    [MAP_LAC] = { "Lac Miroir", ROWS(lac_rows), 'N', TH_BEACH, MUS_ROUTE, 0, NOLIST, LIST(lac_water),
        NOLIST, LIST(lac_npcs), OUT(-1, -1, MAP_FLOCON, MAP_BRAISE), OUT(0, 0, 2, 4), 0 },
    [MAP_BRAISE] = { "Ile-Braise", ROWS(braise_rows), 'M', TH_VOLCANO, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(braise_warps), LIST(braise_npcs), OUT(-1, MAP_ROUTE5, MAP_LAC, -1), OUT(0, 0, -4, 0), 0 },
    [MAP_VOLCAN] = { "Volcan Ardent", ROWS(volcan_rows), 'M', TH_VOLCANO, MUS_VILLAIN, 0, LIST(volcan_grass), NOLIST,
        LIST(volcan_warps), LIST(volcan_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_ROUTE5] = { "Route 5", ROWS(route5_rows), 'M', TH_SKY, MUS_SKY, 0, LIST(route5_grass), NOLIST,
        NOLIST, LIST(route5_npcs), OUT(MAP_BRAISE, MAP_CELESTE, -1, -1), OUT(0, 1, 0, 0), 0 },
    [MAP_CELESTE] = { "Cite Celeste", ROWS(celeste_rows), 'q', TH_SKY, MUS_SKY, 0, NOLIST, NOLIST,
        LIST(celeste_warps), LIST(celeste_npcs), OUT(MAP_ROUTE5, -1, MAP_BRUME, -1), OUT(-1, 0, -2, 0), 0 },
    [MAP_BRUME] = { "Ville-Brume", ROWS(brume_rows), 'T', TH_TOWER, MUS_VILLAIN, 0, NOLIST, NOLIST,
        LIST(brume_warps), LIST(brume_npcs), OUT(-1, -1, MAP_LUMIERE, MAP_CELESTE), OUT(0, 0, 0, 2), 0 },
    [MAP_TOUR] = { "Tour Sombre", ROWS(tour_rows), 'z', TH_TOWER, MUS_VILLAIN, 0, LIST(tour_grass), NOLIST,
        LIST(tour_warps), LIST(tour_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_LUMIERE] = { "Val-Lumiere", ROWS(lumiere_rows), 'T', TH_TOWN, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(lumiere_warps), LIST(lumiere_npcs), OUT(-1, -1, -1, MAP_BRUME), OUT(0, 0, 0, 0), 0 },
    [MAP_VICTOIRE] = { "Col des Braves", ROWS(victoire_rows), 'C', TH_CAVE, MUS_CAVE, 0, LIST(victoire_grass), LIST(victoire_water),
        LIST(victoire_warps), LIST(victoire_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_PLATEAU] = { "Plateau Etoile", ROWS(plateau_rows), 'M', TH_TOWN, MUS_MASTER, 0, NOLIST, NOLIST,
        LIST(plateau_warps), LIST(plateau_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_HOME] = { "Maison", ROWS(home_rows), '%', TH_INDOOR, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(home_warps), LIST(home_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_LAB] = { "Labo Tilleul", ROWS(lab_rows), '%', TH_INDOOR, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(lab_warps), LIST(lab_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_HOUSE] = { "Maison", ROWS(house_rows), '%', TH_INDOOR, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(house_warps), LIST(house_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_INN] = { "Auberge", ROWS(inn_rows), '%', TH_INDOOR, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(inn_warps), LIST(inn_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_SHOP] = { "Boutique", ROWS(shop_rows), '%', TH_INDOOR, MUS_TOWN, 0, NOLIST, NOLIST,
        LIST(shop_warps), LIST(shop_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_DOJO] = { "Dojo", ROWS(dojo_rows), '%', TH_INDOOR, MUS_MASTER, 0, NOLIST, NOLIST,
        LIST(dojo_warps), LIST(dojo_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_LIGUE] = { "Ligue", ROWS(ligue_rows), '%', TH_TOWER, MUS_MASTER, 0, NOLIST, NOLIST,
        LIST(ligue_warps), LIST(ligue_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
    [MAP_SANCTUAIRE] = { "Sanctuaire", ROWS(sanct_rows), 'q', TH_SKY, MUS_LEGEND, 0, NOLIST, NOLIST,
        LIST(sanct_warps), LIST(sanct_npcs), OUT(-1, -1, -1, -1), OUT(0, 0, 0, 0), 0 },
};

const int nb_maps = MAP_COUNT;

/* ---- Textes par lieu ----------------------------------------------------- */

const char *const dojo_town[8] = {
    "Ville-Galet", "Port-Ruisseau", "Ville-Forge", "Village-Flocon",
    "Ile-Braise", "Cite Celeste", "Ville-Brume", "Val-Lumiere"
};
const uint8_t dojo_type[8] = { T_ROCHE, T_EAU, T_FOUDRE, T_GLACE, T_FEU, T_VENT, T_OMBRE, T_ESPRIT };

/* Habitant de la maison n (var) */
const char *const house_text[] = {
    "Bonjour, voisin ! Ta mere t'attend a la maison, je crois.",
    "Je garde une bestiole que je ne peux plus nourrir...",
    "Mon mari est pecheur. Il dit que les bestioles d'eau evoluent vers le niveau 30.",
    "Mon fils est savant. Il etudie les fossiles a la Grotte Echo.",
    "Il fait si froid ici que meme les bestioles de feu grelottent.",
    "Le volcan gronde depuis que les Rodeurs y sont entres.",
    "Ici, au-dessus des nuages, on voit tout le Val d'Ambre.",
    "La brume ne se leve jamais sur cette ville. On s'y habitue.",
    "La Ligue... j'y suis alle, il y a longtemps. Quel souvenir !",
};
const int nb_house_text = sizeof house_text / sizeof house_text[0];
