#ifndef __BEST_H
#define __BEST_H

/* Bestioles : RPG de capture de créatures original (monde, créatures,
 * attaques et graphismes inventés pour la GameGirl).
 *
 *  best.c         entrée, écran titre, nouvelle partie, sauvegarde
 *  best_data.c    types, attaques, bestioles, objets, dresseurs
 *  best_gen.c     sprites des bestioles générés (gabarits + graine)
 *  best_art.c     tuiles, personnages, dessin de la carte
 *  best_maps.c    cartes, téléporteurs, personnages
 *  best_ui.c      entrées, boîtes de texte, menus
 *  best_battle.c  combats
 *  best_world.c   exploration, menus du jeu, événements */

#include <stdint.h>
#include <stdbool.h>
#include "gfx.h"

/* ---- Types --------------------------------------------------------------- */

enum {
    T_NORMAL, T_FEU, T_EAU, T_PLANTE, T_FOUDRE, T_ROCHE, T_VENT, T_GLACE,
    T_INSECTE, T_METAL, T_OMBRE, T_ESPRIT, T_COUNT
};
#define T_NONE 0xFF

extern const char *const type_name[T_COUNT];
extern const uint16_t type_color[T_COUNT];
/* Efficacité x4 (0, 1, 2, 4, 8, 16 ; 4 = normal) contre un ou deux types */
int type_eff(int atk, int def1, int def2);

/* ---- Attaques ------------------------------------------------------------ */

enum { CAT_PHYS, CAT_SPEC, CAT_STATUS };
enum { TGT_ENEMY, TGT_SELF };

/* Statuts durables (restent après le combat) */
enum { ST_OK, ST_BRULE, ST_PARA, ST_POISON, ST_TOXIK, ST_SOMMEIL, ST_GEL, ST_KO };
extern const char *const status_name[];

enum { STAT_ATQ, STAT_DEF, STAT_ATS, STAT_DFS, STAT_VIT, STAT_PRE, STAT_ESQ, NB_STAGES };

enum {
    EF_NONE,
    EF_STATUS,     /* arg = statut infligé (cible), avec chance % */
    EF_CONFUSE,    /* confusion (cible) */
    EF_FLINCH,     /* apeure (cible) */
    EF_STAT,       /* stat (statid) modifiée de arg crans sur la cible de l'attaque */
    EF_STAT_SELF,  /* idem mais sur le lanceur (attaque offensive) */
    EF_DRAIN,      /* rend arg % des dégâts */
    EF_RECOIL,     /* perd arg % des dégâts */
    EF_HEAL,       /* soigne arg % des PV max */
    EF_REST,       /* soigne tout, dort 2 tours */
    EF_MULTI,      /* frappe 2 à 5 fois */
    EF_CRIT,       /* taux de critique élevé */
    EF_PRIO,       /* frappe en premier */
    EF_FIXED,      /* dégâts fixes = niveau du lanceur */
    EF_ALLUP,      /* +1 à toutes les stats (chance %) */
};

typedef struct {
    const char *name;
    uint8_t type, cat, power, acc, pp;
    uint8_t target;      /* TGT_ENEMY / TGT_SELF */
    uint8_t effect, chance;
    uint8_t statid;      /* pour EF_STAT* */
    int8_t arg;
} move_def_t;

extern const move_def_t moves[];
extern const int nb_moves;
#define MV_NONE   0
#define MV_LUTTE  1   /* quand plus aucun PP */

/* ---- Bestioles ----------------------------------------------------------- */

typedef struct {
    const char *name;
    uint8_t type1, type2;
    uint8_t hp, atk, def, ats, dfs, vit;
    uint8_t catch_rate, xp_yield;
    uint8_t evo_level, evo_to;   /* 0 : n'évolue pas */
    uint8_t plan, seed, stage;   /* dessin généré (best_gen.c) */
    uint8_t color1, color2;
    uint8_t sig_move, sig_level; /* attaque propre à la famille */
    const char *desc;
} species_t;

extern const species_t species[];
extern const int nb_species;   /* espèces 1..nb_species-1 ; 0 = case vide */

