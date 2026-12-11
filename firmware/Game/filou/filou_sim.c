/* Filou : simulation (Filou, ennemis, bonus, blocs, caméra), à pas fixes de
 * 1/60 s. Aucun accès au matériel : tout arrive par finput_t, tout repart par
 * game_t (et game_t.events pour les sons). */
#pragma GCC optimize("O2")

#include <math.h>
#include <string.h>
#include "filou_game.h"

/* ---- Réglages ----------------------------------------------------------------- */

#define GRAV        0.50f    /* px / pas² */
#define GRAV_HOLD   0.20f    /* en montée, A tenu : saut plus haut */
#define MAX_FALL    5.5f
#define MOVE_MAX    2.3f     /* stick à fond ; plus lent s'il est peu incliné (pas de course) */
#define ACC_GROUND  0.07f
#define ACC_AIR     0.08f
#define AIR_TURN    0.20f    /* demi-tour en l'air : freine vite dans l'autre sens */
#define FRICTION    0.08f
#define SKID        0.16f
#define JUMP_V      5.25f
#define JUMP_V_RUN  0.2f     /* bonus par px/pas de vitesse */
#define STOMP_V     3.8f
#define STOMP_V_A   6.0f     /* rebond sur un ennemi avec A tenu */
#define SPRING_V    7.2f
#define INV_STEPS   120
#define FIRE_MAX    2
#define WALL_SLIDE  1.3f     /* chute maximale en glissant contre un mur */
#define WALL_JUMP_VX 2.3f
#define POUND_WAIT  12       /* pas suspendu avant l'attaque piquée */
#define POUND_V     7.0f
#define GIANT_STEPS 600      /* 10 s en géant */
#define GIANT_W     20
#define GIANT_H     44
#define ICE_ACC     0.35f    /* sol glissant : accélération et freinage réduits */
#define ICE_FRIC    0.2f
#define TRAMP_V     6.0f     /* trampoline : toujours le même rebond, ~5,5 cases */
#define ROCKET_V    1.5f
#define CANNON_EVERY 210     /* pas entre deux tirs d'un canon */
#define FCLOUD_HOLD 40       /* pas posé sur un nuage fragile avant qu'il se dissipe */
#define FCLOUD_BACK 180      /* pas avant qu'il revienne */
#define CRUMBLE_HOLD 26      /* plateforme qui s'effondre : pas avant de tomber */
#define CRUMBLE_BACK 240
#define FAN_RANGE   7        /* cases de vent au-dessus d'un ventilateur */
#define FAN_ACC     0.9f
#define FAN_VMAX    3.8f
#define CONV_V      1.0f     /* tapis roulant, px / pas */
#define SWIM_GRAV   0.07f    /* dans l'eau : on coule doucement */
#define SWIM_FALL   1.4f
#define SWIM_V      2.7f     /* une brasse */
#define SWIM_OUT_V  5.2f     /* brasse à la surface : bondit hors de l'eau */
#define SWIM_MAX    0.7f     /* vitesse de marche dans l'eau (fraction) */

#define SMALL_W 10
#define SMALL_H 14
#define BIG_H   22
#define CROUCH_H 14

const uint16_t fl_score_values[] = {50, 100, 200, 400, 800, 1000, 2000, 4000, 8000, 0 /* 1UP */};
enum { SC_50, SC_100, SC_200, SC_400, SC_800, SC_1000, SC_2000, SC_4000, SC_8000, SC_1UP };

static inline int cell(float v)
{
    return (int)floorf(v / FL_TILE);
}

/* ---- Carte ------------------------------------------------------------------------ */

tile_t fs_tile(const game_t *g, int col, int row)
{
    if (col < 0 || col >= g->w)
        return T_STONE;                     /* murs invisibles aux deux bouts */
    if (row >= g->h)
        return T_EMPTY;
    if (row < 0)
        row = 0;                            /* au-dessus de la carte : comme la ligne 0 */
    return (tile_t)FL_AT(g, row, col);
}

/* Traversables par en dessous : planches et nuages */
static int oneway(tile_t t)
{
    return t == T_PLANK || t == T_CLOUD || t == T_FCLOUD;
}

static int tile_solid(tile_t t)
{
    switch (t)
    {
        case T_GROUND: case T_STONE: case T_BRICK: case T_QGEM: case T_QPOWER:
        case T_QLIFE: case T_QMULTI: case T_USED: case T_SPRING: case T_COL_TOP: case T_COL:
        case T_QGIANT: case T_SWITCH: case T_RED_ON: case T_BLUE_ON: case T_WARP: case T_GATE:
        case T_QSTAR: case T_PIPE_TL: case T_PIPE_TR: case T_PIPE_L: case T_PIPE_R:
        case T_CANNON: case T_TRAMP: case T_CRUMBLE: case T_FAN: case T_CONV_R: case T_CONV_L:
        case T_BLINK_A: case T_BLINK_B:
            return 1;
        default:
            return 0;
    }
}

int fs_solid(const game_t *g, int col, int row)
{
    if (row < 0 && (col >= 0 && col < g->w) && !tile_solid((tile_t)FL_AT(g, 0, col)))
        return 0;
    return tile_solid(fs_tile(g, col, row));
}

static void set_tile(game_t *g, int col, int row, tile_t t)
{
    if (col >= 0 && col < g->w && row >= 0 && row < g->h)
        FL_AT(g, row, col) = (uint8_t)t;
}

/* ---- Particules et points ---------------------------------------------------------- */

static part_t *new_part(game_t *g, int type, float x, float y, float vx, float vy, int life)
{
    part_t *best = &g->parts[0];
    for (int i = 0; i < FL_NB_PART; i++)
    {
        part_t *q = &g->parts[i];
        if (q->type == P_NONE) { best = q; break; }
        if (q->life < best->life) best = q;   /* plein : remplace la plus vieille */
    }
    best->type = (uint8_t)type;
    best->x = x; best->y = y; best->vx = vx; best->vy = vy;
    best->life = (int16_t)life;
    best->frame = 0;
    return best;
}

static void add_life(game_t *g)
{
    if (g->lives < 99)
        g->lives++;
    g->events |= EV_LIFE;
}

/* Points avec le petit nombre qui monte ; SC_1UP donne une vie */
static void award(game_t *g, int sc, float x, float y)
{
    if (sc == SC_1UP)
        add_life(g);
    else
        g->score += fl_score_values[sc];
    if (g->score > 999999)
        g->score = 999999;
    part_t *q = new_part(g, P_SCORE, x, y, 0, -0.6f, 45);
    q->frame = (uint8_t)sc;
}

static void collect_gem(game_t *g)
{
    g->gems++;
    g->score += 50;
    g->events |= EV_GEM;   /* les diamants vont en banque à la fin du niveau (boutique) */
}

/* ---- Déplacement d'une boîte dans la carte ------------------------------------------ */

typedef struct {
    uint8_t wall, ground, ceil;
    int ceil_c, ceil_r;     /* bloc cogné par la tête */
    int ground_c, ground_r; /* case sous les pieds */
} coll_t;

static coll_t move_box(game_t *g, float *x, float *y, int w, int h, float *vx, float *vy, int corner_fix)
{
    coll_t c = {0};
    c.ceil_c = c.ground_c = -1;

    /* horizontal */
    *x += *vx;
    int r0 = cell(*y), r1 = cell(*y + h - 1);
    if (*vx > 0)
    {
        int col = cell(*x + w - 1);
        for (int r = r0; r <= r1; r++)
            if (fs_solid(g, col, r))
            {
                *x = (float)(col * FL_TILE - w);
                *vx = 0;
                c.wall = 1;
                break;
            }
    }
    else if (*vx < 0)
    {
        int col = cell(*x);
        for (int r = r0; r <= r1; r++)
            if (fs_solid(g, col, r))
            {
                *x = (float)((col + 1) * FL_TILE);
                *vx = 0;
                c.wall = 1;
                break;
            }
    }

    /* vertical */
    float prev_bottom = *y + h;
    *y += *vy;
    int c0 = cell(*x), c1 = cell(*x + w - 1);
    if (*vy >= 0)
    {
        int r = cell(*y + h - 0.01f);
        float top = (float)(r * FL_TILE);
        for (int col = c0; col <= c1; col++)
        {
            tile_t t = fs_tile(g, col, r);
            int land = fs_solid(g, col, r) ||
                       (oneway(t) && prev_bottom <= top + 0.5f);
            if (land && prev_bottom <= top + *vy + 0.5f)
            {
                *y = top - h;
                *vy = 0;
                c.ground = 1;
                /* case de référence : celle sous le milieu si elle porte */
                int mid = cell(*x + w / 2);
                c.ground_c = (mid >= c0 && mid <= c1 && (fs_solid(g, mid, r) || oneway(fs_tile(g, mid, r)))) ? mid : col;
                c.ground_r = r;
                break;
            }
        }
    }
    else
    {
        int r = cell(*y);
        int hit0 = fs_solid(g, c0, r), hit1 = c1 != c0 && fs_solid(g, c1, r);
        if (hit0 || hit1)
        {
            /* coin à peine touché : on glisse à côté au lieu de se cogner */
            if (corner_fix && hit0 != hit1)
            {
                float over = hit0 ? (c0 + 1) * FL_TILE - *x : *x + w - c1 * FL_TILE;
                if (over <= 5)
                {
                    float nx = hit0 ? (float)((c0 + 1) * FL_TILE) : (float)(c1 * FL_TILE - w);
                    int ok = 1;
                    for (int rr = cell(*y); rr <= cell(*y + h - 1); rr++)
                        if (fs_solid(g, cell(nx), rr) || fs_solid(g, cell(nx + w - 1), rr))
                            ok = 0;
                    if (ok)
                    {
                        *x = nx;
                        return c;
                    }
                }
            }
            int mid = cell(*x + w / 2);
            c.ceil_c = (mid == c0 && hit0) || (mid == c1 && hit1) ? mid : (hit0 ? c0 : c1);
            c.ceil_r = r;
            c.ceil = 1;
            *y = (float)((r + 1) * FL_TILE);
            *vy = 0;
        }
    }
    return c;
}

/* ---- Entités ------------------------------------------------------------------------- */

static ent_t *new_ent(game_t *g, int type, float x, float y, int w, int h)
{
    for (int i = 0; i < FL_NB_ENT; i++)
    {
        ent_t *e = &g->e[i];
        if (e->type == E_NONE)
        {
            memset(e, 0, sizeof *e);
            e->type = (uint8_t)type;
            e->x = e->ox = x;
            e->y = e->oy = y;
            e->w = (int16_t)w;
            e->h = (int16_t)h;
            e->dir = -1;
            if (i >= g->nb_ent)
                g->nb_ent = i + 1;
            return e;
        }
    }
    return NULL;
}

