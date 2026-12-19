/* Simulation de Rocket Space : 60 pas par seconde, aucun accès matériel
 * (voir rocket_game.h) */
#pragma GCC optimize("O3")

#include <string.h>
#include <math.h>
#include "rocket_game.h"
#include "display.h"   /* RGB565 */

/* ---- Réglages ------------------------------------------------------------ */

#define BOOST          1.7f     /* vitesse tant que A est tenu, score x2 */
#define LAP_SPEEDUP    0.12f    /* vitesse en plus à chaque tour */
#define MAX_SPEEDUP    1.48f
#define EASY_SPEED     0.70f

/* Pilotage : la pente (px de côté par px parcouru) suit le stick ; elle ne
 * dépend pas de la vitesse, donc un virage passe aussi avec le boost */
#define MAX_SLOPE      0.75f
#define SLOPE_RATE     0.25f    /* inertie : part de l'écart rattrapée par pas */

#define EASY_WIDEN     14       /* px ajoutés de chaque côté de la route */
#define GATE_HALF      27       /* demi-ouverture des portes */
#define EASY_GATE      12
#define BAR_HALF       3        /* demi-épaisseur des barrières */

#define INV_STEPS      100      /* invincible après un choc */
#define CRYSTAL_PTS    20
#define CRYSTAL_GAP    36       /* px entre deux cristaux */
#define CHAIN_STEPS    50       /* délai pour enchaîner deux cristaux */

/* Silhouette de la fusée pour les collisions : (hauteur, demi-largeur) */
static const int8_t hull[][2] = {{11, 1}, {6, 3}, {0, 4}, {-5, 5}, {-9, 6}};
#define NB_HULL ((int)(sizeof(hull) / sizeof(hull[0])))

/* ---- Outils -------------------------------------------------------------- */

static uint32_t rnd(rk_game_t *g)
{
    g->rng ^= g->rng << 13;
    g->rng ^= g->rng >> 17;
    g->rng ^= g->rng << 5;
    return g->rng;
}

/* Hasard fixe : le circuit est le même à chaque partie, on peut l'apprendre */
static uint32_t hash(uint32_t a, uint32_t b)
{
    uint32_t h = a * 0x9E3779B1u ^ (b + 0x7F4A7C15u) * 0x85EBCA6Bu;
    h ^= h >> 15;
    h *= 0x2C1B3C6Du;
    return h ^ (h >> 13);
}

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static float smooth(float t)
{
    t = clampf(t, 0.0f, 1.0f);
    return t * t * (3.0f - 2.0f * t);
}

int32_t rk_sector_len(int sector)
{
    const rk_sector_t *s = &rk_sectors[rk_theme(sector)];
    int32_t len = 0;
    for (int i = 0; i < s->nb; i++)
        len += s->segs[i].len;
    return len;
}

float rk_obst_x(const rk_obst_t *o, uint32_t t)
{
    return o->amp == 0.0f ? o->cx : o->cx + o->amp * sinf(o->phase + o->rate * (float)t);
}

float rk_obst_size(const rk_obst_t *o, uint32_t t)
{
    float wave = 0.5f + 0.5f * sinf(o->phase + o->rate * 1.6f * (float)t);
    if (o->kind == RK_PULSE)
        return 8.0f + (o->size - 8.0f) * wave;
    if (o->kind == RK_PISTON)
        return o->size * (0.55f + 0.45f * wave);   /* jamais fermée */
    return o->size;
}

/* ---- Construction du circuit --------------------------------------------- */

static void add_obst(rk_game_t *g, int kind, int size, int32_t d, float cx, float amp, uint32_t h)
{
    for (int i = 0; i < RK_NB_OBST; i++)
    {
        rk_obst_t *o = &g->obst[i];
        if (o->kind)
            continue;
        o->kind = (uint8_t)kind;
        o->size = (uint8_t)size;
        o->look = (uint8_t)(h >> 24);
        o->d = d;
        o->cx = cx;
        o->amp = amp;
        o->phase = (float)(h & 255) * 0.0245f;
        o->rate = g->easy ? 0.018f : 0.026f;
        return;
    }
}

