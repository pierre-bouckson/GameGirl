#ifndef __FILOU_GAME_H
#define __FILOU_GAME_H

/* Filou, partie interne : état de la partie partagé entre la simulation
 * (filou_sim.c, sans matériel), le rendu (filou_draw.c), les décors et les
 * dessins (filou_art.c), les niveaux (filou_levels.c) et la boucle de jeu
 * (filou.c : écrans, boutons, sons, records).
 *
 * Coordonnées du monde en pixels : x vers la droite, y vers le bas, le haut
 * de la ligne 0 de la carte en y = 0. À l'écran, la carte commence sous le
 * bandeau du haut (FL_HUD_H). */

#include <stdint.h>

#define FL_HZ        60      /* pas de simulation fixe */
#define FL_TILE      16      /* taille d'une case de la carte, en pixels */
#define FL_MAP_H     18      /* lignes de la carte (18 x 16 = 288 px) */
#define FL_MAP_W_MAX 320     /* colonnes au plus (20 tronçons) */
#define FL_HUD_H     32      /* bandeau du score en haut de l'écran */
#define FL_VIEW_W    240
#define FL_VIEW_H    288     /* hauteur de la vue sous le HUD (18 cases) */
#define FL_MAP_CELLS (FL_MAP_H * FL_MAP_W_MAX)   /* cases de la carte, en largeur ou en hauteur */
#define FL_VERT_W    15      /* largeur d'un niveau vertical (l'écran) */
#define FL_NB_WORLDS 11
#define FL_PER_WORLD 4      /* le 4e niveau de chaque monde est un boss */
#define FL_NB_LEVELS (FL_NB_WORLDS * FL_PER_WORLD)
#define FL_NB_STARS  3       /* étoiles cachées par niveau */
#define FL_NB_WARP   8       /* terriers par niveau */
#define FL_NB_ENT    96      /* ennemis, bonus, plateformes, boules de feu */
#define FL_NB_PART   48      /* débris, étincelles, points */
#define FL_NB_BUMP   4       /* blocs qui sautent quand on les cogne */
#define FL_NB_CANNON 16      /* canons par niveau */
#define FL_NB_FCLOUD 12      /* nuages fragiles et plateformes qui s'effondrent en même temps */
/* Blocs clignotants, cycle de 300 pas : le violet est plein de 0 à 170, le bleu de 150 à 20
 * (les deux le sont 20 pas à chaque échange, le temps de sauter de l'un à l'autre) */
#define FL_BLINK_PH(steps) ((steps) % 300u)
#define FL_BLINK_A_ON(ph)  ((ph) < 170u)
#define FL_BLINK_B_ON(ph)  ((ph) >= 150u || (ph) < 20u)
#define FL_BLINK_WARN(ph, a) ((a) ? ((ph) >= 135u && (ph) < 170u) : ((ph) >= 285u || (ph) < 20u))
/* Piques à éclipse : sorties ou non (le dessin les montre à moitié juste avant) */
/* la vague avance vers la droite à peu près à la vitesse de Filou : on peut la suivre */
#define FL_SPIKE_PHASE(steps, col) (((steps) + 160000u - (uint32_t)(col) * 12u) % 160u)
#define FL_SPIKE_OUT(steps, col) (FL_SPIKE_PHASE(steps, col) < 70u)
#define FL_PRICE_LIFE  30     /* boutique, en diamants */
#define FL_PRICE_BERRY 25
#define FL_PRICE_CHILI 50
#define FL_PRICE_LION  800
#define FL_PRICE_DINO  1500
#define FL_WORLD_BONUS 250    /* toutes les étoiles d'un monde */
#define FL_MAX_EXTRA   9      /* vies achetées d'avance, au plus */
#define FL_STAR_STEPS 480    /* 8 s d'invincibilité avec l'étoile arc-en-ciel */

/* ---- Cases de la carte --------------------------------------------------------- */