/* Ennemis ordinaires (le boss est traité à part) */
static int is_enemy(int type)
{
    return type == E_SLIME || type == E_HEDGEHOG || type == E_BIRD || type == E_BAT || type == E_BEETLE ||
           type == E_ROCKET || type == E_PLANT || type == E_GHOST || type == E_FROG || type == E_STORM ||
           type == E_FISH || type == E_JELLY;
}

/* Dangers qu'on ne peut ni écraser ni brûler : ils blessent au contact */
static int is_hazard(int type)
{
    return type == E_CRUSHER || type == E_FIREBAR || type == E_LAVABALL || type == E_BOLT;
}

static int is_item(int type)
{
    return type == E_BERRY || type == E_CHILI || type == E_HEART || type == E_ACORN || type == E_SUPER;
}

static int overlap(float ax, float ay, int aw, int ah, float bx, float by, int bw, int bh)
{
    return ax < bx + bw && bx < ax + aw && ay < by + bh && by < ay + ah;
}

static void boss_hit(game_t *g, ent_t *e);

static void kill_enemy(game_t *g, ent_t *e, int dir)
{
    e->state = ES_FALLING;
    e->vy = -3.5f;
    e->vx = dir * 1.0f;
    award(g, SC_200, e->x, e->y - 8);
    g->events |= EV_KICK;
}

static void spawn_item(game_t *g, int type, int col, int row)
{
    ent_t *e = new_ent(g, type, col * FL_TILE + 1, row * FL_TILE, 14, 14);
    if (!e)
        return;
    e->state = ES_EMERGE;
    e->timer = 16;
    e->dir = 1;
    g->events |= EV_ITEM;
}

/* ---- Blocs ------------------------------------------------------------------------- */

static void bump_at(game_t *g, int col, int row)
{
    bump_t *b = &g->bumps[0];
    for (int i = 0; i < FL_NB_BUMP; i++)
        if (g->bumps[i].timer <= 0 || (g->bumps[i].col == col && g->bumps[i].row == row))
        {
            b = &g->bumps[i];
            break;
        }
    b->col = (int16_t)col;
    b->row = (int16_t)row;
    b->timer = 10;

    /* ce qui est posé dessus saute : ennemis tués, gemme ramassée, bonus renvoyé */
    float top = (float)(row * FL_TILE);
    for (int i = 0; i < g->nb_ent; i++)
    {
        ent_t *e = &g->e[i];
        if (e->type == E_NONE || e->state == ES_FALLING || e->state == ES_EMERGE)
            continue;
        if (fabsf(e->y + e->h - top) < 3 && e->x + e->w > col * FL_TILE && e->x < (col + 1) * FL_TILE)
        {
            if (is_enemy(e->type))
                kill_enemy(g, e, e->x + e->w / 2 < col * FL_TILE + 8 ? -1 : 1);
            else if (e->type == E_BERRY || e->type == E_HEART || e->type == E_ACORN || e->type == E_SUPER)
            {
                e->vy = -3;
                e->dir = e->x + e->w / 2 < col * FL_TILE + 8 ? -1 : 1;
            }
        }
    }
    if (fs_tile(g, col, row - 1) == T_GEM)
    {
        set_tile(g, col, row - 1, T_EMPTY);
        collect_gem(g);
        new_part(g, P_GEM, col * FL_TILE, (row - 1) * FL_TILE, 0, -4, 24);
    }
}

/* Bloc interrupteur : les blocs rouges et bleus échangent plein et vide */
static void toggle_switch(game_t *g)
{
    g->sw_red = !g->sw_red;
    for (int r = 0; r < g->h; r++)
        for (int c = 0; c < g->w; c++)
        {
            uint8_t *t = &FL_AT(g, r, c);
            switch (*t)
            {
                case T_RED_ON:   *t = T_RED_OFF; break;
                case T_RED_OFF:  *t = T_RED_ON; break;
                case T_BLUE_ON:  *t = T_BLUE_OFF; break;
                case T_BLUE_OFF: *t = T_BLUE_ON; break;
                default: break;
            }
        }
    g->events |= EV_SWITCH;
}

static void debris_at(game_t *g, int col, int row, int n)
{
    float cx = col * FL_TILE + 4, cy = row * FL_TILE + 4;
    new_part(g, P_DEBRIS, cx - 4, cy - 4, -1.2f, -5.0f, 90);
    new_part(g, P_DEBRIS, cx + 4, cy - 4, 1.2f, -5.0f, 90);
    if (n > 2)
    {
        new_part(g, P_DEBRIS, cx - 4, cy + 4, -1.0f, -3.0f, 90);
        new_part(g, P_DEBRIS, cx + 4, cy + 4, 1.0f, -3.0f, 90);
    }
}

static void hit_block(game_t *g, int col, int row)
{
    tile_t t = fs_tile(g, col, row);
    player_t *p = &g->p;
    switch (t)
    {
        case T_BRICK:
            if (p->form != FORM_SMALL)
            {
                bump_at(g, col, row);
                set_tile(g, col, row, T_EMPTY);
                debris_at(g, col, row, 4);
                g->score += 50;
                g->events |= EV_BREAK;
            }
            else
            {
                bump_at(g, col, row);
                g->events |= EV_BUMP;
            }
            break;
        case T_QGEM:
            bump_at(g, col, row);
            set_tile(g, col, row, T_USED);
            collect_gem(g);
            new_part(g, P_GEM, col * FL_TILE, (row - 1) * FL_TILE, 0, -4.5f, 26);
            break;
        case T_QMULTI:
        {
            bump_at(g, col, row);
            multi_t *m = NULL;
            for (int i = 0; i < 4 && !m; i++)
                if (g->multi[i].left > 0 && g->multi[i].col == col && g->multi[i].row == row)
                    m = &g->multi[i];
            for (int i = 0; i < 4 && !m; i++)
                if (g->multi[i].left <= 0)
                {
                    m = &g->multi[i];
                    m->col = (int16_t)col;
                    m->row = (int16_t)row;
                    m->left = 8;
                }
            collect_gem(g);
            new_part(g, P_GEM, col * FL_TILE, (row - 1) * FL_TILE, 0, -4.5f, 26);
            if (!m || --m->left <= 0)
                set_tile(g, col, row, T_USED);
            break;
        }
        case T_QPOWER:
            bump_at(g, col, row);
            set_tile(g, col, row, T_USED);
            spawn_item(g, p->form == FORM_SMALL ? E_BERRY : E_CHILI, col, row);
            break;
        case T_QLIFE:
            bump_at(g, col, row);
            set_tile(g, col, row, T_USED);
            spawn_item(g, E_HEART, col, row);
            break;
        case T_QGIANT:
            bump_at(g, col, row);
            set_tile(g, col, row, T_USED);
            spawn_item(g, E_ACORN, col, row);
            break;
        case T_QSTAR:
            bump_at(g, col, row);
            set_tile(g, col, row, T_USED);
            spawn_item(g, E_SUPER, col, row);
            break;
        case T_SWITCH:
            bump_at(g, col, row);
            toggle_switch(g);
            break;
        default:
            g->events |= EV_BUMP;
            break;
    }
}

/* ---- Filou ----------------------------------------------------------------------------- */

static void set_form(game_t *g, int form)
{
    player_t *p = &g->p;
    int old_h = p->h;
    p->form = (uint8_t)form;
    if (p->giant == 0)
    {
        p->h = form == FORM_SMALL ? SMALL_H : (p->crouch ? CROUCH_H : BIG_H);
        p->y += old_h - p->h;
    }
    p->grow = 40;
}

/* Gland géant : boîte agrandie autour du même centre, pieds au même niveau */
static void set_giant(game_t *g)
{
    player_t *p = &g->p;
    if (p->giant == 0)
    {
        float feet = p->y + p->h;
        p->x += (p->w - GIANT_W) / 2.0f;
        p->w = GIANT_W;
        p->h = GIANT_H;
        p->y = feet - p->h;
        p->crouch = 0;
    }
    p->giant = GIANT_STEPS;
    p->grow = 40;
    g->events |= EV_GIANT;
}

static void end_giant(game_t *g)
{
    player_t *p = &g->p;
    float feet = p->y + p->h;
    p->x += (GIANT_W - SMALL_W) / 2.0f;
    p->w = SMALL_W;
    p->h = p->form == FORM_SMALL ? SMALL_H : BIG_H;
    p->y = feet - p->h;
    p->giant = 0;
    p->grow = 40;
    p->inv = 60;
    g->events |= EV_HURT;
}

static void player_die(game_t *g)
{
    player_t *p = &g->p;
    if (g->state != GS_PLAY)
        return;
    g->state = GS_DYING;
    g->state_steps = 0;
    p->vx = 0;
    p->vy = -5.5f;
    if (g->lives > 0)
        g->lives--;
    g->events |= EV_DIE;
}

static void player_hurt(game_t *g)
{
    player_t *p = &g->p;
    if (p->inv > 0 || p->giant > 0 || p->star > 0 || g->state != GS_PLAY)
        return;
    if (p->form == FORM_SMALL)
    {
        player_die(g);
        return;
    }
    set_form(g, p->form == FORM_FIRE ? FORM_BIG : FORM_SMALL);
    p->inv = INV_STEPS;
    g->events |= EV_HURT;
}

/* Recherche si une case solide touche la boîte (pour se relever d'accroupi) */
static int box_blocked(const game_t *g, float x, float y, int w, int h)
{
    for (int r = cell(y); r <= cell(y + h - 1); r++)
        for (int c = cell(x); c <= cell(x + w - 1); c++)
            if (fs_solid(g, c, r))
                return 1;
    return 0;
}

/* Une case est-elle de l'eau ? (tout un niveau sous-marin, ou une case 'w') */
static int water_at(const game_t *g, float x, float y)
{
    int c = cell(x), r = cell(y);
    tile_t t = fs_tile(g, c, r);
    if (t == T_WATER)
        return 1;
    return (g->flags & LF_WATER) && r >= 0 && t == T_EMPTY;
}

static int hazard_tile(tile_t t)
{
    return t == T_SPIKE || t == T_LAVA_TOP || t == T_LAVA;
}