/* Gabarits de dessin (best_gen.c) */
enum { P_BLOB, P_BIPED, P_QUAD, P_BIRD, P_BUG, P_FISH, P_SERPENT, P_GOLEM,
       P_GHOST, P_PLANT, P_BAT, P_CRAB, P_DRAGON, P_COUNT };

/* Couleurs de base des bestioles */
enum { C_RED, C_ORANGE, C_YELLOW, C_LIME, C_GREEN, C_TEAL, C_CYAN, C_BLUE, C_NAVY,
       C_PURPLE, C_PINK, C_BROWN, C_TAN, C_GRAY, C_WHITE, C_BLACK, C_CREAM, C_GOLD,
       C_SKY, C_MINT, C_PLUM, C_RUST, C_SLATE, C_ICE, C_COUNT };

enum {
    SP_NONE,
    SP_BRINDILLE, SP_RAMURE, SP_SYLVESTRE,
    SP_BRAISOU, SP_FLAMBEAU, SP_PYRODRAC,
    SP_GOUTTIN, SP_TORRENTIN, SP_ABYSSAURE,
    SP_PIAF, SP_RAPACE, SP_AQUILON,
    SP_MULOT, SP_RATOR,
    SP_CHENILLOU, SP_COCOUF, SP_PAPILUME,
    SP_BOURDIN, SP_FRELONIX,
    SP_GLUON, SP_GLUTANTE,
    SP_CAILLOU, SP_ROCABIL, SP_MONTAGOR,
    SP_ETINCEL, SP_VOLTARO,
    SP_FLOCONNE, SP_GIVRELLE,
    SP_SPECTREL, SP_OMBRAGE, SP_CAUCHEMAR,
    SP_CHAMPI, SP_CHAMPIGNARD,
    SP_PINCETTE, SP_CARAPINCE,
    SP_FOUISSE, SP_FOUISSOR,
    SP_LUCINE, SP_PSYLIS, SP_ORACLYS,
    SP_FERRAILLE, SP_ROBOTIX, SP_TITANOX,
    SP_VIPEREAU, SP_VIPEREINE,
    SP_NOCTULE, SP_VAMPIRELLE,
    SP_YETINOU, SP_BLIZZARO,
    SP_MAGMOU, SP_VOLCANOR,
    SP_MEDULINE, SP_MEDUSIA,
    SP_FLEURETTE, SP_FLORABELLE,
    SP_CUMULO, SP_NIMBUS,
    SP_ANGUILEC, SP_ANGUITOR,
    SP_SABLON, SP_DUNOR,
    SP_CACTOU, SP_CACTOR,
    SP_PINGOUILLE, SP_EMPINGO,
    SP_COFFROU,
    SP_FEUFOLLET, SP_BRASILLON,
    SP_COLIMOU, SP_SPIRALOR,
    SP_LAPINOU, SP_LAPINOX,
    SP_RAINETTE, SP_CRAPAUDOR,
    SP_DRAKELET, SP_DRAKEON, SP_DRAKARION,
    SP_FOSSILIX, SP_AMMONOR,
    SP_AURORAX, SP_ZEPHYRION, SP_TECTONOR, SP_NOCTALIS,
    SP_COUNT
};

/* Bestiole possédée (20 octets, sauvegardée telle quelle) */
typedef struct {
    uint8_t sp, lv, status, sleep;
    uint16_t hp, ivs;            /* ivs : 6 x 2 bits + 4 bits de graine */
    uint32_t xp;
    uint8_t mv[4];
    uint8_t pp[4];
} mon_t;

int mon_stat(const mon_t *m, int stat);   /* STAT_ATQ..STAT_VIT */
int mon_maxhp(const mon_t *m);
uint32_t xp_for_level(int lv);
void mon_create(mon_t *m, int sp, int lv, uint32_t seed);
void mon_heal(mon_t *m);
/* Attaques apprises entre deux niveaux (inclus) : renvoie le nombre */
int learnset(int sp, int lv_from, int lv_to, uint8_t *out, int max);
int move_maxpp(int mv);

/* ---- Objets -------------------------------------------------------------- */