typedef enum {
    T_EMPTY = 0,
    T_GROUND,      /* '#' terre (herbe dessus si l'air est au-dessus) */
    T_STONE,       /* 'X' bloc de pierre, incassable */
    T_BRICK,       /* 'B' brique : cassée par Filou grand */
    T_QGEM,        /* '?' bloc bonus : une gemme */
    T_QPOWER,      /* '!' bloc bonus : baie (petit) ou piment (grand) */
    T_QLIFE,       /* '+' bloc bonus : un cœur = une vie */
    T_QMULTI,      /* '$' brique à gemmes : jusqu'à 8 gemmes */
    T_USED,        /* bloc bonus vidé */
    T_PLANK,       /* '=' planche : traversable par en dessous */
    T_GEM,         /* 'o' gemme à ramasser */
    T_SPIKE,       /* '^' piquants */
    T_SPRING,      /* 'J' ressort */
    T_COL_TOP,     /* 'T' chapiteau de colonne */
    T_COL,         /* 'I' colonne */
    T_LAVA_TOP,    /* '~' surface de lave (ou d'eau glacée) : mortelle */
    T_LAVA,        /* '%' lave */
    T_CHECK,       /* 'C' lanterne de point de passage */
    T_CHECK_ON,    /* lanterne allumée */
    T_DOOR,        /* 'D' portail de fin (case du bas, il fait 2 cases de haut) */
    T_DECO_BUSH,   /* '*' buisson (décor) */
    T_DECO_TUFT,   /* ',' touffe (décor) */
    T_DECO_SIGN,   /* '>' panneau (décor) */
    T_QGIANT,      /* 'M' bloc bonus : gland géant */
    T_SWITCH,      /* 'P' bloc interrupteur : échange les blocs rouges et bleus */
    T_RED_ON,      /* 'Q' bloc rouge plein (au départ) */
    T_RED_OFF,     /* 'q' bloc rouge en pointillés : traversable */
    T_BLUE_ON,     /* bloc bleu plein */
    T_BLUE_OFF,    /* 'b' bloc bleu en pointillés (au départ) */
    T_WARP,        /* '1'..'9' terrier : bas dessus pour aller à l'autre du même chiffre */
    T_STAR,        /* '&' étoile cachée (3 par niveau) */
    T_GATE,        /* 'W' grille : s'ouvre quand le boss est battu */
    T_QSTAR,       /* 'U' bloc bonus (comme '?') : étoile arc-en-ciel */
    T_PIPE_TL,     /* '[' ']' bouche d'un tuyau de 2 cases de large ('(' ')' : avec une plante) */
    T_PIPE_TR,
    T_PIPE_L,      /* '{' '}' corps du tuyau */
    T_PIPE_R,
    T_CANNON,      /* 'V' canon : tire des roquettes vers Filou */
    T_TRAMP,       /* 'j' trampoline (plusieurs à la suite = une grande toile) : rebondit toujours pareil, ~5,5 cases */
    T_CLOUD,       /* 'c' petit nuage : traversable par en dessous */
    T_FCLOUD,      /* 'f' nuage rose fragile : se dissipe peu après qu'on s'y pose */
    T_FCLOUD_OFF,  /* nuage fragile dissipé, revient plus tard */
    T_CRUMBLE,     /* 'L' plateforme qui s'effondre peu après qu'on s'y pose, revient plus tard */
    T_CRUMBLE_OFF,
    T_FAN,         /* 'F' ventilateur : le vent soulève Filou jusqu'à 7 cases au-dessus */
    T_CONV_R,      /* 'Y' tapis roulant vers la droite */
    T_CONV_L,      /* 'y' tapis roulant vers la gauche */
    T_SPIKE_T,     /* 'N' piques qui sortent et rentrent (FL_SPIKE_OUT) */
    T_BLINK_A,     /* 'E' bloc violet : plein une période sur deux */
    T_BLINK_A_OFF,
    T_BLINK_B,     /* 'e' bloc bleu ciel : plein quand le violet est vide */
    T_BLINK_B_OFF,
    T_WATER,       /* 'w' eau : Filou y nage (A = une brasse) */
    T_NB
} tile_t;