static void player_tiles(game_t *g)
{
    player_t *p = &g->p;
    /* gemmes, lanternes, portail, piquants, lave : cases touchées par la boîte */
    for (int r = cell(p->y); r <= cell(p->y + p->h - 1); r++)
        for (int c = cell(p->x); c <= cell(p->x + p->w - 1); c++)
        {
            tile_t t = fs_tile(g, c, r);
            float top = (float)(r * FL_TILE);
            switch (t)
            {
                case T_GEM:
                    set_tile(g, c, r, T_EMPTY);
                    collect_gem(g);
                    new_part(g, P_SPARK, c * FL_TILE + 8, r * FL_TILE + 8, 0, 0, 14);
                    break;
                case T_STAR:
                    set_tile(g, c, r, T_EMPTY);
                    for (int k = 0; k < g->nb_star; k++)
                        if (g->star[k].col == c && g->star[k].row == r)
                            g->stars_got |= (uint8_t)(1u << k);
                    award(g, SC_1000, c * FL_TILE, r * FL_TILE - 8);
                    new_part(g, P_SPARK, c * FL_TILE + 8, r * FL_TILE + 8, 0, 0, 14);
                    g->events |= EV_STAR;
                    break;
                case T_SPIKE_T:
                    if (FL_SPIKE_OUT(g->steps, c) && p->y + p->h > top + 8)
                        player_hurt(g);
                    break;
                case T_CHECK:
                    set_tile(g, c, r, T_CHECK_ON);
                    g->start_x = (float)(c * FL_TILE + 3);
                    g->start_y = (float)(r * FL_TILE);
                    g->checkpoint = 1;
                    g->events |= EV_CHECK;
                    break;
                case T_DOOR:
                    if (p->x + p->w / 2 > c * FL_TILE + 3 && p->x + p->w / 2 < c * FL_TILE + 13)
                    {
                        g->state = GS_CLEAR;
                        g->state_steps = 0;
                        g->bonus_left = g->time_left > 0 ? g->time_left : 0;
                        p->vx = 0;
                        g->events |= EV_CLEAR;
                    }
                    break;
                default:
                    if (hazard_tile(t) && p->y + p->h > top + 8)
                    {
                        if (t == T_SPIKE)
                            player_hurt(g);   /* sans effet en géant */
                        else
                            player_die(g);   /* la lave tue même grand */
                    }
                    break;
            }
        }
    /* portail : sa case du haut compte aussi */
    if (g->state == GS_PLAY && g->door_col >= 0)
    {
        float dx = (float)(g->door_col * FL_TILE), dy = (float)((g->door_row - 1) * FL_TILE);
        if (overlap(p->x, p->y, p->w, p->h, dx + 4, dy, 8, 32))
        {
            g->state = GS_CLEAR;
            g->state_steps = 0;
            g->bonus_left = g->time_left > 0 ? g->time_left : 0;
            p->vx = 0;
            g->events |= EV_CLEAR;
        }
    }
}

static void throw_fire(game_t *g)
{
    player_t *p = &g->p;
    int n = 0;
    for (int i = 0; i < g->nb_ent; i++)
        if (g->e[i].type == E_FIREBALL)
            n++;
    if (n >= FIRE_MAX)
        return;
    float fx = p->dir > 0 ? p->x + p->w : p->x - 8;
    ent_t *e = new_ent(g, E_FIREBALL, fx, p->y + 4, 8, 8);
    if (!e)
        return;
    e->dir = p->dir;
    e->vx = p->dir * 3.8f;
    e->vy = 1.5f;
    e->awake = 1;
    p->throw_anim = 10;
    g->events |= EV_FIRE;
}

/* Case solide contre le flanc de Filou (côté dir), pieds exclus */
static int wall_beside(const game_t *g, int dir)
{
    const player_t *p = &g->p;
    int col = dir > 0 ? cell(p->x + p->w) : cell(p->x - 1);
    for (int r = cell(p->y + 2); r <= cell(p->y + p->h - 3); r++)
        if (fs_solid(g, col, r))
            return 1;
    return 0;
}

static int giant_breakable(tile_t t)
{
    switch (t)
    {
        case T_BRICK: case T_QGEM: case T_QPOWER: case T_QLIFE: case T_QMULTI: case T_QGIANT:
        case T_QSTAR: case T_CANNON: case T_USED: case T_STONE: case T_COL_TOP: case T_COL: case T_RED_ON: case T_BLUE_ON:
            return 1;
        default:
            return 0;
    }
}

/* Géant : casse les blocs dans lesquels il va entrer */
static void giant_smash(game_t *g)
{
    player_t *p = &g->p;
    float x0 = p->x + (p->vx < 0 ? p->vx - 1 : 0);
    float x1 = p->x + p->w - 1 + (p->vx > 0 ? p->vx + 1 : 0);
    float y0 = p->y + (p->vy < 0 ? p->vy - 1 : 0);
    float y1 = p->y + p->h - 1 + (p->pound == 2 ? p->vy + 1 : 0);
    int broke = 0;
    for (int r = cell(y0); r <= cell(y1); r++)
        for (int c = cell(x0); c <= cell(x1); c++)
        {
            tile_t t = fs_tile(g, c, r);
            if (r < 0 || c < 0 || c >= g->w || !giant_breakable(t))
                continue;
            if (t == T_QGEM || t == T_QMULTI)
                collect_gem(g);
            set_tile(g, c, r, T_EMPTY);
            debris_at(g, c, r, 2);
            g->score += 50;
            broke = 1;
        }
    if (broke)
        g->events |= EV_BREAK;
}

/* Attaque piquée qui touche le sol : casse les briques (grand), vide les
 * blocs bonus. Renvoie 1 si Filou passe au travers et continue de tomber. */
static int pound_land(game_t *g, const coll_t *c)
{
    player_t *p = &g->p;
    int through = 0;
    for (int col = cell(p->x); col <= cell(p->x + p->w - 1); col++)
    {
        tile_t t = fs_tile(g, col, c->ground_r);
        if (t == T_BRICK && p->form != FORM_SMALL)
        {
            hit_block(g, col, c->ground_r);
            through = 1;
        }
        else if (t == T_QGEM || t == T_QPOWER || t == T_QLIFE || t == T_QMULTI || t == T_QGIANT ||
                 t == T_QSTAR || t == T_SWITCH || t == T_BRICK)
            hit_block(g, col, c->ground_r);
    }
    if (!through)
    {
        float fx = p->x + p->w / 2, fy = p->y + p->h - 3;
        new_part(g, P_DUST, fx - 8, fy, -0.8f, -0.3f, 16);
        new_part(g, P_DUST, fx + 6, fy, 0.8f, -0.3f, 16);
        g->events |= EV_POUND;
        /* un géant fait trembler le sol : les ennemis proches sont renversés */
        if (p->giant)
            for (int i = 0; i < g->nb_ent; i++)
            {
                ent_t *e = &g->e[i];
                if (is_enemy(e->type) && e->awake && e->on_ground && e->state != ES_FALLING &&
                    fabsf(e->x - p->x) < FL_VIEW_W / 2)
                    {
                        e->state = ES_FALLING;
                        e->vy = -3.5f;
                        e->vx = 0;
                        award(g, SC_200, e->x, e->y - 8);
                    }
            }
    }
    return through;
}

/* Terrier sous les pieds : départ vers l'autre terrier du même chiffre */
static void try_warp(game_t *g, const coll_t *c)
{
    player_t *p = &g->p;
    if (!c->ground || fs_tile(g, c->ground_c, c->ground_r) != T_WARP || p->giant)
        return;
    float mid = p->x + p->w / 2;
    if (mid < c->ground_c * FL_TILE + 2 || mid > c->ground_c * FL_TILE + 14)
        return;
    int from = -1;
    for (int i = 0; i < g->nb_warp; i++)
        if (g->warp[i].col == c->ground_c && g->warp[i].row == c->ground_r)
            from = i;
    if (from < 0)
        return;
    for (int i = 0; i < g->nb_warp; i++)
        if (i != from && g->warp[i].id == g->warp[from].id)
        {
            g->warp_to = (int16_t)i;
            g->state = GS_WARP;
            g->state_steps = 0;
            p->x = c->ground_c * FL_TILE + 8 - p->w / 2.0f;
            p->vx = p->vy = 0;
            if (p->crouch)
            {
                p->y -= BIG_H - p->h;
                p->h = BIG_H;
                p->crouch = 0;
            }
            g->events |= EV_WARP;
            return;
        }
}

/* Nuage fragile : il se dissipe FCLOUD_HOLD pas après qu'on s'y est posé */
static void fcloud_touch(game_t *g, int col, int row)
{
    tile_t t = fs_tile(g, col, row);
    if (t != T_FCLOUD && t != T_CRUMBLE)
        return;
    int free_i = -1;
    for (int i = 0; i < FL_NB_FCLOUD; i++)
    {
        if (g->fcloud[i].timer > 0 && g->fcloud[i].col == col && g->fcloud[i].row == row)
            return;
        if (g->fcloud[i].timer == 0 && free_i < 0)
            free_i = i;
    }
    if (free_i < 0)
        return;
    g->fcloud[free_i].col = (int16_t)col;
    g->fcloud[free_i].row = (int16_t)row;
    g->fcloud[free_i].timer = 1;
    g->fcloud[free_i].crumble = t == T_CRUMBLE;
}

static void fclouds_step(game_t *g)
{
    player_t *p = &g->p;
    for (int i = 0; i < FL_NB_FCLOUD; i++)
    {
        int16_t *t = &g->fcloud[i].timer;
        if (*t == 0)
            continue;
        int c = g->fcloud[i].col, r = g->fcloud[i].row;
        int crumble = g->fcloud[i].crumble;
        int hold = crumble ? CRUMBLE_HOLD : FCLOUD_HOLD, back = crumble ? CRUMBLE_BACK : FCLOUD_BACK;
        if (++*t == hold)
        {
            set_tile(g, c, r, crumble ? T_CRUMBLE_OFF : T_FCLOUD_OFF);
            if (crumble)
                debris_at(g, c, r, 4);
            else
            {
                new_part(g, P_DUST, c * FL_TILE + 2, r * FL_TILE + 2, -0.4f, -0.2f, 16);
                new_part(g, P_DUST, c * FL_TILE + 12, r * FL_TILE + 2, 0.4f, -0.2f, 16);
            }
        }
        else if (*t >= hold + back &&
                 !overlap(p->x, p->y, p->w, p->h, (float)(c * FL_TILE), (float)(r * FL_TILE), FL_TILE, FL_TILE))
        {
            set_tile(g, c, r, crumble ? T_CRUMBLE : T_FCLOUD);
            *t = 0;
        }
    }
}

