/* Turbo Kart : simulation de la course (physique, pilotes automatiques, tours,
 * classement, particules). Aucun accès au matériel : tout passe par race_t et
 * kinput_t, à pas fixe de 1/60 s. */
#pragma GCC optimize("O2")

#include <math.h>
#include <string.h>
#include "kart_game.h"

#define PI     3.14159265f
#define TWO_PI 6.28318530f

const kdriver_t kart_drivers[KART_NB_DRIVERS] = {
    {"FLAMME",   4, 3, 3},
    {"OCEAN",    3, 3, 4},
    {"PISTACHE", 3, 4, 3},
    {"CITRON",   2, 5, 4},
    {"MYRTILLE", 5, 2, 3},
    {"PRALINE",  3, 4, 4},
};

/* ---- Outils ------------------------------------------------------------------ */

static float clampf(float v, float a, float b) { return v < a ? a : (v > b ? b : v); }

static float wrap_angle(float a)
{
    while (a > PI) a -= TWO_PI;
    while (a < -PI) a += TWO_PI;
    return a;
}

static uint32_t rnd(race_t *r)
{
    r->rng ^= r->rng << 13;
    r->rng ^= r->rng >> 17;
    r->rng ^= r->rng << 5;
    return r->rng;
}

static float frnd(race_t *r) { return (rnd(r) & 0xFFFF) / 65535.0f; }

float kr_race_time(uint32_t steps) { return steps / (float)KART_HZ; }

int kr_coll(const ktrack_t *t, float x, float y)
{
    int cx = (int)x >> KT_COLL_SHIFT, cy = (int)y >> KT_COLL_SHIFT;
    if (x < 0 || y < 0 || cx >= KT_COLL_N || cy >= KT_COLL_N)
        return KC_WALL;
    int i = cy * KT_COLL_N + cx;
    return (t->coll[i >> 2] >> ((i & 3) * 2)) & 3;
}

uint8_t kr_ground(const ktrack_t *t, float x, float y)
{
    int u = (int)x, v = (int)y;
    if (u < 0 || v < 0 || u >= KT_SIZE || v >= KT_SIZE)
        return t->outside;
    uint16_t tile = t->map0[(v >> 3) * KT_MAP0_N + (u >> 3)];
    return t->tiles0[tile * 64 + (v & 7) * 8 + (u & 7)];
}

static void center_pos(const race_t *r, int i, float *x, float *y)
{
    const kcenter_t *c = &r->trk->center[((i % r->n) + r->n) % r->n];
    *x = c->x / 16.0f;
    *y = c->y / 16.0f;
}

/* Direction de la piste au point i */
static float center_angle(const race_t *r, int i)
{
    float x0, y0, x1, y1;
    center_pos(r, i - 1, &x0, &y0);
    center_pos(r, i + 1, &x1, &y1);
    return atan2f(y1 - y0, x1 - x0);
}

/* Le kart touche-t-il un mur ? (centre et quatre points à 4 texels) */
static int hits_wall(const ktrack_t *t, float x, float y)
{
    return kr_coll(t, x, y) == KC_WALL || kr_coll(t, x + 4, y) == KC_WALL || kr_coll(t, x - 4, y) == KC_WALL ||
           kr_coll(t, x, y + 4) == KC_WALL || kr_coll(t, x, y - 4) == KC_WALL;
}

/* ---- Particules --------------------------------------------------------------- */

static void spawn(race_t *r, float x, float y, float z, float vx, float vy, float vz, float life, uint16_t color, int size)
{
    kpart_t *p = &r->parts[r->part_next];
    r->part_next = (r->part_next + 1) % KART_NB_PARTS;
    p->x = x; p->y = y; p->z = z;
    p->vx = vx; p->vy = vy; p->vz = vz;
    p->life = p->life0 = life;
    p->color = color;
    p->size = (uint8_t)size;
}

static void update_parts(race_t *r)
{
    for (int i = 0; i < KART_NB_PARTS; i++)
    {
        kpart_t *p = &r->parts[i];
        if (p->life <= 0)
            continue;
        p->life -= KART_DT;
        p->x += p->vx * KART_DT;
        p->y += p->vy * KART_DT;
        p->z += p->vz * KART_DT;
        p->vz -= 60 * KART_DT;
        if (p->z < 0) { p->z = 0; p->vz = -p->vz * 0.3f; }
        p->vx *= 0.96f;
        p->vy *= 0.96f;
    }
}