/* ---- Entités ---------------------------------------------------------------------- */

typedef enum {
    E_NONE = 0,
    E_SLIME,       /* 's' gelée : marche, tombe des bords, s'écrase */
    E_HEDGEHOG,    /* 'h' hérisson : piquant dessus, fait demi-tour au bord */
    E_BIRD,        /* 'p' oiseau : vole vers la gauche en ondulant */
    E_BAT,         /* 'a' chauve-souris : pendue au plafond, plonge sur Filou */
    E_BEETLE,      /* 'k' scarabée : rapide, rentre dans sa carapace */
    E_PLAT_H,      /* 'm' plateforme qui va et vient horizontalement */
    E_PLAT_V,      /* 'n' plateforme qui monte et descend */
    E_BERRY,       /* baie : Filou grandit */
    E_CHILI,       /* piment : boules de feu */
    E_HEART,       /* cœur : une vie */
    E_FIREBALL,    /* boule de feu de Filou */
    E_ACORN,       /* gland géant : Filou devient géant quelques secondes */
    E_BOSS,        /* 'Z' Baron Blaireau, gardien de fin de monde */
    E_SUPER,       /* étoile arc-en-ciel : Filou brille et devient invincible */
    E_ROCKET,      /* roquette tirée par un canon : vole tout droit, s'écrase */
    E_PLANT,       /* plante carnivore : sort de son tuyau et y rentre */
    E_CRUSHER,     /* 'H' écraseur : tombe quand Filou passe dessous, remonte lentement */
    E_FIREBAR,     /* 'R' chaîne de feu qui tourne autour d'un bloc */
    E_LAVABALL,    /* 'O' boule de lave qui jaillit du bas de l'écran */
    E_GHOST,       /* 'g' fantôme : avance quand Filou lui tourne le dos */
    E_FROG,        /* 'r' grenouille : saute vers Filou */
    E_STORM,       /* 'z' nuage d'orage : suit Filou et lâche des éclairs */
    E_BOLT,        /* éclair du nuage d'orage */
    E_FISH,        /* 'u' poisson : nage de long en large */
    E_JELLY,       /* 'G' méduse : monte et descend, ne s'écrase pas */
    E_NB
} ent_type_t;

/* États communs des ennemis */
enum { ES_ALIVE = 0, ES_SQUASHED, ES_FALLING, ES_EMERGE, ES_SHELL, ES_SHELL_SLIDE, ES_WAIT, ES_SWOOP };

typedef struct {
    float x, y;            /* coin haut-gauche de la boîte de collision */
    float vx, vy;
    float ox, oy;          /* point de départ (plateformes, chauve-souris) */
    int16_t w, h;
    int16_t timer;
    uint8_t type;          /* ent_type_t */
    uint8_t state;
    int8_t dir;            /* -1 gauche, 1 droite */
    uint8_t on_ground;
    uint8_t awake;         /* réveillée quand elle arrive près de l'écran */
} ent_t;

/* ---- Particules ---------------------------------------------------------------------- */

typedef enum { P_NONE = 0, P_DEBRIS, P_SPARK, P_GEM, P_SCORE, P_DUST } part_type_t;

typedef struct {
    float x, y, vx, vy;
    int16_t life;
    uint8_t type;
    uint8_t frame;         /* débris : variante ; points : index dans score_values */
} part_t;

/* ---- Filou ------------------------------------------------------------------------- */

enum { FORM_SMALL = 0, FORM_BIG, FORM_FIRE };