static void player_step(game_t *g, const finput_t *in)
{
    player_t *p = &g->p;
    int dir = in->move > 0.3f ? 1 : (in->move < -0.3f ? -1 : 0);
    int down_edge = in->down && !p->prev_down;
    p->prev_down = in->down;

    if (p->inv > 0) p->inv--;
    if (p->grow > 0) p->grow--;
    if (p->fire_cool > 0) p->fire_cool--;
    if (p->throw_anim > 0) p->throw_anim--;
    if (p->wall_lock > 0) p->wall_lock--;
    if (p->giant > 0 && --p->giant == 0)
        end_giant(g);
    if (p->star > 0) p->star--;

    /* accroupi (grand seulement, au sol, pas en géant) */
    int want_crouch = in->down && p->on_ground && p->form != FORM_SMALL && !p->giant;
    if (want_crouch && !p->crouch)
    {
        p->crouch = 1;
        p->y += p->h - CROUCH_H;
        p->h = CROUCH_H;
    }
    else if (!want_crouch && p->crouch && p->form != FORM_SMALL)
    {
        if (!box_blocked(g, p->x, p->y + p->h - BIG_H, p->w, BIG_H))
        {
            p->crouch = 0;
            p->y += p->h - BIG_H;
            p->h = BIG_H;
        }
    }
    if (p->form == FORM_SMALL || p->giant)
        p->crouch = 0;

    /* attaque piquée : bas en l'air */
    if (down_edge && !p->on_ground && !p->pound && !p->wall)
    {
        p->pound = 1;
        p->pound_t = POUND_WAIT;
        p->jump_held = 0;
        p->spring = 0;
    }

    /* course (sol glissant sur la banquise) */
    int ice = (g->flags & LF_ICE) && p->on_ground;
    float acc = p->on_ground ? ACC_GROUND * (ice ? ICE_ACC : 1) : ACC_AIR;
    float maxv = MOVE_MAX;
    int was_swim = p->swim;
    p->swim = (uint8_t)water_at(g, p->x + p->w / 2, p->y + p->h / 2);
    if (p->swim)
    {
        maxv *= SWIM_MAX;
        acc = ACC_AIR;
        if (p->pound)
            p->pound = 0;   /* pas d'attaque piquée dans l'eau */
    }
    if (p->swim != was_swim && (g->steps & 1) == 0)
        for (int k = 0; k < 3; k++)
            new_part(g, P_SPARK, p->x + k * 5, p->y + p->h / 2, (k - 1) * 0.5f, -0.6f, 14);
    float amount = fabsf(in->move) > 0.7f ? 1.0f : fabsf(in->move) / 0.7f;
    if (p->pound)
        p->vx = 0;
    else if (dir && !p->crouch && p->wall_lock == 0)
    {
        float target = maxv * amount;
        if (p->on_ground && p->vx * dir < -0.3f)
            p->vx += dir * SKID * (ice ? ICE_ACC : 1);   /* dérapage */
        else if (!p->on_ground && p->vx * dir < 0)
        {
            p->vx += dir * AIR_TURN;                     /* change de direction en plein saut */
            if (p->vx * dir > target)
                p->vx = dir * target;
        }
        else if (p->vx * dir < target)
        {
            p->vx += dir * acc;
            if (p->vx * dir > target)
                p->vx = dir * target;
        }
        else if (p->on_ground)
        {
            p->vx -= dir * FRICTION * 0.5f;              /* trop vite : ralentit vers le max */
            if (p->vx * dir < target)
                p->vx = dir * target;
        }
        p->dir = (int8_t)dir;   /* se retourne tout de suite, même en l'air */
    }
    else if (p->on_ground)
    {
        float f = (p->crouch ? FRICTION * 0.6f : FRICTION) * (ice ? ICE_FRIC : 1);
        if (p->vx > f) p->vx -= f;
        else if (p->vx < -f) p->vx += f;
        else p->vx = 0;
    }

    /* saut : mémorisé 6 pas avant d'atterrir, permis 5 pas après un bord */
    if (in->jump && !p->prev_jump)
        p->jump_buf = 6;
    else if (p->jump_buf > 0)
        p->jump_buf--;
    p->prev_jump = in->jump;
    if (p->on_ground)
        p->coyote = 5;
    else if (p->coyote > 0)
        p->coyote--;

    /* glissade contre un mur : en tombant, poussé contre lui */
    p->wall = 0;
    if (!p->on_ground && !p->pound && !p->giant && p->vy > 0 && dir && wall_beside(g, dir))
    {
        p->wall = (int8_t)dir;
        if ((g->steps & 7) == 0)
            new_part(g, P_DUST, dir > 0 ? p->x + p->w : p->x - 2, p->y + p->h - 6, -dir * 0.3f, 0, 14);
    }

    if (p->swim && p->jump_buf > 0 && !p->on_ground)
    {
        /* brasse : à tout moment dans l'eau ; près de la surface, il bondit dehors */
        int surface = !water_at(g, p->x + p->w / 2, p->y - 6);
        p->vy = surface ? -SWIM_OUT_V : -SWIM_V;
        p->jump_buf = 0;
        p->jump_held = 0;
        g->events |= EV_SWIM;
        new_part(g, P_SPARK, p->x + p->w / 2, p->y, 0, -0.8f, 20);
    }
    else if (p->jump_buf > 0 && p->wall && p->coyote == 0 && !p->swim)
    {
        /* saut mural : repart de l'autre côté */
        p->vy = -JUMP_V;
        p->vx = -p->wall * WALL_JUMP_VX;
        p->dir = (int8_t)-p->wall;
        p->wall = 0;
        p->wall_lock = 10;
        p->jump_held = 1;
        p->jump_buf = 0;
        g->events |= EV_WALLJ;
    }
    else if (p->jump_buf > 0 && p->coyote > 0 && !p->pound)
    {
        p->vy = -(JUMP_V + JUMP_V_RUN * fabsf(p->vx));
        p->jump_held = 1;
        p->jump_buf = 0;
        p->coyote = 0;
        p->on_ground = 0;
        p->riding = -1;
        g->events |= EV_JUMP;
    }
    if (!in->jump)
        p->jump_held = 0;
    if (p->vy >= 0)
        p->spring = 0;

    if (p->pound == 1)
    {
        p->vy = 0;                          /* suspendu, Filou se roule en boule */
        if (--p->pound_t == 0)
            p->pound = 2;
    }
    else if (p->pound == 2)
        p->vy = POUND_V;
    else
    {
        float grav = ((p->jump_held || p->spring) && p->vy < 0) ? GRAV_HOLD : GRAV;
        if (p->swim)
        {
            p->vy += SWIM_GRAV;
            if (p->vy < -SWIM_OUT_V)
                p->vy = -SWIM_OUT_V;
            if (p->vy > SWIM_FALL)
                p->vy = SWIM_FALL;
            p->vx *= 0.97f;   /* l'eau freine */
            if ((g->steps % 40) == 0)
                new_part(g, P_SPARK, p->x + p->w / 2 + p->dir * 6, p->y + 2, 0, -0.5f, 30);   /* bulles */
        }
        else
            p->vy += grav;
        if (p->vy > MAX_FALL)
            p->vy = MAX_FALL;
        if (p->wall && p->vy > WALL_SLIDE)
            p->vy = WALL_SLIDE;

        /* ventilateur : le vent pousse vers le haut dans sa colonne */
        int fc = cell(p->x + p->w / 2), rb = cell(p->y + p->h - 1);
        for (int r = rb; r <= rb + FAN_RANGE && r < g->h; r++)
        {
            if (fs_tile(g, fc, r) == T_FAN)
            {
                p->vy -= FAN_ACC;
                if (p->vy < -FAN_VMAX)
                    p->vy = -FAN_VMAX;
                p->spring = 0;
                if ((g->steps & 7) == 0)
                    new_part(g, P_DUST, fc * FL_TILE + 4 + (g->steps & 8), p->y + p->h, 0, 1.0f, 10);
                break;
            }
            if (r > rb && fs_solid(g, fc, r))
                break;
        }
    }

    /* feu */
    if (in->fire && p->form == FORM_FIRE && p->fire_cool == 0 && !p->pound)
    {
        throw_fire(g);
        p->fire_cool = 12;
    }

    /* déplacement dans la carte */
    if (p->giant)
        giant_smash(g);
    float prev_bottom = p->y + p->h;
    coll_t c = move_box(g, &p->x, &p->y, p->w, p->h, &p->vx, &p->vy, 1);
    p->on_ground = c.ground;
    if (c.ceil)
    {
        p->jump_held = 0;
        p->spring = 0;
        hit_block(g, c.ceil_c, c.ceil_r);
    }
    if (c.ground && p->pound == 2)
    {
        if (pound_land(g, &c))
        {
            p->on_ground = 0;               /* brique cassée : continue sa chute */
            p->vy = POUND_V;
        }
        else
            p->pound = 0;
    }
    else if (c.ground && p->pound == 1)
        p->pound = 0;

    /* plateformes mobiles : traversables par en dessous */
    p->riding = -1;
    if (!p->on_ground && p->vy >= 0)
    {
        for (int i = 0; i < g->nb_ent; i++)
        {
            ent_t *e = &g->e[i];
            if (e->type != E_PLAT_H && e->type != E_PLAT_V)
                continue;
            if (p->x + p->w > e->x && p->x < e->x + e->w &&
                prev_bottom <= e->y + 1.0f + fabsf(e->vy) + (p->pound ? POUND_V : 0) && p->y + p->h >= e->y)
            {
                p->y = e->y - p->h;
                p->vy = 0;
                p->on_ground = 1;
                p->riding = (int16_t)i;
                if (p->pound)
                {
                    p->pound = 0;
                    g->events |= EV_POUND;
                }
                break;
            }
        }
    }

    if (p->on_ground)
    {
        p->stomp_chain = 0;
        if (c.ground && fs_tile(g, c.ground_c, c.ground_r) == T_SPRING)
        {
            p->vy = -SPRING_V;
            p->spring = 1;
            p->on_ground = 0;
            p->pound = 0;
            g->spring_col = (int16_t)c.ground_c;
            g->spring_row = (int16_t)c.ground_r;
            g->spring_anim = 10;
            g->events |= EV_SPRING;
        }
        else if (c.ground && fs_tile(g, c.ground_c, c.ground_r) == T_TRAMP)
        {
            /* trampoline : toujours le même rebond, qu'on tienne A ou non */
            p->vy = -TRAMP_V;
            p->spring = 1;   /* lâcher A ne raccourcit pas le rebond */
            p->jump_held = 0;
            p->jump_buf = 0;
            p->on_ground = 0;
            p->pound = 0;
            g->tramp_col = (int16_t)c.ground_c;
            g->tramp_row = (int16_t)c.ground_r;
            g->tramp_anim = 10;
            g->events |= EV_TRAMP;
        }
        else if (c.ground)
        {
            /* nuages fragiles et plateformes qui s'effondrent sous ses pieds */
            for (int col = cell(p->x); col <= cell(p->x + p->w - 1); col++)
                fcloud_touch(g, col, c.ground_r);
            /* tapis roulant */
            tile_t gt = fs_tile(g, c.ground_c, c.ground_r);
            if (gt == T_CONV_R || gt == T_CONV_L)
            {
                float cvx = gt == T_CONV_R ? CONV_V : -CONV_V, cvy = 0;
                move_box(g, &p->x, &p->y, p->w, p->h, &cvx, &cvy, 0);
            }
        }
        else if (c.ground && p->riding < 0 && fs_solid(g, c.ground_c, c.ground_r))
        {
            /* dernier sol sûr, pour le mode facile : bien posé, loin du vide */
            int cl = cell(p->x - 8), cr = cell(p->x + p->w + 8);
            if (fs_solid(g, cl, c.ground_r) && fs_solid(g, cr, c.ground_r))
            {
                p->safe_x = p->x;
                p->safe_y = p->y + p->h;    /* niveau des pieds */
            }
        }
        if (down_edge && p->on_ground)
            try_warp(g, &c);   /* un appui = un voyage */
    }

    /* animation de course */
    if (p->on_ground && fabsf(p->vx) > 0.05f)
        p->run_anim += fabsf(p->vx) * 0.12f;
    else if (p->on_ground)
        p->run_anim = 0;

    if (g->state != GS_PLAY)
        return;                             /* parti dans un terrier */
    player_tiles(g);

    /* chute dans le vide */
    if (p->y > g->h * FL_TILE + 8 && g->state == GS_PLAY)
    {
        if (g->easy)
        {
            p->x = p->safe_x;
            p->y = p->safe_y - p->h;
            p->vx = p->vy = 0;
            p->pound = 0;
            p->inv = INV_STEPS;
            g->events |= EV_HURT;
        }
        else
            player_die(g);
    }
}

