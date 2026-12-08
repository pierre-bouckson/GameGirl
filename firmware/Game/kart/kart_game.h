#ifndef __KART_GAME_H
#define __KART_GAME_H

/* Turbo Kart, partie interne : état de la course partagé entre la simulation
 * (kart_sim.c, sans matériel), le rendu (kart_draw.c) et la boucle de jeu
 * (kart.c, menus, boutons, sons, records). */

#include <stdint.h>
#include "kart_assets.h"
#include "mode7.h"

#define KART_LAPS      3
#define KART_HZ        60                  /* pas de simulation fixe */
#define KART_DT        (1.0f / KART_HZ)
#define KART_NB_PARTS  96

/* Caméra de poursuite */
#define CAM_DIST     50.0f
#define CAM_HEIGHT   36.0f
#define CAM_FOCAL    200.0f
#define CAM_HORIZON  120

typedef struct {
    const char *name;
    uint8_t speed, accel, handling;   /* 1..5 */
} kdriver_t;

extern const kdriver_t kart_drivers[KART_NB_DRIVERS];

typedef struct {
    float steer;          /* -1 (gauche) .. 1 (droite) */
    uint8_t accel;        /* accélérateur */
    uint8_t brake;        /* frein / marche arrière */
    uint8_t drift;        /* B tenu : saut puis dérapage */
} kinput_t;

typedef struct {
    float x, y;           /* texels */
    float vx, vy;         /* texels / s */
    float heading;        /* radians */
    float z, vz;          /* saut */
    float steer_vis;      /* braquage affiché, lissé */
    int8_t drift_dir;     /* 0, -1 gauche, 1 droite */
    uint8_t drift_level;  /* 0, 1 étincelles bleues, 2 orange */
    uint8_t drift_held;   /* état précédent de B (front montant) */
    float drift_charge;   /* s */
    float boost;          /* s d'accélération restante */
    float bump;           /* secousse après un choc */
    uint8_t surface;      /* KC_* sous le kart */
    uint8_t driver;       /* index dans kart_drivers */
    uint8_t human;        /* piloté par le joueur */

    /* progression */
    int16_t cp;           /* point de la ligne médiane le plus proche */
    int8_t lap;           /* tours bouclés (-1 avant la première ligne) */
    float progress;       /* lap * N + cp + fraction : sert au classement */
    uint32_t finish_steps;/* 0 = pas arrivé */
    uint32_t lap_start;   /* pas de simulation au début du tour */
    uint32_t best_lap;    /* meilleur tour, en pas */
    uint8_t rank;         /* 1..6 */

    /* pilote automatique */
    float ai_skill;       /* 0.85..1 */
    float ai_phase;
    float ai_mul;         /* vitesse max, avec l'élastique */
} kart_t;

typedef struct {
    float x, y, z, vx, vy, vz;
    float life, life0;
    uint16_t color;
    uint8_t size;         /* rayon en 1/4 de texel */
} kpart_t;

enum { RS_INTRO, RS_COUNTDOWN, RS_RACE, RS_FINISH };

/* Événements d'un pas, pour les sons et les messages (kart.c) */
enum {
    EV_BEEP = 1 << 0, EV_GO = 1 << 1, EV_LAP = 1 << 2, EV_FINAL_LAP = 1 << 3,
    EV_FINISH = 1 << 4, EV_BOOST = 1 << 5, EV_BUMP = 1 << 6, EV_DRIFT_LVL = 1 << 7,
    EV_HOP = 1 << 8, EV_WRONG_WAY = 1 << 9,
};

typedef struct {
    int track_id;
    const ktrack_t *trk;
    int n;                       /* points de la ligne médiane */
    kart_t k[KART_NB_DRIVERS];
    int player;                  /* index du kart du joueur, -1 en démo */
    int focus;                   /* kart suivi par la caméra */
    int easy;
    int state;
    uint32_t state_steps;        /* pas depuis le début de l'état */
    uint32_t race_steps;         /* pas depuis le départ */
    uint32_t events;             /* EV_* du dernier pas */
    int nb_finished;
    float time;                  /* secondes depuis le début (animations) */

    /* caméra */
    float cam_x, cam_y, cam_a, cam_focal, cam_shake;

    /* message au centre de l'écran */
    char msg[24];
    float msg_t;
    uint16_t msg_col;
    float wrong_t;               /* temps passé à l'envers */

    kpart_t parts[KART_NB_PARTS];
    int part_next;
    uint32_t rng;
} race_t;

/* ---- kart_sim.c ------------------------------------------------------------ */
void kr_init(race_t *r, int track, int player_driver, int easy);
void kr_step(race_t *r, const kinput_t *in);
void kr_camera(const race_t *r, m7_cam_t *cam);
int  kr_coll(const ktrack_t *t, float x, float y);
uint8_t kr_ground(const ktrack_t *t, float x, float y);   /* index de palette du sol */
float kr_race_time(uint32_t steps);                        /* secondes */

/* ---- kart_draw.c ----------------------------------------------------------- */
void kd_init(int track);                   /* palettes de brume et des pilotes */
void kd_scene(const race_t *r, const m7_cam_t *cam);
void kd_hud(const race_t *r);
void kd_minimap(const ktrack_t *t, const race_t *r, int x, int y, int scale);
const uint16_t *kd_driver_pal(int driver);
void kd_kart_sprite(int driver, int frame, int flip, int cx, int by, float scale, uint32_t fog);
void kd_format_time(char *buf, uint32_t steps);

/* ---- kart_ui.c : écrans (dessin seulement) --------------------------------- */
void ku_title(uint32_t ms, int easy);
void ku_track_select(int track, uint32_t best_ms, int easy, uint32_t ms);
void ku_driver_select(int sel, float t);
void ku_results(const race_t *r, int record, uint32_t ms);
void ku_format_record(char *buf, uint32_t ms);

#endif /* __KART_GAME_H */