enum {
    IT_NONE,
    IT_BOCAL, IT_SUPER_BOCAL, IT_HYPER_BOCAL, IT_BOCAL_DORE,
    IT_TISANE, IT_SUPER_TISANE, IT_GRANDE_TISANE, IT_ELIXIR,
    IT_ANTIDOTE, IT_POMMADE, IT_DEGIVRANT, IT_REVEIL, IT_BAUME, IT_REMEDE,
    IT_PLUME, IT_GRANDE_PLUME, IT_HUILE, IT_BONBON,
    IT_PARFUM, IT_SUPER_PARFUM, IT_FIL,
    IT_PIERRE_FEU, IT_PIERRE_EAU, IT_PIERRE_FOUDRE, IT_PIERRE_LUNE,
    IT_KEY_FIRST,
    IT_HACHETTE = IT_KEY_FIRST, IT_LANTERNE, IT_PIOCHE, IT_BOUEE, IT_CRAMPONS, IT_PASSE,
    IT_COUNT
};

enum { IK_BALL, IK_HEAL, IK_CURE, IK_REVIVE, IK_PP, IK_LEVEL, IK_REPEL, IK_ESCAPE, IK_STONE, IK_KEY };

typedef struct {
    const char *name;
    uint16_t price;
    uint8_t kind, arg;
    uint8_t badges;      /* écussons nécessaires pour le trouver en boutique */
    const char *desc;
} item_def_t;

extern const item_def_t items[IT_COUNT];

/* ---- Dresseurs ----------------------------------------------------------- */

enum {
    TC_GAMIN, TC_FILLETTE, TC_RANDONNEUR, TC_NAGEUSE, TC_PECHEUR, TC_SAVANT,
    TC_RODEUR, TC_RODEUSE, TC_MAITRE, TC_MAITRESSE, TC_RIVAL, TC_ELITE,
    TC_CHAMPION, TC_SKIEUSE, TC_PILOTE, TC_MYSTIQUE, TC_CHEF, TC_DRESSEUR, TC_COUNT
};

typedef struct { uint8_t sp, lv; } tmon_t;

typedef struct {
    uint8_t cls;
    const char *name;
    uint8_t n;
    tmon_t team[6];
    const char *lose;   /* réplique à la défaite */
} trainer_t;

extern const trainer_t trainers[];
extern const int nb_trainers;
extern const char *const tclass_name[TC_COUNT];
extern const uint8_t tclass_look[TC_COUNT];   /* apparence (LOOK_*) */
extern const uint8_t tclass_pay[TC_COUNT];    /* argent par niveau */

/* ---- Sauvegarde ---------------------------------------------------------- */

#define PARTY_MAX 6
#define BOX_MAX   30
#define NB_FLAGS  192

typedef struct {
    uint32_t magic;
    uint8_t map, x, y, dir;
    uint8_t var, ret_map, ret_x, ret_y;
    uint8_t inn_map, inn_x, inn_y, inn_var;
    uint32_t money;
    uint32_t seconds;
    uint8_t badges, name_id, starter, party_n;
    uint8_t box_n, surf, look, pad0;
    uint16_t repel, steps;
    uint8_t flags[NB_FLAGS / 8];
    uint8_t beaten[32];          /* dresseurs battus, bit n = dresseur n */
    uint8_t bag[IT_COUNT];
    uint8_t seen[16], caught[16];
    mon_t party[PARTY_MAX];
    mon_t box[BOX_MAX];
} save_t;

#define SAVE_MAGIC 0x42455331UL   /* "BES1" */

extern save_t S;

static inline bool flag_get(int f) { return (S.flags[f >> 3] >> (f & 7)) & 1; }
static inline void flag_set(int f) { S.flags[f >> 3] |= 1 << (f & 7); }
static inline bool beaten_get(int t) { return (S.beaten[t >> 3] >> (t & 7)) & 1; }
static inline void beaten_set(int t) { S.beaten[t >> 3] |= 1 << (t & 7); }
static inline bool bit_get(const uint8_t *b, int n) { return (b[n >> 3] >> (n & 7)) & 1; }
static inline void bit_set(uint8_t *b, int n) { b[n >> 3] |= 1 << (n & 7); }
int badge_count(void);