/* ---- Ennemis et bonus -------------------------------------------------------------------- */

static float speed_scale(const game_t *g)
{
    return g->easy ? 0.65f : 1.0f;
}

static void walker_step(game_t *g, ent_t *e, float speed, int turn_at_edges)
{
    e->vx = e->dir * speed;
    e->vy += GRAV * 0.8f;
    if (e->vy > MAX_FALL)
        e->vy = MAX_FALL;
    coll_t c = move_box(g, &e->x, &e->y, e->w, e->h, &e->vx, &e->vy, 0);
    if (c.wall)
        e->dir = (int8_t)-e->dir;
    e->on_ground = c.ground;
    if (turn_at_edges && c.ground)
    {
        int front = e->dir > 0 ? cell(e->x + e->w + 1) : cell(e->x - 1);
        int below = cell(e->y + e->h + 1);
        if (!fs_solid(g, front, below) && !oneway(fs_tile(g, front, below)))
            e->dir = (int8_t)-e->dir;
    }
}

static void enemy_step(game_t *g, ent_t *e)
{
    float s = speed_scale(g);
    switch (e->state)
    {
        case ES_FALLING:
            e->vy += 0.35f;
            e->x += e->vx;
            e->y += e->vy;
            return;
        case ES_SQUASHED:
            if (--e->timer <= 0)
                e->type = E_NONE;
            return;
        default:
            break;
    }

    switch (e->type)
    {
        case E_SLIME:
        {
            /* la gelée fait des bonds vers Filou quand il est proche */
            float dx = (g->p.x + g->p.w / 2) - (e->x + e->w / 2);
            if (e->on_ground && fabsf(dx) < 110 && ++e->timer > (g->easy ? 150 : 95))
            {
                e->dir = dx > 0 ? 1 : -1;
                e->vy = g->easy ? -3.6f : -4.4f;
                e->timer = 0;
            }
            walker_step(g, e, (e->on_ground ? 0.5f : 1.1f) * s, 0);
            break;
        }
        case E_HEDGEHOG:
            walker_step(g, e, 0.55f * s, 1);
            break;
        case E_BEETLE:
            if (e->state == ES_ALIVE)
                walker_step(g, e, 0.9f * s, 0);
            else if (e->state == ES_SHELL)
            {
                walker_step(g, e, 0, 0);
                if (++e->timer > 420)
                {
                    e->state = ES_ALIVE;
                    e->timer = 0;
                }
            }
            else if (e->state == ES_SHELL_SLIDE)
            {
                walker_step(g, e, 4.0f, 0);
                if (e->timer > 0)
                    e->timer--;
                /* la carapace renverse les autres ennemis */
                for (int i = 0; i < g->nb_ent; i++)
                {
                    ent_t *o = &g->e[i];
                    if (o != e && is_enemy(o->type) && o->state != ES_FALLING && o->awake &&
                        overlap(e->x, e->y, e->w, e->h, o->x, o->y, o->w, o->h))
                        kill_enemy(g, o, e->dir);
                    else if (o->type == E_BOSS && o->state == ES_ALIVE &&
                             overlap(e->x, e->y, e->w, e->h, o->x, o->y, o->w, o->h))
                    {
                        boss_hit(g, o);
                        kill_enemy(g, e, -e->dir);  /* la carapace rebondit et tombe */
                        return;
                    }
                }
            }
            break;
        case E_ROCKET:
            e->x += e->dir * ROCKET_V * s;
            if ((++e->timer & 7) == 0)   /* fumée derrière */
                new_part(g, P_DUST, e->dir > 0 ? e->x - 4 : e->x + e->w, e->y + 3, -e->dir * 0.3f, 0, 12);
            if (e->timer > 480)
                e->type = E_NONE;
            break;
        case E_PLANT:
        {
            /* cachée, monte, reste dehors, redescend ; ne sort pas si Filou est tout près */
            const int hide = g->easy ? 160 : 100, out = g->easy ? 60 : 90, mv = 24;
            player_t *p = &g->p;
            float dx = (p->x + p->w / 2) - (e->x + e->w / 2);
            if (!(e->timer == hide - 1 && fabsf(dx) < 30))
                e->timer = (int16_t)((e->timer + 1) % (hide + mv + out + mv));
            int t = e->timer, rise;
            if (t < hide)                rise = 0;
            else if (t < hide + mv)      rise = t - hide;
            else if (t < hide + mv + out) rise = mv;
            else                         rise = mv - (t - hide - mv - out);
            e->h = (int16_t)(rise > 0 ? rise : 1);
            e->y = e->oy - e->h;
            break;
        }
        case E_FISH:
        {
            /* de long en large en ondulant, demi-tour contre un mur */
            float vx = e->dir * (g->easy ? 0.6f : 0.9f) * s, vy = 0.35f * sinf(e->timer * 0.06f);
            e->timer++;
            coll_t c = move_box(g, &e->x, &e->y, e->w, e->h, &vx, &vy, 0);
            if (c.wall || !water_at(g, e->x + e->w / 2 + e->dir * 12, e->y + e->h / 2))
                e->dir = (int8_t)-e->dir;
            break;
        }
        case E_JELLY:
            /* monte d'un coup puis redescend lentement */
            e->timer++;
            e->y = e->oy + 28.0f * sinf(e->timer * (g->easy ? 0.025f : 0.035f));
            break;
        case E_FROG:
        {
            /* assise un moment, puis bond vers Filou */
            player_t *p = &g->p;
            if (e->on_ground)
            {
                e->vx = 0;
                if (++e->timer > (g->easy ? 100 : 70))
                {
                    e->dir = (p->x + p->w / 2 < e->x + e->w / 2) ? -1 : 1;
                    e->vy = -5.2f;
                    e->vx = e->dir * 1.5f * s;
                    e->timer = 0;
                }
            }
            e->vy += GRAV * 0.8f;
            if (e->vy > MAX_FALL)
                e->vy = MAX_FALL;
            float vx = e->vx;
            coll_t c = move_box(g, &e->x, &e->y, e->w, e->h, &e->vx, &e->vy, 0);
            e->on_ground = c.ground;
            if (c.wall)
            {
                e->dir = (int8_t)-e->dir;
                e->vx = -vx;
            }
            break;
        }
        case E_GHOST:
        {
            /* timide : avance seulement quand Filou lui tourne le dos, à travers les murs */
            player_t *p = &g->p;
            float dx = (p->x + p->w / 2) - (e->x + e->w / 2);
            float dy = (p->y + p->h / 2) - (e->y + e->h / 2);
            int faced = (p->dir > 0) == (dx < 0);
            e->state = faced ? ES_WAIT : ES_ALIVE;
            if (!faced)
            {
                float d = sqrtf(dx * dx + dy * dy);
                float v = (g->easy ? 0.4f : 0.6f) / (d > 1 ? d : 1);
                e->x += dx * v;
                e->y += dy * v;
                e->dir = dx > 0 ? 1 : -1;
            }
            e->timer++;
            break;
        }
        case E_STORM:
        {
            /* suit Filou en l'air ; se charge au-dessus de lui puis lâche un éclair */
            player_t *p = &g->p;
            float dx = (p->x + p->w / 2) - (e->x + e->w / 2);
            if (e->state == ES_WAIT)
            {
                if (++e->timer >= 30)
                {
                    ent_t *b = new_ent(g, E_BOLT, e->x + e->w / 2 - 3, e->y + e->h, 6, 14);
                    if (b)
                    {
                        b->awake = 1;
                        b->vy = 5.0f;
                    }
                    e->state = ES_ALIVE;
                    e->timer = 0;
                }
                break;
            }
            float v = dx * 0.02f;
            float vmax = 0.9f * s;
            e->x += v > vmax ? vmax : v < -vmax ? -vmax : v;
            e->y = e->oy + 3.0f * sinf(g->steps * 0.05f);
            e->dir = dx > 0 ? 1 : -1;
            if (++e->timer >= (g->easy ? 200 : 140) && fabsf(dx) < 30)
            {
                e->state = ES_WAIT;
                e->timer = 0;
            }
            break;
        }
        case E_BIRD:
            e->x += e->dir * 0.8f * s;
            e->timer++;
            e->y = e->oy + 12.0f * sinf(e->timer * 0.07f);
            break;
        case E_BAT:
        {
            player_t *p = &g->p;
            float dx = (p->x + p->w / 2) - (e->x + e->w / 2);
            if (e->state == ES_ALIVE)
            {
                e->state = ES_WAIT;
                e->timer = 0;
            }
            if (e->state == ES_WAIT)
            {
                if (e->timer > 0)
                    e->timer--;
                else if (fabsf(dx) < 64 && p->y > e->y)
                {
                    e->state = ES_SWOOP;
                    e->timer = 0;
                    e->dir = dx > 0 ? 1 : -1;
                    e->oy = e->y;
                }
            }
            else if (e->state == ES_SWOOP)
            {
                e->timer++;
                e->x += e->dir * 1.3f * s;
                float depth = fminf(110.0f, (p->y - e->oy) + 12);
                e->y = e->oy + depth * sinf(3.14159f * e->timer / (130 / s));
                if (e->timer >= (int)(130 / s))
                {
                    e->y = e->oy;
                    e->state = ES_WAIT;
                    e->timer = 90;
                }
            }
            break;
        }
        default:
            break;
    }
}

/* ---- Dangers (écraseur, chaîne de feu, boule de lave, éclair) ------------------------------ */