typedef struct {
    float x, y;            /* coin haut-gauche de la boîte */
    float vx, vy;
    int16_t w, h;
    uint8_t form;
    int8_t dir;
    uint8_t on_ground;
    uint8_t crouch;
    uint8_t jump_held;     /* saut en cours, A toujours tenu */
    uint8_t stomp_chain;   /* ennemis écrasés sans toucher le sol */
    uint8_t prev_jump;     /* A tenu au pas précédent */
    uint8_t spring;        /* propulsé par un ressort, jusqu'au sommet */
    uint8_t swim;          /* dans l'eau */
    int8_t coyote;         /* pas restants pour sauter après avoir quitté un bord */
    int8_t jump_buf;       /* appui sur A mémorisé juste avant d'atterrir */
    int16_t inv;           /* invincibilité après un coup (pas) */
    int16_t grow;          /* animation de changement de forme (pas) */
    int16_t fire_cool;
    int16_t throw_anim;
    int16_t riding;        /* plateforme sous Filou, ou -1 */
    float run_anim;        /* phase de l'animation de course */
    float safe_x, safe_y;  /* dernier sol sûr (mode facile) */
    int8_t wall;           /* glisse contre un mur : -1 à gauche, 1 à droite, 0 non */
    int8_t wall_lock;      /* pas sans contrôle après un saut mural */
    uint8_t pound;         /* attaque piquée : 1 = suspendu, 2 = chute */
    uint8_t pound_t;
    uint8_t prev_down;
    int16_t giant;         /* pas restants en géant (0 = taille normale) */
    int16_t star;          /* pas restants d'invincibilité arc-en-ciel */
} player_t;

typedef struct {
    float move;            /* -1..1 : gauche / droite */
    uint8_t jump;          /* A tenu */
    uint8_t fire;          /* front montant de B */
    uint8_t down;          /* stick vers le bas : s'accroupir */
} finput_t;

/* ---- Niveaux ------------------------------------------------------------------------ */

enum { TH_MEADOW = 0, TH_CAVE, TH_DESERT, TH_NIGHT, TH_FOREST, TH_SNOW, TH_SKY, TH_VOLCANO,
       TH_FACTORY, TH_CANDY, TH_WATER, TH_NB };

/* Options d'un niveau fait de tronçons */
#define LF_CEIL  (1u << 0)   /* plafond de terre sur les 2 lignes du haut */
#define LF_LAVA  (1u << 1)   /* les trous du sol sont remplis de lave */
#define LF_ICE   (1u << 2)   /* sol glissant */
#define LF_WATER (1u << 4)   /* tout le niveau est sous l'eau */
#define LF_VERT  (1u << 3)   /* niveau vertical : étages de 15 colonnes empilés, de bas en haut */

/* Un niveau est soit dessiné en entier (rows), soit une suite de tronçons de
 * 16 colonnes (chunks, voir filou_levels.c) */
typedef struct {
    const char *name;
    uint8_t theme;
    uint8_t flags;         /* LF_* */
    uint16_t time;         /* secondes */
    const char *chunks;    /* NULL si rows */
    const char *rows[FL_MAP_H];
} level_t;

#define FL_AT(g, r, c) ((g)->map[(r) * (g)->w + (c)])

extern const level_t fl_levels[FL_NB_LEVELS];
extern const char *const fl_world_names[FL_NB_WORLDS];
/* Remplit map (FL_MAP_CELLS, ligne après ligne) de caractères de la légende,
 * renvoie la largeur en colonnes et met la hauteur dans *h */
int fl_build_level(int level, char *map, int *h);

/* ---- Partie --------------------------------------------------------------------------- */

enum { GS_PLAY = 0, GS_DYING, GS_CLEAR, GS_TIMEUP, GS_WARP };