void save_write(void);
bool save_load(void);
bool save_exists(void);
extern const char *const player_names[8];
#define PLAYER_NAME (player_names[S.name_id & 7])
#define RIVAL_NAME  "Basile"

/* ---- Hasard -------------------------------------------------------------- */

uint32_t rnd(void);
static inline int rnd_n(int n) { return (int)(rnd() % (uint32_t)n); }
void rnd_seed(uint32_t s);

/* ---- Entrées (best_ui.c) ------------------------------------------------- */

enum { DIR_DOWN, DIR_UP, DIR_LEFT, DIR_RIGHT, DIR_NONE };
extern const int8_t dir_dx[4], dir_dy[4];

typedef struct {
    int held_dir;        /* direction tenue (DIR_NONE au repos) */
    int dir;             /* direction appuyée cette image, avec répétition */
    bool a, b;           /* appuis de cette image */
    bool a_held, b_held;
} input_t;
extern input_t in;

/* Image suivante : présente gfx_fb, lit les entrées, renvoie le nombre de
 * pas de 60 Hz écoulés (1..4) */
int ui_frame(void);
void ui_reset(void);
extern uint32_t ui_ticks;     /* pas de 60 Hz depuis le lancement */

/* Scène de fond redessinée sous les boîtes de texte et les menus */
extern void (*ui_scene)(void);

/* ---- Boîtes et menus (best_ui.c) ----------------------------------------- */

#define COL_BOX      RGB565(248, 248, 240)
#define COL_BOX_EDGE RGB565(40, 56, 96)
#define COL_TEXT     RGB565(40, 40, 48)
#define COL_TEXT_DIM RGB565(130, 130, 140)
#define COL_SEL      RGB565(232, 80, 64)

void ui_box(int x, int y, int w, int h);
void ui_text(int x, int y, const char *s, uint16_t color);
int ui_text_w(const char *s);
/* Message dans la boîte du bas, mot à mot ; attend A ou B */
void ui_msg(const char *fmt, ...);
/* Message sans attente (affiché pendant ms millisecondes) */
void ui_msg_timed(int ms, const char *fmt, ...);
/* Liste verticale dans une boîte ; renvoie l'index choisi ou -1 (B) */
int ui_menu(int x, int y, int w, const char *const *opts, int n, int start);
/* Idem, avec un texte affiché dans la boîte du bas pendant le choix */
int ui_menu_caption(const char *caption, int x, int y, int w, const char *const *opts, int n, int start);
bool ui_yesno(const char *fmt, ...);
/* Choix d'une quantité 1..max ; prix unitaire affiché si price > 0 ; 0 = annulé */
int ui_quantity(int max, uint32_t price);
void ui_fade_out(void);
void ui_flash(uint16_t color, int frames);
void ui_hpbar(int x, int y, int w, int hp, int max);
/* Bande de texte formatée */
const char *ui_fmt(const char *fmt, ...);
void ui_wait_frames(int n);

/* ---- Sons ---------------------------------------------------------------- */

enum { MUS_NONE, MUS_TITLE, MUS_TOWN, MUS_ROUTE, MUS_CAVE, MUS_BATTLE, MUS_TRAINER,
       MUS_MASTER, MUS_VILLAIN, MUS_LEGEND, MUS_SKY, MUS_COUNT };
void music_play(int m);
void music_tick(void);
void sfx(int s);
enum { SFX_HEAL, SFX_ITEM, SFX_BADGE, SFX_LEVEL, SFX_EVOLVE, SFX_CATCH, SFX_FAINT,
       SFX_BUMP, SFX_HIT, SFX_SUPER, SFX_WEAK, SFX_DOOR, SFX_SHAKE, SFX_RUN };

/* ---- Sprites des bestioles (best_gen.c) ---------------------------------- */

#define MON_PX 48   /* côté d'un sprite généré */
/* Sprite (face ou dos) dans un cache : pointeur sur 48x48 indices, et la palette */
const uint8_t *mon_sprite(int sp, int back, const uint16_t **pal);
/* Dessin centré en bas sur (cx, by), taille de base size (réduite selon le stade) */
void mon_draw(int sp, int back, int cx, int by, int size, int flip, uint16_t fog_color, uint32_t fog);
int mon_draw_size(int sp, int size);