/* Particules d'un kart : étincelles de dérapage, poussière, flammes du turbo */
static void kart_effects(race_t *r, kart_t *k)
{
    float c = cosf(k->heading), s = sinf(k->heading);
    float speed = sqrtf(k->vx * k->vx + k->vy * k->vy);
    /* seulement près de la caméra : le reste ne se verrait pas */
    float dx = k->x - r->cam_x, dy = k->y - r->cam_y;
    if (dx * dx + dy * dy > 260 * 260)
        return;

    /* les particules gardent l'essentiel de la vitesse du kart, sinon elles
     * restent sur place et s'étalent devant la caméra */
    if (k->drift_dir && k->drift_charge > 0.25f)
    {
        static const uint16_t cols[3] = {0xFFFF, 0x5DDF, 0xFD20};   /* blanc, bleu, orange */
        uint16_t col = cols[k->drift_level];
        int side = (r->state_steps & 1) ? 1 : -1;
        float wx = k->x - c * 6 - s * 5 * side, wy = k->y - s * 6 + c * 5 * side;
        spawn(r, wx, wy, 1.0f, k->vx * 0.85f - c * 25 + (frnd(r) - 0.5f) * 50 - s * side * 30,
              k->vy * 0.85f - s * 25 + (frnd(r) - 0.5f) * 50 + c * side * 30, 25 + frnd(r) * 25, 0.18f, col,
              k->drift_level ? 4 : 3);
    }
    if (k->surface == KC_SLOW && speed > 40 && (r->state_steps % 3) == 0)
    {
        /* poussière de la couleur du sol (matériau sous le kart, nuance claire) */
        uint8_t idx = kr_ground(r->trk, k->x, k->y);
        uint16_t col = r->trk->ground_pal[(idx & 0xF0) | 12];
        spawn(r, k->x - c * 7 + (frnd(r) - 0.5f) * 8, k->y - s * 7 + (frnd(r) - 0.5f) * 8, 1,
              k->vx * 0.6f, k->vy * 0.6f, 14, 0.45f, col, 5);
    }
    if (k->boost > 0)
    {
        uint16_t col = (r->state_steps & 2) ? 0xFFE0 : 0xFC00;
        spawn(r, k->x - c * 8.5f, k->y - s * 8.5f, 3.5f + k->z, k->vx - c * 25, k->vy - s * 25, 4, 0.1f, col, 3);
    }
}

/* ---- Progression ---------------------------------------------------------------- */

static void update_progress(race_t *r, kart_t *k)
{
    int n = r->n, best = k->cp;
    float bd = 1e30f;
    for (int d = -4; d <= 10; d++)
    {
        float x, y;
        center_pos(r, k->cp + d, &x, &y);
        float dd = (x - k->x) * (x - k->x) + (y - k->y) * (y - k->y);
        if (dd < bd) { bd = dd; best = ((k->cp + d) % n + n) % n; }
    }
    if (bd > 120 * 120)   /* perdu (ne devrait pas arriver) : recherche complète */
        for (int i = 0; i < n; i++)
        {
            float x, y;
            center_pos(r, i, &x, &y);
            float dd = (x - k->x) * (x - k->x) + (y - k->y) * (y - k->y);
            if (dd < bd) { bd = dd; best = i; }
        }

    int old = k->cp;
    if (old > n * 3 / 4 && best < n / 4)
    {
        k->lap++;
        if (k->lap >= 1)
        {
            uint32_t lt = r->race_steps - k->lap_start;
            if (!k->best_lap || lt < k->best_lap) k->best_lap = lt;
        }
        k->lap_start = r->race_steps;
        if (k->lap >= KART_LAPS && !k->finish_steps)
        {
            k->finish_steps = r->race_steps ? r->race_steps : 1;
            r->nb_finished++;
            if (k->human) r->events |= EV_FINISH;
        }
        else if (k->human && k->lap == KART_LAPS - 1)
            r->events |= EV_FINAL_LAP;
        else if (k->human && k->lap >= 1)
            r->events |= EV_LAP;
    }
    else if (old < n / 4 && best > n * 3 / 4)
        k->lap--;
    k->cp = (int16_t)best;

    /* fraction vers le point suivant */
    float x0, y0, x1, y1;
    center_pos(r, best, &x0, &y0);
    center_pos(r, best + 1, &x1, &y1);
    float sx = x1 - x0, sy = y1 - y0;
    float f = ((k->x - x0) * sx + (k->y - y0) * sy) / (sx * sx + sy * sy);
    k->progress = k->lap * n + best + clampf(f, -0.5f, 0.99f);
}