/* Événements d'un pas (sons), cumulés dans game_t.events */
#define EV_JUMP    (1u << 0)
#define EV_GEM     (1u << 1)
#define EV_STOMP   (1u << 2)
#define EV_BUMP    (1u << 3)
#define EV_BREAK   (1u << 4)
#define EV_ITEM    (1u << 5)    /* un bonus sort d'un bloc */
#define EV_GROW    (1u << 6)
#define EV_FIRE    (1u << 7)
#define EV_HURT    (1u << 8)
#define EV_DIE     (1u << 9)
#define EV_LIFE    (1u << 10)
#define EV_CLEAR   (1u << 11)
#define EV_CHECK   (1u << 12)
#define EV_SPRING  (1u << 13)
#define EV_KICK    (1u << 14)   /* ennemi touché par le feu, carapace lancée */
#define EV_TICK    (1u << 15)   /* décompte du temps restant en fin de niveau */
#define EV_HURRY   (1u << 16)   /* plus que 60 s */
#define EV_POUND   (1u << 17)   /* attaque piquée au sol */
#define EV_WARP    (1u << 18)   /* entre dans un terrier */
#define EV_STAR    (1u << 19)   /* étoile ramassée */
#define EV_SWITCH  (1u << 20)   /* blocs rouges et bleus échangés */
#define EV_GIANT   (1u << 21)   /* devient géant */
#define EV_BOSSHIT (1u << 22)   /* boss touché */
#define EV_BOSSWIN (1u << 23)   /* boss battu, grilles ouvertes */
#define EV_WALLJ   (1u << 24)   /* saut mural */
#define EV_SUPER   (1u << 25)   /* étoile arc-en-ciel attrapée */
#define EV_CANNON  (1u << 26)   /* un canon tire */
#define EV_TRAMP   (1u << 27)   /* rebond sur un trampoline */
#define EV_SWIM    (1u << 28)   /* une brasse */

typedef struct {
    int16_t col, row;
    int16_t timer;
} bump_t;

typedef struct {
    int16_t col, row;
    int16_t left;          /* gemmes restantes */
} multi_t;

typedef struct {
    int level;
    int theme;
    int w, h;                               /* colonnes, lignes */
    uint8_t map[FL_MAP_CELLS];              /* ligne après ligne : FL_AT(g, r, c) */
    multi_t multi[4];                       /* briques à gemmes entamées */
    int16_t spring_col, spring_row, spring_anim;
    player_t p;
    ent_t e[FL_NB_ENT];
    int nb_ent;
    part_t parts[FL_NB_PART];
    bump_t bumps[FL_NB_BUMP];
    float cam_x, cam_y;
    float start_x, start_y;                 /* départ ou dernière lanterne */
    int checkpoint;                         /* une lanterne a été allumée */
    int door_col, door_row;
    uint32_t score;
    int gems, lives;
    int time_left;                          /* secondes ; < 0 = pas de chrono (facile) */
    int time_sub;                           /* pas écoulés dans la seconde */
    int state, state_steps;
    uint32_t steps;                         /* compteur global (animations) */
    uint32_t events;
    int easy;
    int bonus_left;                         /* temps restant à convertir en points */
    int flags;                              /* LF_* du niveau */
    int sw_red;                             /* 1 : blocs rouges pleins, bleus vides */
    int nb_warp;
    struct { int16_t col, row; uint8_t id; } warp[FL_NB_WARP];
    int16_t warp_to;                        /* terrier d'arrivée pendant GS_WARP */
    int nb_star;
    struct { int16_t col, row; } star[FL_NB_STARS];
    uint8_t stars_got;                      /* bits des étoiles ramassées cette fois */
    uint8_t stars_saved;                    /* bits déjà enregistrés (dessinées en creux) */
    int boss;                               /* index de l'entité boss, ou -1 */
    int boss_hp, boss_max;
    int boss_fire;                          /* boules de feu reçues (4 = un coup) */
    int nb_cannon;
    struct { int16_t col, row; } cannon[FL_NB_CANNON];
    struct { int16_t col, row, timer; uint8_t crumble; } fcloud[FL_NB_FCLOUD];   /* timer 0 = libre */
    int has_blink, blink_pending;           /* blocs clignotants dans le niveau, échange en retard */
    int16_t tramp_col, tramp_row, tramp_anim;
    int skin;                               /* SKIN_* porté */
    uint32_t bank;                          /* diamants en banque (affichés avec gems) */
} game_t;