static void add_pick(rk_game_t *g, int kind, int32_t d, float x)
{
    for (int i = 0; i < RK_NB_PICK; i++)
        if (!g->pick[i].kind)
        {
            g->pick[i] = (rk_pick_t){(uint8_t)kind, (int16_t)x, d};
            return;
        }
}

/* Obstacles et bonus d'un tronçon qui commence en g->seg_d */
static void place_segment(rk_game_t *g, const rk_seg_t *s, float cx, float w)
{
    uint32_t seed = hash((uint32_t)g->gen_sector, (uint32_t)g->gen_seg);
    float half = w * 0.5f;
    bool bars = s->kind == RK_LASER || s->kind == RK_GATE || s->kind == RK_SLIDE || s->kind == RK_PISTON;
    bool rocks = s->kind == RK_ROCKS || s->kind == RK_DRIFT;

    bool hazards = s->kind == RK_PULSE || s->kind == RK_SPIN || s->kind == RK_COMET || s->kind == RK_HOLE;

    if (bars || rocks || hazards)
        for (int k = 0; k < s->n; k++)
        {
            uint32_t h = hash(seed, (uint32_t)k);
            float u = (float)((h >> 8) & 255) / 255.0f;   /* 0..1 */
            int side = ((k + seed) & 1) ? 1 : -1;
            int32_t d = g->seg_d + (int32_t)(s->len * (0.30f + 0.70f * (k + 0.5f) / s->n));
            int gate = GATE_HALF + (g->easy ? EASY_GATE : 0);

            if (s->kind == RK_PULSE)
                add_obst(g, RK_PULSE, g->easy ? 22 : 30, d, cx + side * u * (half - 45.0f), 0.0f, h);
            else if (s->kind == RK_SPIN)
                add_obst(g, RK_SPIN, g->easy ? 28 : 36, d, cx + side * u * (half - 70.0f), 0.0f, h);
            else if (s->kind == RK_COMET)
                add_obst(g, RK_COMET, 9, d, cx + side * u * (half - 20.0f), 0.0f, h);
            else if (s->kind == RK_HOLE)
                add_obst(g, RK_HOLE, 11, d, cx + side * (0.2f + 0.8f * u) * (half - 50.0f), 0.0f, h);
            else if (s->kind == RK_PISTON)
                add_obst(g, RK_PISTON, gate + 4, d, cx + side * u * (half - gate - 14.0f), 0.0f, h);
            else if (rocks)
            {
                if (g->easy && (k & 1))
                    continue;   /* mode facile : un astéroïde sur deux */
                int r = 10 + (int)(h % 6);
                if (s->kind == RK_ROCKS)
                    /* tantôt à gauche, tantôt à droite, jamais contre le bord */
                    add_obst(g, RK_ROCKS, r, d, cx + side * u * (half - 30.0f), 0.0f, h);
                else
                    add_obst(g, RK_DRIFT, r, d, cx, half - r - 10.0f, h);
            }
            else if (s->kind == RK_LASER)
            {
                /* une porte collée à un bord : il ne reste qu'un demi-laser */
                int size = (int)(half * 0.5f) + (g->easy ? 8 : 0);
                add_obst(g, RK_LASER, size, d, cx + side * (half - size), 0.0f, h);
                if (s->item == RK_CRYSTALS)
                    add_pick(g, RK_CRYSTALS, d, cx + side * (half - size));
            }
            else if (s->kind == RK_GATE)
            {
                float x = cx + side * (0.35f + 0.65f * u) * (half - gate - 10.0f);
                add_obst(g, RK_GATE, gate, d, x, 0.0f, h);
                if (s->item == RK_CRYSTALS)
                    for (int c = -1; c <= 1; c++)
                        add_pick(g, RK_CRYSTALS, d + c * 22, x);
            }
            else
                add_obst(g, RK_SLIDE, gate, d, cx, half - gate - 8.0f, h);
        }

    if (s->item == RK_SHIELD)
    {
        /* dans un îlot : au milieu d'une des deux branches */
        float x = cx;
        if (s->kind == RK_ISLAND)
            x += ((seed & 1) ? 1.0f : -1.0f) * (half + s->n * 0.5f) * 0.5f;
        add_pick(g, RK_SHIELD, g->seg_d + (int32_t)(s->len * 0.64f), x);
    }
    if (s->item == RK_CRYSTALS && !bars)
        for (int32_t k = CRYSTAL_GAP / 2; k < s->len; k += CRYSTAL_GAP)
        {
            float t = (float)k / s->len, x;
            if (s->kind == RK_ISLAND)
            {
                if (t < 0.45f || t > 0.75f)
                    continue;
                x = cx + ((seed & 1) ? 1.0f : -1.0f) * (half + s->n * 0.5f) * 0.5f;
            }
            else
            {
                /* groupes de 4 cristaux au milieu de la route */
                if (((k / CRYSTAL_GAP) % 6) >= 4)
                    continue;
                x = g->from_cx + (cx - g->from_cx) * smooth(t);
            }
            add_pick(g, RK_CRYSTALS, g->seg_d + k, x);
        }
}