static void update_ranks(race_t *r)
{
    for (int i = 0; i < KART_NB_DRIVERS; i++)
    {
        kart_t *a = &r->k[i];
        int rank = 1;
        for (int j = 0; j < KART_NB_DRIVERS; j++)
        {
            if (j == i) continue;
            kart_t *b = &r->k[j];
            int ahead;
            if (a->finish_steps && b->finish_steps) ahead = b->finish_steps < a->finish_steps || (b->finish_steps == a->finish_steps && j < i);
            else if (b->finish_steps) ahead = 1;
            else if (a->finish_steps) ahead = 0;
            else ahead = b->progress > a->progress || (b->progress == a->progress && j < i);
            rank += ahead;
        }
        a->rank = (uint8_t)rank;
    }
}

/* ---- Pilote automatique --------------------------------------------------------- */

static void ai_input(race_t *r, kart_t *k, kinput_t *in)
{
    const kdriver_t *d = &kart_drivers[k->driver];
    float c = cosf(k->heading), s = sinf(k->heading);
    float vf = k->vx * c + k->vy * s;
    int look = 3 + (int)(fabsf(vf) / 45);
    int ti = k->cp + look;

    float tx, ty, nx0, ny0, nx1, ny1;
    center_pos(r, ti, &tx, &ty);
    center_pos(r, ti - 1, &nx0, &ny0);
    center_pos(r, ti + 1, &nx1, &ny1);
    float ta = atan2f(ny1 - ny0, nx1 - nx0);
    const kcenter_t *cc = &r->trk->center[ti % r->n];
    /* chacun sa trajectoire, qui ondule doucement */
    float lane = (0.45f * sinf(r->time * 0.37f + k->ai_phase) + 0.15f * sinf(r->time * 1.1f + k->ai_phase * 3)) * cc->hw;
    tx += -sinf(ta) * lane;
    ty += cosf(ta) * lane;

    float diff = wrap_angle(atan2f(ty - k->y, tx - k->x) - k->heading);
    in->steer = clampf(diff * 2.4f, -1, 1);

    /* vitesse de passage selon le virage à venir */
    float a0 = center_angle(r, k->cp + 2), a1 = center_angle(r, k->cp + 11);
    float sharp = fabsf(wrap_angle(a1 - a0));
    float vmax = (150 + 8 * d->speed) * k->ai_mul;
    float vt = vmax * (1 - clampf(sharp * 0.32f, 0, 0.42f));
    in->accel = vf < vt;
    in->brake = vf > vt + 30;
    in->drift = 0;
}

/* ---- Physique ------------------------------------------------------------------- */

static void release_drift(race_t *r, kart_t *k)
{
    if (k->drift_level >= 1)
    {
        float b = k->drift_level == 2 ? 1.0f : 0.5f;
        if (k->boost < b) k->boost = b;
        if (k->human) r->events |= EV_BOOST;
    }
    k->drift_dir = 0;
    k->drift_level = 0;
    k->drift_charge = 0;
}