/* ---- Graphismes du monde (best_art.c) ------------------------------------ */

#define TILE 16
enum { LOOK_PLAYER, LOOK_PLAYER2, LOOK_MOM, LOOK_PROF, LOOK_RIVAL, LOOK_KID, LOOK_GIRL,
       LOOK_HIKER, LOOK_SWIM, LOOK_FISHER, LOOK_SCIENT, LOOK_RODEUR, LOOK_MASTER,
       LOOK_MASTER2, LOOK_ELDER, LOOK_NURSE, LOOK_CLERK, LOOK_BOSS, LOOK_SKIER,
       LOOK_PILOT, LOOK_MYSTIC, LOOK_GUARD, LOOK_LADY, LOOK_COUNT,
       LOOK_ITEM = 100, LOOK_MON = 101, LOOK_ROCK = 102 };

void art_tile(char t, int x, int y, uint32_t anim);
void art_person(int look, int dir, int frame, int x, int y);
void art_person_big(int look, int x, int y, int scale);
void art_item(int x, int y);
void art_char(const char *art, int w, int h, int x, int y, int scale, int flip, const uint16_t *lut);
bool tile_solid(char t);
extern uint16_t art_lut[128];
void art_init(void);
void art_bocal(int x, int y, int scale, int open);
void art_badge(int i, int x, int y);

/* ---- Cartes (best_maps.c) ------------------------------------------------ */

typedef struct {
    uint8_t x, y;
    uint8_t dest;          /* carte d'arrivée, ou MAP_RETURN */
    uint8_t dx, dy, var;
} warp_t;

enum {
    NK_TALK, NK_TRAINER, NK_ITEM, NK_NURSE, NK_SHOP, NK_EVENT, NK_GUARD, NK_SIGN,
    NK_MASTER, NK_LEGEND, NK_HOUSE
};
#define NPCF_VAR    1   /* arg += var * 2 (dresseurs d'un dojo) */
#define NPCF_WANDER 2   /* se promène */
#define NPCF_STILL  4   /* ne se tourne pas vers le joueur */

typedef struct {
    uint8_t x, y, look, dir;
    uint8_t kind, arg, flags;
    uint8_t hide_flag;     /* caché si ce drapeau est levé (0 = jamais) */
    uint8_t show_flag;     /* visible seulement si ce drapeau est levé (0 = toujours) */
    uint8_t sight;         /* dresseurs : portée du regard en cases */
    uint8_t vmask;         /* visible seulement si le bit var est levé (0 = toujours) */
    const char *text;
} npc_def_t;

/* Événements (NK_EVENT, arg) */
enum {
    EV_STARTER0, EV_STARTER1, EV_STARTER2, EV_PROF, EV_MOM, EV_BOIS_CHEF, EV_LANTERNE,
    EV_GIFT_LAPINOU, EV_BOUEE, EV_FOSSIL, EV_DOJO_HINT, EV_VOLCAN_CHEF, EV_MORGANE,
    EV_PORT_GIFT, EV_CRAMPONS, EV_DEX_PRIZE, EV_BRAISE_GUARD, EV_TOUR_GUARD, EV_LIGUE_GUARD,
    EV_BRUME_GUARD, EV_HEALER, EV_PASSE, EV_RIVAL_LAB
};

typedef struct { uint8_t sp, lo, hi, weight; } enc_t;

enum { TH_TOWN, TH_ROUTE, TH_FOREST, TH_CAVE, TH_SNOW, TH_BEACH, TH_VOLCANO, TH_SKY,
       TH_INDOOR, TH_DARK, TH_TOWER };

typedef struct {
    const char *name;
    uint8_t w, h;
    const char *rows;          /* h lignes de w tuiles, chacune suivie d'un '\\0' */
    char border;               /* tuile hors de la carte */
    uint8_t theme, music;
    uint8_t enc_lo;            /* indice dans le premier tableau de rencontres */
    const enc_t *grass; uint8_t n_grass;
    const enc_t *water; uint8_t n_water;
    const warp_t *warps; uint8_t n_warps;
    const npc_def_t *npcs; uint8_t n_npcs;
    int8_t conn[4];            /* carte voisine par bord (DIR_*), -1 = aucune */
    int8_t conn_off[4];        /* décalage ajouté à la coordonnée le long du bord */
    uint8_t dark;              /* sombre sans lanterne */
} map_t;