/* Valeurs affichées par les particules P_SCORE */
extern const uint16_t fl_score_values[];

/* ---- filou_sim.c ---------------------------------------------------------------------- */

/* Nouvelle partie : score, vies, gemmes à zéro */
void fs_new_game(game_t *g, int easy);
/* Charge un niveau (garde score, vies, gemmes) ; keep_checkpoint repart de la
 * dernière lanterne allumée */
void fs_load_level(game_t *g, int level, int keep_checkpoint);
void fs_step(game_t *g, const finput_t *in);
int fs_solid(const game_t *g, int col, int row);
tile_t fs_tile(const game_t *g, int col, int row);

/* ---- filou_draw.c --------------------------------------------------------------------- */

void fd_level_init(int theme);              /* prépare les cases de ce thème */
void fd_scene(const game_t *g);             /* fond, carte, entités, Filou */
void fd_hud(const game_t *g);
void fd_background(int theme, float cam_x, uint32_t steps);
/* Filou seul, pied en (x, y) à l'écran, pour les menus */
void fd_player_sprite(int x, int y, int form, int dir, int frame, int big_scale);
void fd_set_skin(int skin);                 /* costume des écrans (titre, intro, fin) */
void fd_title(uint32_t ms, uint32_t best, int easy, int choice, uint32_t bank);
/* Boutique : articles dans l'ordre de shop_item_t */
typedef enum { IT_LIFE = 0, IT_BERRY, IT_CHILI, IT_FOX, IT_LION, IT_DINO, IT_GOLD, IT_NB } shop_item_t;
void fd_shop(int sel, uint32_t bank, int extra_lives, int start_form, uint32_t owned, int worn,
             const char *msg, uint32_t ms);
void fd_world_bonus(int world, int amount, uint32_t ms);
void fd_level_select(int level, int unlocked, int easy, uint32_t ms, uint8_t stars);
void fd_level_intro(const game_t *g);
void fd_clear_banner(const game_t *g);
void fd_game_over(uint32_t score, uint32_t best, int record, int easy, uint32_t ms);
void fd_ending(uint32_t score, uint32_t best, int record, int easy, uint32_t ms, int gold_new);
/* "3-2" : monde et niveau de l'index */
void fd_level_label(int level, char *buf);

/* ---- filou_art.c ---------------------------------------------------------------------- */

/* Dessin en caractères : chaque caractère est une couleur de la table de
 * couleurs ('.' et ' ' = transparent). w x h caractères, ligne par ligne. */
typedef struct {
    uint8_t w, h;
    const char *pix;
} art_t;

extern uint16_t fa_lut[128];                /* couleurs des caractères, selon le thème */
void fa_set_theme(int theme);               /* remplit fa_lut */
/* Costumes de Filou */
enum { SKIN_FOX = 0, SKIN_LION, SKIN_DINO, SKIN_GOLD, SKIN_NB };
/* Fourrure selon le costume (et la forme pour le renard), écharpe selon la forme */
void fa_set_player_colors(int form, int skin);
/* Dessine un art_t à l'écran (coin haut-gauche), retourné si flip */
void fa_draw(const art_t *a, int x, int y, int flip);
/* Idem en remplaçant toutes les couleurs par color (clignotement) */
void fa_draw_flat(const art_t *a, int x, int y, int flip, uint16_t color);

/* Filou : petit 16 x 16, grand 16 x 24 */
/* Filou : petit 16 x 18, grand 16 x 24 */
enum { PF_STAND = 0, PF_RUN1, PF_RUN2, PF_RUN3, PF_JUMP, PF_SKID, PF_CROUCH, PF_THROW, PF_DEAD, PF_NB };
/* Dessins d'un costume, petit (16 x 18) ou grand (16 x 24), indexés par PF_* */
const art_t *fa_player(int skin, int big);