static void kart_physics(race_t *r, kart_t *k, const kinput_t *in)
{
    const kdriver_t *d = &kart_drivers[k->driver];
    float vmax = 150 + 8 * d->speed;
    float acc = 70 + 14 * d->accel;
    float turn = 1.9f + 0.18f * d->handling;

    k->surface = (uint8_t)kr_coll(r->trk, k->x, k->y);
    if (k->surface == KC_BOOST && k->z <= 0)
    {
        if (k->boost < 0.8f && k->human) r->events |= EV_BOOST;
        if (k->boost < 1.1f) k->boost = 1.1f;
    }

    float smax = vmax * (k->human ? 1.0f : k->ai_mul);
    if (k->surface == KC_SLOW && k->boost <= 0 && k->z <= 0)
        smax *= r->easy ? 0.85f : 0.5f;
    if (k->boost > 0)
    {
        smax = vmax * 1.32f;
        k->boost -= KART_DT;
    }

    float c = cosf(k->heading), s = sinf(k->heading);
    float vf = k->vx * c + k->vy * s;
    float vr = -k->vx * s + k->vy * c;

    /* accélération */
    if (k->boost > 0)
        vf += 240 * KART_DT;
    if (in->accel && vf < smax)
    {
        float t = clampf(vf / smax, 0, 1);
        vf += acc * (1.1f - t * t) * KART_DT;
    }
    else if (in->brake)
        vf -= (vf > 0 ? 230 : 70) * KART_DT;
    else
        vf -= (vf > 0 ? 1 : -1) * fminf(fabsf(vf), 40 * KART_DT);
    if (vf > smax)
        vf -= (vf - smax) * 2.5f * KART_DT;
    if (vf < -45)
        vf = -45;

    /* saut (B) et dérapage */
    int drift_edge = in->drift && !k->drift_held;
    k->drift_held = in->drift;
    if (drift_edge && k->z <= 0)
    {
        k->vz = 55;
        if (k->human) r->events |= EV_HOP;
        if (fabsf(in->steer) > 0.25f && vf > 60)
            k->drift_dir = in->steer > 0 ? 1 : -1;
    }
    if (k->drift_dir && (!in->drift || vf < 45))
        release_drift(r, k);

    float yaw;
    if (k->drift_dir)
    {
        float m = in->steer * k->drift_dir;   /* -1 large .. 1 serré */
        yaw = k->drift_dir * turn * (0.72f + 0.42f * m);
        k->drift_charge += KART_DT * (m > 0.3f ? 1.4f : 1.0f);
        int lvl = k->drift_charge > 1.9f ? 2 : (k->drift_charge > 0.9f ? 1 : 0);
        if (lvl != k->drift_level && k->human) r->events |= EV_DRIFT_LVL;
        k->drift_level = (uint8_t)lvl;
    }
    else
    {
        float sf = clampf(fabsf(vf) / 50, 0, 1);
        yaw = in->steer * turn * sf * (1 - 0.18f * clampf(vf / vmax, 0, 1));
        if (vf < 0) yaw = -yaw;
        if (k->z > 0) yaw *= 1.15f;   /* on peut se réorienter en l'air */
    }
    k->heading = wrap_angle(k->heading + yaw * KART_DT);
    k->steer_vis += (in->steer - k->steer_vis) * 0.25f;

    /* adhérence latérale : faible en dérapage, l'arrière glisse */
    float grip = k->drift_dir ? 2.6f : (k->surface == KC_SLOW ? 7.0f : 11.0f);
    vr *= expf(-grip * KART_DT);

    c = cosf(k->heading);
    s = sinf(k->heading);
    k->vx = c * vf - s * vr;
    k->vy = s * vf + c * vr;

    /* saut */
    if (k->z > 0 || k->vz > 0)
    {
        k->z += k->vz * KART_DT;
        k->vz -= 420 * KART_DT;
        if (k->z <= 0) { k->z = 0; k->vz = 0; }
    }

    /* déplacement et murs : on glisse le long du mur, on rebondit de face */
    float nx = k->x + k->vx * KART_DT, ny = k->y + k->vy * KART_DT;
    if (hits_wall(r->trk, nx, ny))
    {
        float sp = sqrtf(k->vx * k->vx + k->vy * k->vy);
        if (!hits_wall(r->trk, nx, k->y)) { ny = k->y; k->vy = -k->vy * 0.3f; k->vx *= 0.8f; }
        else if (!hits_wall(r->trk, k->x, ny)) { nx = k->x; k->vx = -k->vx * 0.3f; k->vy *= 0.8f; }
        else { nx = k->x; ny = k->y; k->vx *= -0.35f; k->vy *= -0.35f; }
        if (sp > 50)
        {
            k->bump = 0.25f;
            if (k->drift_dir) { k->drift_dir = 0; k->drift_level = 0; k->drift_charge = 0; }
            if (k->human) r->events |= EV_BUMP;
            for (int i = 0; i < 5; i++)
                spawn(r, nx + c * 6, ny + s * 6, 3, (frnd(r) - 0.5f) * 80, (frnd(r) - 0.5f) * 80, 30 + frnd(r) * 30, 0.3f, 0xFFE0, 2);
        }
    }
    k->x = nx;
    k->y = ny;
    if (k->bump > 0) k->bump -= KART_DT;
}