/* Ajoute une ligne de RK_ROW px au bout de la route */
static void gen_row(rk_game_t *g)
{
    const rk_sector_t *sec = &rk_sectors[rk_theme(g->gen_sector)];
    if (g->gen_d - g->seg_d >= sec->segs[g->gen_seg].len)
    {
        /* tronçon suivant, qui part de l'arrivée de celui-ci */
        const rk_seg_t *old = &sec->segs[g->gen_seg];
        g->from_cx = (g->gen_sector / RK_SECTORS) & 1 ? RK_W - old->cx : old->cx;
        g->from_w = old->w;
        g->seg_d += old->len;
        if (++g->gen_seg >= sec->nb)
        {
            g->gen_seg = 0;
            g->gen_sector++;
            g->sector_d[g->gen_sector & 3] = g->seg_d;
            sec = &rk_sectors[rk_theme(g->gen_sector)];
        }
        g->gen_d = g->seg_d;
    }

    const rk_seg_t *s = &sec->segs[g->gen_seg];
    /* un tour sur deux, le circuit est en miroir */
    float cx = (g->gen_sector / RK_SECTORS) & 1 ? RK_W - s->cx : s->cx;
    if (g->gen_d == g->seg_d)
        place_segment(g, s, cx, s->w);

    float t = (float)(g->gen_d - g->seg_d) / s->len;
    float e = smooth(s->kind == RK_FREE ? t : t / 0.30f);
    float c = g->from_cx + (cx - g->from_cx) * e;
    float half = (g->from_w + (s->w - g->from_w) * e) * 0.5f + (g->easy ? EASY_WIDEN : 0);

    /* parois irrégulières, lissées sur deux lignes */
    uint32_t n = (uint32_t)(g->gen_d / RK_ROW);
    int nl = 0, nr = 0;
    if (sec->rough)
    {
        int m = 2 * sec->rough + 1;
        nl = (int)(hash(n / 2, 1) % m + hash(n / 2 + (n & 1), 1) % m) / 2 - sec->rough;
        nr = (int)(hash(n / 2, 2) % m + hash(n / 2 + (n & 1), 2) % m) / 2 - sec->rough;
    }

    rk_row_t *row = &g->rows[n % RK_ROWS];
    row->l = (int16_t)clampf(c - half + nl, 5, RK_W - 5);
    row->r = (int16_t)clampf(c + half + nr, 5, RK_W - 5);
    row->il = row->ir = 0;
    row->sector = (int16_t)g->gen_sector;
    if (s->kind == RK_ISLAND)
    {
        float iw = s->n * 0.5f * smooth((t - 0.25f) / 0.20f) * smooth((0.95f - t) / 0.20f);
        if (iw >= 2.0f)
        {
            row->il = (int16_t)(c - iw + nl * 0.5f);
            row->ir = (int16_t)(c + iw + nr * 0.5f);
        }
    }
    g->gen_d += RK_ROW;
}