static void hazard_step(game_t *g, ent_t *e)
{
    player_t *p = &g->p;
    switch (e->type)
    {
        case E_CRUSHER:
            if (e->state == ES_WAIT || e->state == ES_ALIVE)
            {
                if (e->state == ES_ALIVE)
                {
                    e->y -= 1.0f;   /* remonte lentement */
                    if (e->y <= e->oy)
                    {
                        e->y = e->oy;
                        e->state = ES_WAIT;
                        e->timer = 30;
                    }
                }
                else if (e->timer > 0)
                    e->timer--;
                else
                {
                    float pc = p->x + p->w / 2;
                    if (pc > e->x - 10 && pc < e->x + e->w + 10 && p->y > e->y)
                    {
                        e->state = ES_SWOOP;
                        e->vy = 0;
                    }
                }
            }
            else if (e->state == ES_SWOOP)
            {
                e->vy += 0.6f;
                if (e->vy > 7.0f)
                    e->vy = 7.0f;
                float vx = 0;
                coll_t c = move_box(g, &e->x, &e->y, e->w, e->h, &vx, &e->vy, 0);
                if (c.ground)
                {
                    e->state = ES_SHELL;   /* posé, le temps de souffler */
                    e->timer = 50;
                    new_part(g, P_DUST, e->x - 2, e->y + e->h - 4, -0.8f, -0.3f, 16);
                    new_part(g, P_DUST, e->x + e->w - 4, e->y + e->h - 4, 0.8f, -0.3f, 16);
                    g->events |= EV_POUND;
                }
            }
            else if (e->state == ES_SHELL && --e->timer <= 0)
                e->state = ES_ALIVE;
            break;
        case E_FIREBAR:
            e->vx += e->dir * (g->easy ? 0.028f : 0.04f);   /* angle */
            break;
        case E_LAVABALL:
            if (e->state == ES_WAIT)
            {
                if (--e->timer <= 0)
                {
                    e->state = ES_ALIVE;
                    e->vy = -7.2f;
                }
            }
            else
            {
                e->vy += 0.22f;
                e->y += e->vy;
                if (e->vy > 0 && e->y >= e->oy)
                {
                    e->y = e->oy;
                    e->state = ES_WAIT;
                    e->timer = g->easy ? 160 : 110;
                }
            }
            break;
        case E_BOLT:
            e->y += e->vy;
            if (fs_solid(g, cell(e->x + e->w / 2), cell(e->y + e->h)))
            {
                new_part(g, P_SPARK, e->x + 3, e->y + e->h, 0, 0, 12);
                e->type = E_NONE;
            }
            break;
        default:
            break;
    }
}

/* Le danger touche-t-il Filou ? (la chaîne de feu : ses 4 flammes) */
static int hazard_hits(const game_t *g, const ent_t *e)
{
    const player_t *p = &g->p;
    if (e->type == E_FIREBAR)
    {
        for (int k = 1; k <= 4; k++)
        {
            float fx = e->x + cosf(e->vx) * (k * 8 - 2), fy = e->y + sinf(e->vx) * (k * 8 - 2);
            if (overlap(p->x + 1, p->y + 1, p->w - 2, p->h - 2, fx - 3, fy - 3, 6, 6))
                return 1;
        }
        return 0;
    }
    if (e->type == E_LAVABALL && e->state == ES_WAIT)
        return 0;
    return overlap(p->x + 1, p->y + 1, p->w - 2, p->h - 1, e->x + 1, e->y + 1, e->w - 2, e->h - 2);
}

/* ---- Boss ---------------------------------------------------------------------------- */

static void open_gates(game_t *g)
{
    for (int r = 0; r < g->h; r++)
        for (int c = 0; c < g->w; c++)
            if (FL_AT(g, r, c) == T_GATE)
            {
                FL_AT(g, r, c) = T_EMPTY;
                if ((r & 3) == 0)
                    debris_at(g, c, r, 2);
            }
}

static void boss_hit(game_t *g, ent_t *e)
{
    if (e->state != ES_ALIVE)
        return;
    g->boss_fire = 0;
    award(g, SC_1000, e->x + 6, e->y - 8);
    if (--g->boss_hp <= 0)
    {
        e->state = ES_FALLING;
        e->vy = -4.0f;
        e->vx = 0;
        g->boss = -1;
        g->score += 5000;
        open_gates(g);
        g->events |= EV_BOSSWIN;
        return;
    }
    e->state = ES_WAIT;
    e->timer = 70;
    e->vy = -3.0f;
    g->events |= EV_BOSSHIT;
}

/* Baron Blaireau : avance vers Filou dans son arène, saute de temps en temps,
 * plus vite à chaque coup reçu */
static void boss_step(game_t *g, ent_t *e)
{
    player_t *p = &g->p;
    int world = g->level / FL_PER_WORLD;
    float s = speed_scale(g);
    float rage = 1.0f + 0.3f * (g->boss_max - g->boss_hp);
    if (e->state == ES_WAIT)
    {
        walker_step(g, e, 0, 0);            /* sonné, clignote */
        if (--e->timer <= 0)
            e->state = ES_ALIVE;
        return;
    }
    e->timer++;
    if (e->timer % 40 == 0)
    {
        float dx = (p->x + p->w / 2) - (e->x + e->w / 2);
        if (fabsf(dx) > 8)
            e->dir = dx > 0 ? 1 : -1;
    }
    if (e->x < e->ox - 96) e->dir = 1;
    if (e->x > e->ox + 96) e->dir = -1;
    int every = 150 - 10 * world;
    if (e->on_ground && e->timer % every == every - 1)
        e->vy = -(5.5f + 0.15f * world);
    walker_step(g, e, (0.6f + 0.1f * world) * s * rage, 0);
}

static void item_step(game_t *g, ent_t *e)
{
    if (e->state == ES_EMERGE)
    {
        e->y -= 1.0f;
        if (--e->timer <= 0)
            e->state = ES_ALIVE;
        return;
    }
    float speed = e->type == E_CHILI ? 0 : e->type == E_SUPER ? 1.4f : 1.0f;
    walker_step(g, e, speed, 0);
    if (e->type == E_SUPER && e->on_ground)
        e->vy = -5.0f;   /* l'étoile rebondit */
}

static void fireball_step(game_t *g, ent_t *e)
{
    e->vy += 0.35f;
    if (e->vy > 4)
        e->vy = 4;
    float vx = e->vx;
    coll_t c = move_box(g, &e->x, &e->y, e->w, e->h, &e->vx, &e->vy, 0);
    if (c.ground)
        e->vy = -3.2f;
    if (c.wall || c.ceil)
    {
        new_part(g, P_SPARK, e->x + 4, e->y + 4, 0, 0, 12);
        e->type = E_NONE;
        return;
    }
    e->vx = vx;
    e->timer++;
    for (int i = 0; i < g->nb_ent; i++)
    {
        ent_t *o = &g->e[i];
        if (o->type == E_BOSS && o->awake && o->state != ES_FALLING &&
            overlap(e->x, e->y, e->w, e->h, o->x, o->y, o->w, o->h))
        {
            /* 4 boules de feu = un coup ; pendant qu'il est sonné elles s'éteignent */
            if (o->state == ES_ALIVE && ++g->boss_fire >= 4)
                boss_hit(g, o);
            else
                g->events |= EV_KICK;
            new_part(g, P_SPARK, e->x + 4, e->y + 4, 0, 0, 12);
            e->type = E_NONE;
            return;
        }
        if (is_enemy(o->type) && o->awake && o->state != ES_FALLING && o->state != ES_SQUASHED &&
            !(o->type == E_PLANT && o->h < 4) && o->type != E_GHOST &&
            overlap(e->x, e->y, e->w, e->h, o->x, o->y, o->w, o->h))
        {
            kill_enemy(g, o, e->dir);
            new_part(g, P_SPARK, e->x + 4, e->y + 4, 0, 0, 12);
            e->type = E_NONE;
            return;
        }
    }
}

static void platform_step(game_t *g, ent_t *e, int index)
{
    float t = g->steps * (6.2831853f / 300.0f) + ((int)(e->ox / FL_TILE) & 1) * 3.14159265f;
    float nx = e->x, ny = e->y;
    if (e->type == E_PLAT_H)
        nx = e->ox + 64.0f * sinf(t);
    else
        ny = e->oy + 40.0f * sinf(t);
    e->vx = nx - e->x;
    e->vy = ny - e->y;
    e->x = nx;
    e->y = ny;

    /* emporte Filou s'il est dessus */
    player_t *p = &g->p;
    if (p->riding == index && g->state == GS_PLAY)
    {
        float vx = e->vx, vy = e->vy;
        float oy = p->y;
        move_box(g, &p->x, &p->y, p->w, p->h, &vx, &vy, 0);
        if (e->vy < 0 && p->y > oy + e->vy + 0.01f)
            p->riding = -1;   /* tête contre un plafond : la plateforme passe à travers */
    }
}

/* Filou contre les ennemis et les bonus */
static void player_vs_ents(game_t *g, const finput_t *in, float prev_bottom)
{
    player_t *p = &g->p;
    for (int i = 0; i < g->nb_ent; i++)
    {
        ent_t *e = &g->e[i];
        if (e->type == E_NONE || !e->awake || e->state == ES_FALLING || e->state == ES_EMERGE)
            continue;
        if (e->type == E_PLANT && e->h < 4)
            continue;   /* dans son tuyau */
        if (is_hazard(e->type))
        {
            if (hazard_hits(g, e))
                player_hurt(g);   /* sans effet en géant ou avec l'étoile */
            continue;
        }
        if (!overlap(p->x + 1, p->y + 1, p->w - 2, p->h - 1, e->x, e->y, e->w, e->h))
            continue;

        switch (e->type)
        {
            case E_BERRY:
                e->type = E_NONE;
                if (p->form == FORM_SMALL)
                    set_form(g, FORM_BIG);
                award(g, SC_1000, e->x, e->y - 8);
                g->events |= EV_GROW;
                continue;
            case E_CHILI:
                e->type = E_NONE;
                if (p->form != FORM_FIRE)
                    set_form(g, FORM_FIRE);
                award(g, SC_1000, e->x, e->y - 8);
                g->events |= EV_GROW;
                continue;
            case E_HEART:
                e->type = E_NONE;
                award(g, SC_1UP, e->x, e->y - 8);
                continue;
            case E_ACORN:
                e->type = E_NONE;
                set_giant(g);
                award(g, SC_1000, e->x, e->y - 8);
                continue;
            case E_SUPER:
                e->type = E_NONE;
                p->star = FL_STAR_STEPS;
                award(g, SC_1000, e->x, e->y - 8);
                g->events |= EV_SUPER;
                continue;
            case E_BOSS:
            {
                int above = p->vy > 0 && prev_bottom <= e->y + 10;
                if (above || p->giant || p->star)
                {
                    if (e->state == ES_ALIVE)
                        boss_hit(g, e);
                    if (above)
                    {
                        p->y = e->y - p->h;
                        p->vy = in->jump ? -STOMP_V_A : -STOMP_V;
                        p->jump_held = in->jump;
                        p->pound = 0;
                    }
                    else
                        p->vx = (p->x < e->x) ? -2.5f : 2.5f;
                    g->events |= EV_STOMP;
                }
                else if (e->state == ES_ALIVE)
                    player_hurt(g);
                continue;
            }
            default:
                break;
        }
        if (!is_enemy(e->type) || e->state == ES_SQUASHED)
            continue;
        if (p->giant || p->star)
        {
            kill_enemy(g, e, p->dir);   /* géant ou étoile : renverse tout ce qu'il touche */
            continue;
        }

        int from_above = p->vy > 0 && prev_bottom <= e->y + 6;
        int stompable = (e->type != E_HEDGEHOG || g->easy) && e->type != E_PLANT && e->type != E_GHOST &&
                        e->type != E_JELLY;
        if (from_above && stompable)
        {
            int sc = p->stomp_chain < 7 ? SC_200 + p->stomp_chain : SC_1UP;
            if (p->stomp_chain < 8)
                p->stomp_chain++;
            switch (e->type)
            {
                case E_SLIME:
                    e->state = ES_SQUASHED;
                    e->timer = 30;
                    break;
                case E_BEETLE:
                    if (e->state == ES_SHELL)
                    {
                        e->state = ES_SHELL_SLIDE;
                        e->dir = (p->x + p->w / 2 < e->x + e->w / 2) ? 1 : -1;
                        e->timer = 12;
                    }
                    else
                    {
                        e->state = ES_SHELL;
                        e->timer = 0;
                    }
                    break;
                default:
                    e->state = ES_FALLING;
                    e->vy = 0;
                    e->vx = 0;
                    break;
            }
            award(g, sc, e->x, e->y - 8);
            p->y = e->y - p->h;
            p->vy = in->jump ? -STOMP_V_A : -STOMP_V;
            p->jump_held = in->jump;
            p->pound = 0;
            g->events |= EV_STOMP;
        }
        else if (e->type == E_BEETLE && e->state == ES_SHELL)
        {
            /* carapace immobile : on la lance d'un coup de patte */
            e->state = ES_SHELL_SLIDE;
            e->dir = (p->x + p->w / 2 < e->x + e->w / 2) ? 1 : -1;
            e->timer = 12;
            g->events |= EV_KICK;
        }
        else if (e->type == E_BEETLE && e->state == ES_SHELL_SLIDE && e->timer > 0)
            continue;   /* elle vient d'être lancée */
        else
            player_hurt(g);
    }
}