/* Chocs entre karts : on les sépare et ils échangent leur vitesse le long du choc */
static void kart_collisions(race_t *r)
{
    for (int i = 0; i < KART_NB_DRIVERS; i++)
        for (int j = i + 1; j < KART_NB_DRIVERS; j++)
        {
            kart_t *a = &r->k[i], *b = &r->k[j];
            float dx = b->x - a->x, dy = b->y - a->y, d2 = dx * dx + dy * dy;
            const float R = 10;
            if (d2 >= R * R || d2 < 0.01f)
                continue;
            float d = sqrtf(d2), nx = dx / d, ny = dy / d, push = (R - d) * 0.5f;
            if (!hits_wall(r->trk, a->x - nx * push, a->y - ny * push)) { a->x -= nx * push; a->y -= ny * push; }
            if (!hits_wall(r->trk, b->x + nx * push, b->y + ny * push)) { b->x += nx * push; b->y += ny * push; }
            float va = a->vx * nx + a->vy * ny, vb = b->vx * nx + b->vy * ny;
            if (va - vb > 0)
            {
                float m = (va + vb) * 0.5f, e = (va - vb) * 0.5f * 0.6f;
                float na = m - e, nb = m + e;
                a->vx += (na - va) * nx; a->vy += (na - va) * ny;
                b->vx += (nb - vb) * nx; b->vy += (nb - vb) * ny;
                if ((a->human || b->human) && va - vb > 30) r->events |= EV_BUMP;
            }
        }
}

/* ---- Course ----------------------------------------------------------------------- */

void kr_init(race_t *r, int track, int player_driver, int easy)
{
    memset(r, 0, sizeof *r);
    r->track_id = track;
    r->trk = &kart_tracks[track];
    r->n = r->trk->nb_center;
    r->easy = easy;
    r->rng = 0x9E3779B9u ^ (uint32_t)(track * 7919 + player_driver * 104729);
    r->player = player_driver >= 0 ? 3 : -1;   /* le joueur part 4e */
    r->state = player_driver >= 0 ? RS_INTRO : RS_RACE;
    r->focus = r->player >= 0 ? r->player : 0;

    /* grille : deux colonnes décalées derrière la ligne */
    int order[KART_NB_DRIVERS], used = 0;
    for (int d = 0; d < KART_NB_DRIVERS; d++)
        if (d != player_driver) order[used++] = d;
    if (player_driver >= 0)
    {
        for (int i = KART_NB_DRIVERS - 1; i > r->player; i--) order[i] = order[i - 1];
        order[r->player] = player_driver;
    }

    for (int i = 0; i < KART_NB_DRIVERS; i++)
    {
        kart_t *k = &r->k[i];
        float s = (r->n * KT_CENTER_STEP - 26 - i * 24) / (float)KT_CENTER_STEP;
        int i0 = (int)s;
        float f = s - i0, x0, y0, x1, y1;
        center_pos(r, i0, &x0, &y0);
        center_pos(r, i0 + 1, &x1, &y1);
        float a = atan2f(y1 - y0, x1 - x0), lat = (i & 1) ? 13 : -13;
        k->x = x0 + (x1 - x0) * f - sinf(a) * lat;
        k->y = y0 + (y1 - y0) * f + cosf(a) * lat;
        k->heading = a;
        k->driver = (uint8_t)order[i];
        k->human = i == r->player;
        k->cp = (int16_t)i0;
        k->lap = -1;
        k->ai_skill = 0.86f + 0.025f * ((i * 5 + track * 3) % 6);
        k->ai_phase = i * 1.7f;
        k->ai_mul = k->ai_skill;
        update_progress(r, k);
    }
    update_ranks(r);

    kart_t *f = &r->k[r->focus];
    r->cam_a = f->heading;
    r->cam_x = f->x - cosf(r->cam_a) * CAM_DIST;
    r->cam_y = f->y - sinf(r->cam_a) * CAM_DIST;
    r->cam_focal = CAM_FOCAL;
}

static void show_msg(race_t *r, const char *m, uint16_t col, float t)
{
    strncpy(r->msg, m, sizeof r->msg - 1);
    r->msg[sizeof r->msg - 1] = 0;
    r->msg_col = col;
    r->msg_t = t;
}