rk_row_t rk_road(const rk_game_t *g, int32_t d)
{
    if (d < 0)
        d = 0;
    const rk_row_t *a = &g->rows[(d / RK_ROW) % RK_ROWS];
    const rk_row_t *b = &g->rows[(d / RK_ROW + 1) % RK_ROWS];
    int f = (int)(d % RK_ROW);
    rk_row_t o = *a;
    o.l = (int16_t)(a->l + (b->l - a->l) * f / RK_ROW);
    o.r = (int16_t)(a->r + (b->r - a->r) * f / RK_ROW);
    if (a->ir > a->il && b->ir > b->il)
    {
        o.il = (int16_t)(a->il + (b->il - a->il) * f / RK_ROW);
        o.ir = (int16_t)(a->ir + (b->ir - a->ir) * f / RK_ROW);
    }
    return o;
}

/* ---- Particules ---------------------------------------------------------- */

static void spark(rk_game_t *g, float x, float y, float speed, uint16_t color, int life)
{
    for (int i = 0; i < RK_NB_PART; i++)
    {
        rk_part_t *p = &g->part[i];
        if (p->life)
            continue;
        float a = (float)(rnd(g) & 1023) * 0.00614f;
        float v = speed * (0.3f + 0.7f * (float)(rnd(g) & 255) / 255.0f);
        *p = (rk_part_t){x, y, v * cosf(a), v * sinf(a), color,
                         (uint8_t)(life / 2 + (int)(rnd(g) % (uint32_t)life) / 2 + 1)};
        return;
    }
}

static void explode(rk_game_t *g, float x, float y, int n, float speed)
{
    static const uint16_t colors[4] = {
        RGB565(255, 250, 200), RGB565(255, 200, 60), RGB565(255, 120, 30), RGB565(200, 200, 220)};
    for (int i = 0; i < n; i++)
        spark(g, x, y, speed, colors[i & 3], 50);
}

/* ---- Partie -------------------------------------------------------------- */

void rk_start(rk_game_t *g, bool easy, bool demo)
{
    memset(g, 0, sizeof *g);   /* CCM-RAM non initialisée au démarrage */
    g->state = demo ? RK_DEMO : RK_PLAY;
    g->easy = easy;
    g->rng = 0x1234567;
    g->d = RK_H - RK_SHIP_Y + 4;   /* la route existe aussi derrière la fusée */
    g->x = RK_W / 2;
    g->slow = 1.0f;
    g->shield = easy ? 3 : 1;
    g->speed = 1.0f;
    g->from_cx = RK_W / 2;
    g->from_w = 190;
    for (int i = 0; i < RK_NB_TRAIL; i++)
        g->trail_x[i] = RK_W / 2;
    while (g->gen_d < g->d + RK_AHEAD)
        gen_row(g);
}

/* Choc : perd un bouclier, ou la partie */
static void hit(rk_game_t *g)
{
    if (g->state != RK_PLAY || g->inv)
        return;
    if (g->shield == 0)
    {
        g->state = RK_DEAD;
        g->state_t = 0;
        g->events |= RK_EV_DEAD;
        explode(g, g->x, RK_SHIP_Y, 44, 3.2f);
        return;
    }
    g->shield--;
    g->inv = INV_STEPS;
    g->slow = 0.45f;
    g->events |= RK_EV_HIT;
    explode(g, g->x, RK_SHIP_Y - 6, 16, 2.2f);
}

/* Garde la fusée dans la route (invincible ou démo) */
static void keep_inside(rk_game_t *g)
{
    const int m = 11;
    rk_row_t a = rk_road(g, g->d), b = rk_road(g, g->d + 14);
    float lo = (a.l > b.l ? a.l : b.l) + m, hi = (a.r < b.r ? a.r : b.r) - m;
    const rk_row_t *i = b.ir > b.il ? &b : &a;
    if (i->ir > i->il)
    {
        if (g->x < (i->il + i->ir) * 0.5f)
            hi = i->il - m;
        else
            lo = i->ir + m;
    }
    g->x = clampf(g->x, lo, hi);
}