/* ---- Caméra ------------------------------------------------------------------------- */

static float cam_lead;

static void camera_step(game_t *g, int snap)
{
    player_t *p = &g->p;
    cam_lead += (p->dir * 20.0f - cam_lead) * 0.04f;
    float target = p->x + p->w / 2 - FL_VIEW_W / 2 + cam_lead;
    float maxc = (float)(g->w * FL_TILE - FL_VIEW_W);
    if (target < 0) target = 0;
    if (target > maxc) target = maxc;
    /* verticale : seulement dans les niveaux plus hauts que l'écran ; Filou un peu sous le milieu */
    float ty = p->y + p->h / 2 - FL_VIEW_H * 0.55f;
    float maxy = (float)(g->h * FL_TILE - FL_VIEW_H);
    if (ty > maxy) ty = maxy;
    if (ty < 0) ty = 0;
    if (snap)
    {
        g->cam_x = target;
        g->cam_y = ty;
    }
    else
    {
        g->cam_x += (target - g->cam_x) * 0.18f;
        g->cam_y += (ty - g->cam_y) * 0.15f;
    }
}

/* Blocs clignotants : le violet et le bleu se relaient (FL_BLINK_*).
 * Un bloc qui devrait devenir plein là où se trouve Filou attend qu'il parte. */
static void blink_step(game_t *g)
{
    uint32_t ph = FL_BLINK_PH(g->steps);
    if (!g->has_blink || (ph != 0 && ph != 20 && ph != 150 && ph != 170 && !g->blink_pending))
        return;
    player_t *p = &g->p;
    g->blink_pending = 0;
    for (int r = 0; r < g->h; r++)
        for (int c = 0; c < g->w; c++)
        {
            uint8_t *t = &FL_AT(g, r, c);
            int a = *t == T_BLINK_A || *t == T_BLINK_A_OFF;
            int b = *t == T_BLINK_B || *t == T_BLINK_B_OFF;
            if (!a && !b)
                continue;
            int want = a ? FL_BLINK_A_ON(ph) : FL_BLINK_B_ON(ph);
            int on = *t == T_BLINK_A || *t == T_BLINK_B;
            if (want && !on)
            {
                if (overlap(p->x, p->y, p->w, p->h, (float)(c * FL_TILE), (float)(r * FL_TILE), FL_TILE, FL_TILE))
                {
                    g->blink_pending = 1;
                    continue;
                }
                *t = a ? T_BLINK_A : T_BLINK_B;
            }
            else if (!want && on)
                *t = a ? T_BLINK_A_OFF : T_BLINK_B_OFF;
        }
}

/* Canons à l'écran : tirent une roquette vers Filou à intervalle régulier */
static void cannons_step(game_t *g)
{
    player_t *p = &g->p;
    int every = g->easy ? CANNON_EVERY * 3 / 2 : CANNON_EVERY;
    for (int i = 0; i < g->nb_cannon; i++)
    {
        int col = g->cannon[i].col, row = g->cannon[i].row;
        float cx = (float)(col * FL_TILE);
        if (cx + FL_TILE < g->cam_x || cx > g->cam_x + FL_VIEW_W ||
            row * FL_TILE + FL_TILE < g->cam_y || row * FL_TILE > g->cam_y + FL_VIEW_H)
            continue;
        if ((g->steps + (uint32_t)col * 53) % (uint32_t)every != 0 || fs_tile(g, col, row) != T_CANNON)
            continue;
        float dx = (p->x + p->w / 2) - (cx + 8);
        if (fabsf(dx) < 24)
            continue;   /* trop près : il saute dessus */
        int dir = dx > 0 ? 1 : -1;
        if (fs_solid(g, col + dir, row))
            continue;
        ent_t *e = new_ent(g, E_ROCKET, dir > 0 ? cx + FL_TILE : cx - 14, (float)(row * FL_TILE + 3), 14, 10);
        if (!e)
            continue;
        e->dir = (int8_t)dir;
        e->awake = 1;
        new_part(g, P_DUST, dir > 0 ? cx + 14 : cx - 2, (float)(row * FL_TILE + 4), dir * 0.6f, -0.2f, 16);
        g->events |= EV_CANNON;
    }
}

/* ---- Partie --------------------------------------------------------------------------- */

void fs_new_game(game_t *g, int easy)
{
    memset(g, 0, sizeof *g);
    g->easy = easy;
    g->lives = easy ? 5 : 3;
    g->p.form = FORM_SMALL;
}