void kr_step(race_t *r, const kinput_t *in)
{
    r->events = 0;
    r->time += KART_DT;
    r->state_steps++;
    if (r->msg_t > 0) r->msg_t -= KART_DT;

    int moving = r->state == RS_RACE || r->state == RS_FINISH;
    if (r->state == RS_INTRO && r->state_steps >= 2 * KART_HZ)
    {
        r->state = RS_COUNTDOWN;
        r->state_steps = 0;
    }
    else if (r->state == RS_COUNTDOWN)
    {
        uint32_t t = r->state_steps;
        if (t == 1 || t == KART_HZ + 1 || t == 2 * KART_HZ + 1)
            r->events |= EV_BEEP;
        if (t >= 3 * KART_HZ)
        {
            r->state = RS_RACE;
            r->state_steps = 0;
            r->events |= EV_GO;
            show_msg(r, "PARTEZ !", 0x07E0, 1.0f);
        }
    }

    /* l'élastique : les autres ralentissent devant le joueur, accélèrent derrière */
    float pprog = r->player >= 0 ? r->k[r->player].progress : 0;
    for (int i = 0; i < KART_NB_DRIVERS; i++)
    {
        kart_t *k = &r->k[i];
        kinput_t ai = {0};
        const kinput_t *use = in;
        if (!k->human || r->state == RS_FINISH || !moving)
        {
            float m = k->ai_skill;
            if (r->player >= 0 && r->state == RS_RACE)
            {
                float gap = pprog - k->progress;   /* > 0 : le joueur est devant */
                m *= clampf(1 + gap * 0.004f, 0.88f, 1.12f);
            }
            if (r->easy) m *= 0.84f;
            k->ai_mul += (m - k->ai_mul) * 0.02f;
            ai_input(r, k, &ai);
            use = &ai;
        }
        if (!moving)
        {
            kinput_t none = {0};
            kart_physics(r, k, &none);
            k->vx = k->vy = 0;
            continue;
        }
        kart_physics(r, k, use);
        kart_effects(r, k);
        update_progress(r, k);
    }
    kart_collisions(r);
    update_ranks(r);
    update_parts(r);
    if (moving)
        r->race_steps++;

    if (r->player >= 0)
    {
        kart_t *p = &r->k[r->player];
        if (r->events & EV_LAP) show_msg(r, p->lap == 1 ? "TOUR 2" : "TOUR 3", 0xFFFF, 1.5f);
        if (r->events & EV_FINAL_LAP) show_msg(r, "DERNIER TOUR !", 0xFE60, 2.0f);
        if (r->events & EV_FINISH)
        {
            r->state = RS_FINISH;
            r->state_steps = 0;
            show_msg(r, "ARRIVEE !", 0xFFE0, 3.0f);
        }

        /* à l'envers depuis plus d'une seconde ? */
        float a = center_angle(r, p->cp);
        float sp = sqrtf(p->vx * p->vx + p->vy * p->vy);
        if (r->state == RS_RACE && cosf(wrap_angle(p->heading - a)) < -0.3f && sp > 15)
        {
            r->wrong_t += KART_DT;
            if (r->wrong_t > 1.0f && r->wrong_t - KART_DT <= 1.0f) r->events |= EV_WRONG_WAY;
        }
        else
            r->wrong_t = 0;
    }

    /* caméra : suit la direction du mouvement (le kart pivote à l'écran quand il dérape) */
    kart_t *f = &r->k[r->focus];
    float sp = sqrtf(f->vx * f->vx + f->vy * f->vy);
    float aim = f->heading;
    if (sp > 25)
        aim += wrap_angle(atan2f(f->vy, f->vx) - f->heading) * 0.6f;
    if (r->state == RS_INTRO)
    {
        /* survol d'introduction : la caméra tourne autour du kart jusqu'à son dos */
        float t = r->state_steps / (2.0f * KART_HZ);
        float e = 1 - (1 - t) * (1 - t) * (1 - t);
        r->cam_a = f->heading + PI * (1 - e);
    }
    else
        r->cam_a = wrap_angle(r->cam_a + wrap_angle(aim - r->cam_a) * 0.09f);
    float dist = CAM_DIST + (r->state == RS_INTRO ? 40 * (1 - r->state_steps / (2.0f * KART_HZ)) : 0);
    r->cam_x = f->x - cosf(r->cam_a) * dist;
    r->cam_y = f->y - sinf(r->cam_a) * dist;
    float target_f = CAM_FOCAL - (f->boost > 0 ? 26 : 0);
    r->cam_focal += (target_f - r->cam_focal) * 0.08f;
    r->cam_shake = f->bump > 0 ? f->bump * 12 : 0;
}

void kr_camera(const race_t *r, m7_cam_t *cam)
{
    cam->x = r->cam_x;
    cam->y = r->cam_y;
    cam->angle = r->cam_a;
    cam->height = CAM_HEIGHT;
    cam->focal = (float)(int)(r->cam_focal + 0.5f);   /* entier : table du ciel stable */
    int shake = r->cam_shake > 0 ? (int)(sinf(r->time * 90) * r->cam_shake) : 0;
    cam->horizon = CAM_HORIZON + shake;
}