static bool round_obst(const rk_obst_t *o)
{
    return o->kind == RK_ROCKS || o->kind == RK_DRIFT || o->kind == RK_PULSE ||
           o->kind == RK_COMET || o->kind == RK_HOLE;
}

/* Comètes en mouvement et attraction des trous noirs */
static void hazards_step(rk_game_t *g, int adv)
{
    for (int i = 0; i < RK_NB_OBST; i++)
    {
        rk_obst_t *o = &g->obst[i];
        if (o->kind == RK_COMET && o->d - g->d < RK_COMET_RANGE)
        {
            /* phase ne sert pas aux comètes : elle garde la fraction de px */
            o->phase += rk_comet_speed(g->easy);
            int n = (int)o->phase;
            o->phase -= (float)n;
            o->d -= n;
        }
        else if (o->kind == RK_HOLE && g->state == RK_PLAY && !g->inv)
        {
            float dx = o->cx - g->x, dy = (float)(o->d - g->d);
            float r = sqrtf(dx * dx + dy * dy);
            if (r > 1.0f && r < RK_HOLE_RANGE)
                g->x += dx / r * (1.0f - r / RK_HOLE_RANGE) * (g->easy ? 0.25f : 0.45f) * (float)adv;
        }
    }
}

static void collisions(rk_game_t *g)
{
    for (int k = 0; k < NB_HULL; k++)
    {
        rk_row_t r = rk_road(g, g->d + hull[k][0]);
        float x0 = g->x - hull[k][1], x1 = g->x + hull[k][1];
        if (x0 <= r.l || x1 >= r.r || (r.ir > r.il && x1 >= r.il && x0 <= r.ir))
        {
            hit(g);
            return;
        }
    }

    for (int i = 0; i < RK_NB_OBST; i++)
    {
        rk_obst_t *o = &g->obst[i];
        int32_t dy = o->d - g->d;
        if (!o->kind || dy > 55 || dy < -55)
            continue;
        float ox = rk_obst_x(o, g->t);
        for (int k = 0; k < NB_HULL; k++)
        {
            float y = (float)(dy - hull[k][0]);
            if (o->kind == RK_SPIN)
            {
                /* distance de la silhouette au segment de l'hélice */
                float a = rk_spin_angle(o, g->t), c = cosf(a), s = sinf(a);
                float px = g->x - ox, py = -y;
                float along = clampf(px * c + py * s, -(float)o->size, (float)o->size);
                px -= along * c;
                py -= along * s;
                float reach = hull[k][1] + 2.0f;
                if (px * px + py * py < reach * reach)
                {
                    hit(g);
                    return;
                }
                continue;
            }
            if (round_obst(o))
            {
                float x = fabsf(ox - g->x) - hull[k][1];
                float r = rk_obst_size(o, g->t) - 1.5f;   /* un peu d'indulgence */
                if (x < 0.0f)
                    x = 0.0f;
                if (x * x + y * y < r * r)
                {
                    if (o->kind != RK_HOLE && o->kind != RK_PULSE)
                    {
                        explode(g, ox, RK_SHIP_Y - dy, 10, 2.0f);
                        o->kind = 0;
                    }
                    hit(g);
                    return;
                }
            }
            else if (fabsf(y) <= BAR_HALF && fabsf(g->x - ox) + hull[k][1] > rk_obst_size(o, g->t))
            {
                hit(g);
                return;
            }
        }
    }
}

static void pickups(rk_game_t *g)
{
    for (int i = 0; i < RK_NB_PICK; i++)
    {
        rk_pick_t *p = &g->pick[i];
        int32_t dy = p->d - g->d;
        float dx = p->x - g->x;
        if (!p->kind || dy > 18 || dy < -14 || dx > 15.0f || dx < -15.0f)
            continue;
        if (p->kind == RK_CRYSTALS)
        {
            /* cristaux enchaînés : chacun vaut un peu plus, jusqu'à x3 */
            if (g->chain < 8)
                g->chain++;
            g->chain_t = CHAIN_STEPS;
            g->crystals++;
            g->score8 += 8u * (CRYSTAL_PTS + (g->chain - 1u) * 5u) * (g->boost ? 2u : 1u);
            g->events |= RK_EV_CRYSTAL;
        }
        else
        {
            if (g->shield < RK_MAX_SHIELD)
                g->shield++;
            else
                g->score8 += 8u * 200u;
            g->events |= RK_EV_SHIELD;
        }
        for (int n = 0; n < 5; n++)
            spark(g, p->x, RK_SHIP_Y - dy, 1.8f, RGB565(120, 255, 230), 24);
        p->kind = 0;
    }
}