void fs_load_level(game_t *g, int level, int keep_checkpoint)
{
    const level_t *lv = &fl_levels[level];
    int form = g->p.form;
    float cx = g->start_x, cy = g->start_y;
    int had_check = g->checkpoint && keep_checkpoint && g->level == level;

    g->level = level;
    g->theme = lv->theme;
    g->flags = lv->flags;
    memset(g->e, 0, sizeof g->e);
    memset(g->parts, 0, sizeof g->parts);
    memset(g->bumps, 0, sizeof g->bumps);
    memset(g->multi, 0, sizeof g->multi);
    g->nb_ent = 0;
    g->spring_anim = 0;
    g->door_col = -1;
    g->checkpoint = 0;
    g->sw_red = 1;
    g->nb_warp = 0;
    g->nb_star = 0;
    g->boss = -1;
    g->boss_fire = 0;
    g->nb_cannon = 0;
    g->tramp_anim = 0;
    memset(g->fcloud, 0, sizeof g->fcloud);
    g->has_blink = 0;
    g->blink_pending = 0;
    if (!had_check)
        g->stars_got = 0;   /* repartir d'une lanterne garde les étoiles prises */

    /* la carte reçoit d'abord les caractères, convertis en cases sur place */
    int w = fl_build_level(level, (char *)g->map, &g->h);
    g->w = w;
    float sx = 3 * FL_TILE, sy = 13 * FL_TILE;

    for (int r = 0; r < g->h; r++)
        for (int c = 0; c < w; c++)
        {
            char ch = (char)FL_AT(g, r, c);
            float x = (float)(c * FL_TILE), y = (float)(r * FL_TILE);
            tile_t t = T_EMPTY;
            ent_t *e;
            switch (ch)
            {
                case '#': t = T_GROUND; break;
                case 'X': t = T_STONE; break;
                case 'B': t = T_BRICK; break;
                case '?': t = T_QGEM; break;
                case '!': t = T_QPOWER; break;
                case '+': t = T_QLIFE; break;
                case '$': t = T_QMULTI; break;
                case '=': t = T_PLANK; break;
                case 'o': t = T_GEM; break;
                case '^': t = T_SPIKE; break;
                case 'J': t = T_SPRING; break;
                case 'T': t = T_COL_TOP; break;
                case 'I': t = T_COL; break;
                case '~': t = T_LAVA_TOP; break;
                case '%': t = T_LAVA; break;
                case 'C': t = T_CHECK; break;
                case 'D': t = T_DOOR; g->door_col = c; g->door_row = r; break;
                case '*': t = T_DECO_BUSH; break;
                case ',': t = T_DECO_TUFT; break;
                case '>': t = T_DECO_SIGN; break;
                case '@': sx = x + 3; sy = y; break;
                case 's': new_ent(g, E_SLIME, x - 1, y + 2, 18, 14); break;
                case 'h': new_ent(g, E_HEDGEHOG, x - 1, y + 2, 18, 14); break;
                case 'k': new_ent(g, E_BEETLE, x - 1, y + 2, 18, 14); break;
                case 'p': new_ent(g, E_BIRD, x - 1, y + 2, 18, 12); break;
                case 'a': e = new_ent(g, E_BAT, x, y, 16, 12); if (e) e->state = ES_WAIT; break;
                case 'm': e = new_ent(g, E_PLAT_H, x, y, 48, 8); if (e) e->awake = 1; break;
                case 'n': e = new_ent(g, E_PLAT_V, x, y, 48, 8); if (e) e->awake = 1; break;
                case 'M': t = T_QGIANT; break;
                case 'U': t = T_QSTAR; break;
                case '[': t = T_PIPE_TL; break;
                case ']': case ')': t = T_PIPE_TR; break;
                case '{': t = T_PIPE_L; break;
                case '}': t = T_PIPE_R; break;
                case '(':
                    t = T_PIPE_TL;
                    e = new_ent(g, E_PLANT, x + 10, y - 1, 12, 1);
                    if (e)
                    {
                        e->oy = (float)y;
                        e->timer = (int16_t)((c * 37) % 90);
                    }
                    break;
                case 'V':
                    t = T_CANNON;
                    if (g->nb_cannon < FL_NB_CANNON)
                    {
                        g->cannon[g->nb_cannon].col = (int16_t)c;
                        g->cannon[g->nb_cannon].row = (int16_t)r;
                        g->nb_cannon++;
                    }
                    break;
                case 'j': t = T_TRAMP; break;
                case 'L': t = T_CRUMBLE; break;
                case 'F': t = T_FAN; break;
                case 'Y': t = T_CONV_R; break;
                case 'y': t = T_CONV_L; break;
                case 'N': t = T_SPIKE_T; break;
                case 'E': t = T_BLINK_A; g->has_blink = 1; break;
                case 'e': t = T_BLINK_B_OFF; g->has_blink = 1; g->blink_pending = 1; break;
                case 'H':
                    e = new_ent(g, E_CRUSHER, x - 4, y, 24, 24);
                    if (e) e->state = ES_WAIT;
                    break;
                case 'R':
                    t = T_USED;   /* le pivot est un bloc plein */
                    e = new_ent(g, E_FIREBAR, x + 8, y + 8, 1, 1);
                    if (e) e->dir = (c & 1) ? -1 : 1;
                    break;
                case 'O':
                    e = new_ent(g, E_LAVABALL, x + 2, y + 72, 12, 12);   /* sous le bas de l'écran */
                    if (e)
                    {
                        e->state = ES_WAIT;
                        e->timer = (int16_t)(20 + (c * 29) % 100);
                    }
                    break;
                case 'g': new_ent(g, E_GHOST, x + 1, y + 1, 14, 14); break;
                case 'r': new_ent(g, E_FROG, x + 1, y + 4, 14, 12); break;
                case 'z': new_ent(g, E_STORM, x - 4, y, 22, 14); break;
                case 'w': t = T_WATER; break;
                case 'u': e = new_ent(g, E_FISH, x - 2, y + 2, 18, 12); if (e) e->dir = -1; break;
                case 'G': new_ent(g, E_JELLY, x + 1, y, 14, 18); break;
                case 'c': t = T_CLOUD; break;
                case 'f': t = T_FCLOUD; break;
                case 'P': t = T_SWITCH; break;
                case 'Q': t = T_RED_ON; break;
                case 'q': t = T_RED_OFF; break;
                case 'b': t = T_BLUE_OFF; break;
                case 'W': t = T_GATE; break;
                case '&':
                    t = T_STAR;
                    if (g->nb_star < FL_NB_STARS)
                    {
                        g->star[g->nb_star].col = (int16_t)c;
                        g->star[g->nb_star].row = (int16_t)r;
                        g->nb_star++;
                    }
                    break;
                case 'Z':
                {
                    int world = level / FL_PER_WORLD;
                    e = new_ent(g, E_BOSS, x - 6, y + FL_TILE - 28, 28, 28);
                    if (e)
                    {
                        g->boss = (int)(e - g->e);
                        g->boss_max = 3 + (world >= 4) + (world == FL_NB_WORLDS - 1) - (g->easy ? 1 : 0);
                        g->boss_hp = g->boss_max;
                    }
                    break;
                }
                default:
                    if (ch >= '1' && ch <= '9')
                    {
                        t = T_WARP;
                        if (g->nb_warp < FL_NB_WARP)
                        {
                            g->warp[g->nb_warp].col = (int16_t)c;
                            g->warp[g->nb_warp].row = (int16_t)r;
                            g->warp[g->nb_warp].id = (uint8_t)(ch - '0');
                            g->nb_warp++;
                        }
                    }
                    break;
            }
            FL_AT(g, r, c) = (uint8_t)t;
        }

    /* étoiles numérotées de gauche à droite */
    for (int i = 1; i < g->nb_star; i++)
        for (int j = i; j > 0 && g->star[j].col < g->star[j - 1].col; j--)
        {
            int16_t tc = g->star[j].col, tr = g->star[j].row;
            g->star[j] = g->star[j - 1];
            g->star[j - 1].col = tc;
            g->star[j - 1].row = tr;
        }
    for (int k = 0; k < g->nb_star; k++)
        if (g->stars_got & (1u << k))
            set_tile(g, g->star[k].col, g->star[k].row, T_EMPTY);

    if (had_check)
    {
        sx = cx;
        sy = cy;
        g->checkpoint = 1;
        /* la lanterne reste allumée */
        int c = cell(cx), r = cell(cy);
        if (fs_tile(g, c, r) == T_CHECK)
            set_tile(g, c, r, T_CHECK_ON);
    }
    g->start_x = sx;
    g->start_y = sy;

    player_t *p = &g->p;
    memset(p, 0, sizeof *p);
    p->form = (uint8_t)form;
    if (g->easy && p->form == FORM_SMALL)
        p->form = FORM_BIG;                 /* facile : chaque vie commence grand */
    p->w = SMALL_W;
    p->h = p->form == FORM_SMALL ? SMALL_H : BIG_H;
    p->x = sx;
    p->y = sy + FL_TILE - p->h;
    p->dir = 1;
    p->riding = -1;
    p->giant = 0;
    p->safe_x = p->x;
    p->safe_y = p->y + p->h;

    g->time_left = g->easy ? -1 : lv->time;
    g->time_sub = 0;
    g->state = GS_PLAY;
    g->state_steps = 0;
    g->bonus_left = 0;
    cam_lead = 20;
    camera_step(g, 1);
}

static void parts_step(game_t *g)
{
    for (int i = 0; i < FL_NB_PART; i++)
    {
        part_t *q = &g->parts[i];
        if (q->type == P_NONE)
            continue;
        if (--q->life <= 0)
        {
            q->type = P_NONE;
            continue;
        }
        switch (q->type)
        {
            case P_DEBRIS: q->vy += 0.3f; q->frame++; break;
            case P_GEM:    q->vy += 0.32f; break;
            case P_DUST:   q->vy -= 0.02f; break;
            default: break;
        }
        q->x += q->vx;
        q->y += q->vy;
    }
}

void fs_step(game_t *g, const finput_t *in)
{
    player_t *p = &g->p;
    g->steps++;
    g->state_steps++;
    for (int i = 0; i < FL_NB_BUMP; i++)
        if (g->bumps[i].timer > 0)
            g->bumps[i].timer--;
    if (g->spring_anim > 0)
        g->spring_anim--;
    if (g->tramp_anim > 0)
        g->tramp_anim--;
    fclouds_step(g);

    /* plateformes d'abord : elles emportent Filou */
    for (int i = 0; i < g->nb_ent; i++)
        if (g->e[i].type == E_PLAT_H || g->e[i].type == E_PLAT_V)
            platform_step(g, &g->e[i], i);

    if (g->state == GS_PLAY)
    {
        float prev_bottom = p->y + p->h;
        int was_ground = p->on_ground;
        player_step(g, in);
        if (p->on_ground && !was_ground && fabsf(p->vx) > 1.2f)
            new_part(g, P_DUST, p->x + p->w / 2 - 2, p->y + p->h - 4, -p->vx * 0.2f, 0, 16);
        if (g->state == GS_PLAY)
            player_vs_ents(g, in, prev_bottom);
        cannons_step(g);
        blink_step(g);

        /* chrono */
        if (g->time_left > 0 && ++g->time_sub >= FL_HZ)
        {
            g->time_sub = 0;
            g->time_left--;
            if (g->time_left == 60)
                g->events |= EV_HURRY;
            if (g->time_left == 0)
                player_die(g);
        }
    }
    else if (g->state == GS_WARP)
    {
        /* descend dans le terrier, ressort de l'autre */
        if (g->state_steps <= 24)
            p->y += 1.0f;
        if (g->state_steps == 24)
        {
            int tc = g->warp[g->warp_to].col, tr = g->warp[g->warp_to].row;
            p->x = tc * FL_TILE + 8 - p->w / 2.0f;
            p->y = (float)(tr * FL_TILE - p->h + 24);
            cam_lead = 0;
            camera_step(g, 1);
        }
        if (g->state_steps > 24)
            p->y -= 1.0f;
        if (g->state_steps >= 48)
        {
            int tr = g->warp[g->warp_to].row;
            p->y = (float)(tr * FL_TILE - p->h);
            p->vy = 0;
            p->on_ground = 1;
            p->prev_down = 1;               /* il faut relâcher bas pour repartir */
            g->state = GS_PLAY;
            g->state_steps = 0;
        }
    }
    else if (g->state == GS_DYING)
    {
        /* petit arrêt, puis Filou saute et tombe hors de l'écran */
        if (g->state_steps > 24)
        {
            p->vy += 0.3f;
            p->y += p->vy;
        }
    }
    else if (g->state == GS_CLEAR)
    {
        /* Filou entre dans le portail, puis le temps restant devient des points */
        float dx = (g->door_col * FL_TILE + 8) - (p->x + p->w / 2);
        if (fabsf(dx) > 0.8f)
        {
            p->dir = dx > 0 ? 1 : -1;
            p->x += p->dir * 0.8f;
            p->run_anim += 0.1f;
        }
        p->vy += GRAV;
        float vx = 0;
        coll_t c = move_box(g, &p->x, &p->y, p->w, p->h, &vx, &p->vy, 0);
        p->on_ground = c.ground;
        if (g->state_steps > 60 && g->bonus_left > 0)
        {
            int n = g->bonus_left >= 2 ? 2 : 1;
            g->bonus_left -= n;
            g->time_left -= n;
            g->score += 10 * n;
            if ((g->state_steps & 3) == 0)
                g->events |= EV_TICK;
        }
    }

    /* entités */
    float left = g->cam_x - 48, right = g->cam_x + FL_VIEW_W + 32;
    for (int i = 0; i < g->nb_ent; i++)
    {
        ent_t *e = &g->e[i];
        if (e->type == E_NONE || e->type == E_PLAT_H || e->type == E_PLAT_V)
            continue;
        if (!e->awake)
        {
            if (e->x < right && e->x + e->w > left &&
                e->y < g->cam_y + FL_VIEW_H + 48 && e->y + e->h > g->cam_y - 96)
                e->awake = 1;
            else
                continue;
        }
        if ((g->state == GS_DYING || g->state == GS_WARP) && e->type != E_FIREBALL)
            continue;   /* tout se fige pendant la mort de Filou ou un terrier */
        if (e->type == E_BOSS)
        {
            if (e->state == ES_FALLING)
                enemy_step(g, e);
            else
                boss_step(g, e);
        }
        else if (is_enemy(e->type))
            enemy_step(g, e);
        else if (is_hazard(e->type))
            hazard_step(g, e);
        else if (e->type == E_FIREBALL)
            fireball_step(g, e);
        else if (is_item(e->type))
            item_step(g, e);
        if (e->type == E_NONE)
            continue;
        /* disparaît en tombant ou loin derrière la caméra */
        if (e->y > g->h * FL_TILE + 32 || e->y > g->cam_y + FL_VIEW_H + 240 || (e->x < g->cam_x - 200 && e->type != E_BOSS) ||
            (e->type == E_FIREBALL && (e->x > g->cam_x + FL_VIEW_W + 8 || e->x < g->cam_x - 16)) ||
            (e->type == E_ROCKET && e->x > g->cam_x + FL_VIEW_W + 120))
            e->type = E_NONE;
    }
    while (g->nb_ent > 0 && g->e[g->nb_ent - 1].type == E_NONE)
        g->nb_ent--;

    parts_step(g);
    if (g->state != GS_DYING && g->state != GS_WARP)
        camera_step(g, 0);
}