#define MAP_RETURN 0xFE
extern const map_t maps[];
extern const int nb_maps;

/* Cartes nommées (indices dans maps[]) */
enum {
    MAP_BOURG, MAP_ROUTE1, MAP_GALET, MAP_ROUTE2, MAP_BOIS, MAP_PORT, MAP_ROUTE3, MAP_GROTTE,
    MAP_FORGE, MAP_ROUTE4, MAP_GIVRE, MAP_FLOCON, MAP_LAC, MAP_BRAISE, MAP_VOLCAN, MAP_ROUTE5,
    MAP_CELESTE, MAP_BRUME, MAP_TOUR, MAP_LUMIERE, MAP_VICTOIRE, MAP_PLATEAU,
    MAP_HOME, MAP_LAB, MAP_HOUSE, MAP_INN, MAP_SHOP, MAP_DOJO, MAP_LIGUE, MAP_SANCTUAIRE,
    MAP_COUNT
};

/* Drapeaux d'histoire */
enum {
    F_NONE,
    F_STARTER, F_RIVAL1, F_BOCAUX, F_MOM_TALK, F_PARCEL,
    F_HACHETTE, F_LANTERNE, F_PIOCHE, F_BOUEE, F_CRAMPONS, F_PASSE,
    F_BOIS_RODEURS, F_RIVAL2, F_RIVAL3, F_RIVAL4, F_VOLCAN_RODEURS, F_TOUR_DONE,
    F_LEGEND1, F_LEGEND2, F_LEGEND3, F_ELITE1, F_ELITE2, F_ELITE3, F_CHAMPION,
    F_GIFT_EGG, F_GIFT_STONE, F_GIFT_FOSSIL, F_DEX_PRIZE, F_GALET_GIFT, F_PORT_GIFT, F_LEGEND4,
    F_ITEMS = 64            /* 64..191 : objets ramassés au sol */
};

/* Dresseurs de dojo et maîtres : indices de base dans trainers[] */
#define TR_DOJO_BASE    80    /* 8 dojos x 2 apprentis */
#define TR_MASTER_BASE  96    /* 8 maîtres */
#define TR_ELITE_BASE   104   /* 3 élites + champion */
#define TR_RIVAL_BASE   108   /* combats contre Basile : 3 x 4 (par starter) */
#define TR_BOSS_BASE    120

extern const char *const dojo_town[8];
extern const uint8_t dojo_type[8];
extern const char *const house_text[];
extern const int nb_house_text;

/* ---- Combats (best_battle.c) --------------------------------------------- */

enum { BR_WIN, BR_LOSE, BR_RUN, BR_CATCH };
/* Combat contre une bestiole sauvage ou un dresseur (trainer >= 0) */
int battle_wild(int sp, int lv, bool legend);
int battle_trainer(int trainer);
/* Après un combat : évolutions en attente */
void battle_evolutions(void);
extern uint8_t pending_evo[PARTY_MAX];

/* ---- Monde (best_world.c) ------------------------------------------------ */

void world_run(void);
void world_heal_party(void);
void world_party_menu(bool in_battle, int *chosen);
int  party_menu(int mode);    /* PARTY_* ; renvoie l'index choisi ou -1 */
enum { PARTY_VIEW, PARTY_PICK, PARTY_SWITCH_BATTLE, PARTY_ITEM };
void bag_add(int item, int n);
int  bag_menu(bool in_battle);  /* renvoie l'objet choisi en combat, ou 0 */
bool item_use_on(int item, mon_t *m, bool in_battle);
bool give_mon(int sp, int lv);  /* faux si équipe et boîte pleines */
void dex_mark(int sp, bool caught);
void evolve_screen(int slot, int to);
bool learn_move_prompt(mon_t *m, int mv);

#endif /* __BEST_H */