void rk_step(rk_game_t *g, float steer, bool boost)
{
    g->t++;
    g->state_t++;
    g->sector_t++;
    g->events = 0;

    if (g->state == RK_DEMO)
    {
        /* démo de l'écran de titre : suit le milieu de la route */
        rk_row_t r = rk_road(g, g->d + 50);
        float aim = r.ir > r.il ? (r.l + r.il) * 0.5f : (r.l + r.r) * 0.5f;
        steer = clampf((aim - g->x) * 0.04f, -1.0f, 1.0f);
        boost = false;
    }
    if (boost && !g->boost && g->state == RK_PLAY)
        g->events |= RK_EV_BOOST;
    g->boost = boost && g->state == RK_PLAY;

    /* Vitesse */
    const rk_sector_t *sec = &rk_sectors[rk_theme(g->sector)];
    float lap = 1.0f + LAP_SPEEDUP * (rk_lap(g) - 1);
    float target = sec->speed / 60.0f * (lap > MAX_SPEEDUP ? MAX_SPEEDUP : lap);
    if (g->easy)
        target *= EASY_SPEED;
    if (g->boost)
        target *= BOOST;
    g->slow += (1.0f - g->slow) * 0.03f;
    target *= g->slow;
    if (g->state == RK_DEAD)
        target = 0.0f;
    g->speed += (target - g->speed) * (g->state == RK_DEAD ? 0.05f : 0.10f);

    /* Avance ; la route se construit devant */
    int32_t before = g->d;
    g->dist += g->speed;
    int adv = (int)g->dist;
    g->dist -= adv;
    g->d += adv;
    while (g->gen_d < g->d + RK_AHEAD)
        gen_row(g);

    if (g->state != RK_DEAD)
    {
        g->vx += (clampf(steer, -1.0f, 1.0f) * MAX_SLOPE - g->vx) * SLOPE_RATE;
        g->x += g->vx * g->speed;
        if (g->state == RK_DEMO || g->inv)
            keep_inside(g);
    }

    hazards_step(g, adv);

    /* Traînée bleue derrière la fusée, comme dans le jeu d'origine */
    for (int32_t k = before / RK_ROW + 1; k <= g->d / RK_ROW; k++)
    {
        g->trail_x[k % RK_NB_TRAIL] = (int16_t)(g->x + 0.5f);
        g->trail_boost[k % RK_NB_TRAIL] = g->boost;
    }

    if (g->state == RK_PLAY)
    {
        g->score8 += (uint32_t)adv * (g->boost ? 2u : 1u);
        if (g->chain_t && --g->chain_t == 0)
            g->chain = 0;
        pickups(g);
        collisions(g);
        if (g->inv)
            g->inv--;
    }

    int sector = rk_road(g, g->d).sector;
    if (sector != g->sector)
    {
        g->sector = sector;
        g->sector_t = 0;
        g->events |= RK_EV_SECTOR;
    }

    /* Ménage derrière la fusée */
    for (int i = 0; i < RK_NB_OBST; i++)
        if (g->obst[i].kind && g->obst[i].d < g->d - 90)
            g->obst[i].kind = 0;
    for (int i = 0; i < RK_NB_PICK; i++)
        if (g->pick[i].kind && g->pick[i].d < g->d - 80)
            g->pick[i].kind = 0;
    for (int i = 0; i < RK_NB_PART; i++)
    {
        rk_part_t *p = &g->part[i];
        if (!p->life)
            continue;
        p->life--;
        p->x += p->vx;
        p->y += p->vy + g->speed * 0.6f;
        p->vx *= 0.96f;
        p->vy *= 0.96f;
    }
}