extern const art_t fa_slime[4];             /* 2 pas, écrasée, en saut ; 24 x 20 */
extern const art_t fa_hedgehog[2];          /* 24 x 20 */
extern const art_t fa_bird[2];              /* 24 x 18 */
extern const art_t fa_bat[3];               /* pendue + 2 battements ; 24 x 18 */
extern const art_t fa_beetle[3];            /* 2 pas + carapace ; 24 x 20 */
extern const art_t fa_berry, fa_chili, fa_heart, fa_fireball[2];
extern const art_t fa_gem[4];               /* rotation */
extern const art_t fa_debris;
extern const art_t fa_acorn, fa_star, fa_star_small;
/* Fourrure arc-en-ciel (étoile) : teinte 0..359 */
void fa_set_player_rainbow(int hue);
/* Couleur d'une teinte 0..359, composantes entre lo et hi (0..255) */
uint16_t fa_hue(int hue, int lo, int hi);
extern const art_t fa_boss[3];              /* 2 pas + touché, 32 x 32 */
extern const art_t fa_plat;                 /* un tiers de plateforme mobile (16 x 8) */
extern const art_t fa_rocket;               /* 16 x 10, tournée vers la droite */
extern const art_t fa_plant[2];             /* bouche ouverte, fermée ; 16 x 24 */
extern const art_t fa_crusher[2];           /* calme, en colère ; 24 x 24 */
extern const art_t fa_flame[2];             /* 8 x 8 */
extern const art_t fa_lavaball[2];          /* 12 x 12 */
extern const art_t fa_ghost[2];             /* qui avance, qui se cache ; 16 x 16 */
extern const art_t fa_frog[2];              /* assise, en saut ; 16 x 12 */
extern const art_t fa_storm[2];             /* calme, qui se charge ; 24 x 16 */
extern const art_t fa_bolt;                 /* 8 x 16 */
extern const art_t fa_fish[2];              /* 20 x 14 */
extern const art_t fa_jelly[2];             /* 16 x 20 */

/* Cases de 16 x 16, indexées par l'enum fa_tile_img */
enum {
    TI_GRASS = 0, TI_DIRT, TI_GRASS_L, TI_GRASS_R, TI_STONE, TI_BRICK,
    TI_Q0, TI_Q1, TI_Q2, TI_USED, TI_PLANK, TI_SPIKE, TI_SPRING, TI_SPRING_DOWN,
    TI_COL_TOP, TI_COL, TI_LAVA_TOP0, TI_LAVA_TOP1, TI_LAVA, TI_CHECK, TI_CHECK_ON,
    TI_BUSH, TI_TUFT, TI_SIGN, TI_QGIANT, TI_SWITCH, TI_RED_ON, TI_RED_OFF, TI_BLUE_ON,
    TI_BLUE_OFF, TI_WARP, TI_GATE, TI_PIPE_TL, TI_PIPE_TR, TI_PIPE_L, TI_PIPE_R, TI_CANNON,
    TI_TRAMP, TI_TRAMP_DOWN, TI_CLOUD, TI_FCLOUD, TI_CRUMBLE, TI_FAN0, TI_FAN1, TI_CONV0, TI_CONV1,
    TI_CONV2, TI_CONV3, TI_SPIKE_IN, TI_SPIKE_HALF, TI_BLINK_A, TI_BLINK_A_OFF, TI_BLINK_B, TI_BLINK_B_OFF,
    TI_TRAMP_L, TI_TRAMP_L_DOWN, TI_TRAMP_M, TI_TRAMP_M_DOWN, TI_TRAMP_R, TI_TRAMP_R_DOWN, TI_NB
};
extern const art_t fa_tiles[TI_NB];

#endif /* __FILOU_GAME_H */
