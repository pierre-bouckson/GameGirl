/* Règles du casse-brique, sans accès matériel : voir bq_game.h */

#include <math.h>
#include <string.h>
#include "bq_game.h"

#define SEC            60       /* pas par seconde */
#define PAD_SPEED      5.0f     /* px par pas, stick à fond */
#define PAD_W          44.0f
#define PAD_W_EASY     60.0f
#define MAX_ANGLE      1.05f    /* 60° au bord de la raquette */
#define MIN_DY         0.25f    /* jamais presque à l'horizontale */
#define SUBSTEP        2.0f     /* px au plus entre deux tests de collision */
#define READY_STEPS    40       /* le nom du niveau reste au moins ce temps */
#define LOST_STEPS     50
#define CLEAR_STEPS    100
#define DROP_SPEED     1.3f
#define SHOT_SPEED     5.0f
#define BOMB_SPEED     2.0f
#define FUSE_STEPS     6

static float clampf(float v, float lo, float hi)
{
    return v < lo ? lo : (v > hi ? hi : v);
}

static uint32_t rnd(bq_game_t *g, uint32_t n)
{
    g->rng ^= g->rng << 13;
    g->rng ^= g->rng >> 17;
    g->rng ^= g->rng << 5;
    return g->rng % n;
}

float bq_ball_r(const bq_game_t *g)
{
    return g->easy ? 5.0f : 3.5f;
}

float bq_brick_x(const bq_game_t *g, int r, int c)
{
    float x = c * BQ_BW + g->slide[r];
    return x >= BQ_W ? x - BQ_W : x;
}

/* Brique qu'il faut casser pour finir le niveau */
static bool breakable(char k)
{
    return k != '.' && k != '#' && k != 'P';
}

static void pop(bq_game_t *g, char kind, float x, float y)
{
    int best = 0;
    for (int i = 0; i < BQ_POPS; i++)
        if (g->pops[i].t < g->pops[best].t)
            best = i;
    g->pops[best] = (bq_pop_t){12, kind, (int16_t)x, (int16_t)y};
}

/* ---- Début de niveau et de vie --------------------------------------------- */

static void set_state(bq_game_t *g, bq_state_t s)
{
    g->state = s;
    g->state_t = 0;
}

static float base_speed(const bq_game_t *g)
{
    int lap = g->level / bq_nb_levels, n = g->level % bq_nb_levels;
    float v = g->easy ? 2.15f + 0.015f * n : 2.5f + 0.035f * n;
    return v * (1.0f + 0.12f * (lap > 4 ? 4 : lap));
}

/* Balle posée sur la raquette ; les bonus en cours sont perdus */
static void new_ball(bq_game_t *g)
{
    memset(g->balls, 0, sizeof g->balls);
    memset(g->drops, 0, sizeof g->drops);
    memset(g->shots, 0, sizeof g->shots);
    memset(g->bombs, 0, sizeof g->bombs);
    memset(g->timer, 0, sizeof g->timer);
    g->balls[0].on = g->balls[0].stuck = true;
    g->balls[0].off = 6.0f;
    g->balls[0].x = g->pad_x + 6.0f;
    g->balls[0].y = BQ_PAD_Y - bq_ball_r(g);
    g->speed = base_speed(g);
    g->stun = 0;
    g->combo = 0;
    g->quiet = 0;
    g->last_bonus_t = 0;
    if (g->easy)
        g->shield = true;   /* une balle rattrapée par vie */
}

static void load_level(bq_game_t *g)
{
    g->def = &bq_levels[g->level % bq_nb_levels];
    g->left = 0;
    g->grid_y = BQ_GRID_Y;
    memset(g->fuse, 0, sizeof g->fuse);
    memset(g->pops, 0, sizeof g->pops);
    for (int r = 0; r < BQ_ROWS; r++)
    {
        g->slide[r] = 0;
        for (int c = 0; c < BQ_COLS; c++)
        {
            char k = g->def->rows[r] ? g->def->rows[r][c] : '.';
            g->grid[r][c] = k;
            g->left += breakable(k);
        }
    }

    g->boss_t = g->boss_flash = 0;
    g->boss_max = g->def->boss ? (g->easy ? 4 + 2 * g->def->boss : 8 + 4 * g->def->boss) : 0;
    g->boss_hp = g->boss_max;
    g->boss_x = (BQ_W - BQ_BOSS_W) / 2;
    g->boss_y = BQ_TOP + 16;

    g->shield = false;
    new_ball(g);
    set_state(g, BQ_READY);
}

void bq_start(bq_game_t *g, int level, bool easy, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    g->easy = easy;
    g->rng = seed ? seed : 1;
    g->level = level;
    g->lives = easy ? 5 : 3;
    g->pad_x = BQ_W / 2;
    g->pad_w = easy ? PAD_W_EASY : PAD_W;
    load_level(g);
}

/* ---- Bonus ----------------------------------------------------------------- */

static void drop_bonus(bq_game_t *g, float x, float y)
{
    /* Tirage : les bonus forts sont plus rares */
    static const uint8_t bag[] = {
        BQ_BONUS_WIDE, BQ_BONUS_WIDE, BQ_BONUS_WIDE, BQ_BONUS_MULTI, BQ_BONUS_MULTI, BQ_BONUS_MULTI,
        BQ_BONUS_LASER, BQ_BONUS_LASER, BQ_BONUS_FIRE, BQ_BONUS_FIRE, BQ_BONUS_GLUE, BQ_BONUS_GLUE,
        BQ_BONUS_SLOW, BQ_BONUS_SLOW, BQ_BONUS_SHIELD, BQ_BONUS_SHIELD, BQ_BONUS_LIFE,
        BQ_BONUS_SMALL, BQ_BONUS_SMALL, BQ_BONUS_SMALL};
    int kind = bag[rnd(g, sizeof bag)];
    if (g->easy && kind == BQ_BONUS_SMALL)
        kind = BQ_BONUS_WIDE;   /* pas de piège */

    for (int i = 0; i < BQ_DROPS; i++)
        if (!g->drops[i].on)
        {
            g->drops[i] = (bq_drop_t){true, (uint8_t)kind, clampf(x, 12, BQ_W - 12), y};
            return;
        }
}

static void split_balls(bq_game_t *g)
{
    bq_ball_t old[BQ_BALLS];
    memcpy(old, g->balls, sizeof old);
    for (int i = 0; i < BQ_BALLS; i++)
    {
        if (!old[i].on)
            continue;
        for (int s = -1; s <= 1; s += 2)
            for (int j = 0; j < BQ_BALLS; j++)
                if (!g->balls[j].on)
                {
                    bq_ball_t b = old[i];
                    if (b.stuck)
                    {
                        b.dx = 0;
                        b.dy = -1;
                    }
                    b.stuck = false;
                    float ca = cosf(0.45f), sa = s * sinf(0.45f), dx = b.dx;
                    b.dx = dx * ca - b.dy * sa;
                    b.dy = dx * sa + b.dy * ca;
                    g->balls[j] = b;
                    break;
                }
    }
}

static void take_bonus(bq_game_t *g, int kind)
{
    g->last_bonus = kind;
    g->last_bonus_t = 75;
    g->score += 50;
    g->events |= kind == BQ_BONUS_SMALL ? BQ_EV_TRAP : BQ_EV_BONUS;
    switch (kind)
    {
        case BQ_BONUS_WIDE:   g->timer[kind] = 20 * SEC; g->timer[BQ_BONUS_SMALL] = 0; break;
        case BQ_BONUS_SMALL:  g->timer[kind] = 10 * SEC; g->timer[BQ_BONUS_WIDE] = 0;  break;
        /* A ne peut servir qu'à une chose à la fois */
        case BQ_BONUS_LASER:  g->timer[kind] = 12 * SEC; g->timer[BQ_BONUS_GLUE] = 0;  break;
        case BQ_BONUS_GLUE:   g->timer[kind] = 15 * SEC; g->timer[BQ_BONUS_LASER] = 0; break;
        case BQ_BONUS_FIRE:   g->timer[kind] = 7 * SEC;  break;
        case BQ_BONUS_SLOW:   g->timer[kind] = 12 * SEC; break;
        case BQ_BONUS_SHIELD: g->shield = true;          break;
        case BQ_BONUS_MULTI:  split_balls(g);            break;
        case BQ_BONUS_LIFE:
            if (g->lives < BQ_LIVES_MAX)
                g->lives++;
            break;
    }
}

/* ---- Briques ---------------------------------------------------------------- */

static void destroy(bq_game_t *g, int r, int c)
{
    char k = g->grid[r][c];
    float x = bq_brick_x(g, r, c), y = g->grid_y + r * BQ_BH;

    g->grid[r][c] = '.';
    g->fuse[r][c] = 0;
    pop(g, k, x, y);
    if (!breakable(k))
        return;   /* métal soufflé par une explosion */

    g->left--;
    g->quiet = 0;
    if (g->combo < 10)
        g->combo++;
    g->score += 10 * g->combo;
    g->events |= BQ_EV_BRICK;
    if (k == '?' || rnd(g, 9) == 0)
    {
        float cx = x + BQ_BW / 2;
        drop_bonus(g, cx >= BQ_W ? cx - BQ_W : cx, y);
    }
}

/* Un coup de balle ou de laser. Vrai si la brique est détruite. */
static bool hit_brick(bq_game_t *g, int r, int c, bool strong)
{
    char k = g->grid[r][c];
    switch (k)
    {
        case '#':
            g->events |= BQ_EV_HARD;
            return false;
        case '*':
            if (!g->fuse[r][c])
                g->fuse[r][c] = 1;   /* explose à la fin du pas */
            return true;
        case '3':
        case '2':
        case 'i':
            if (!strong)
            {
                g->grid[r][c] = k == '3' ? '2' : (k == '2' ? 'w' : 'c');
                g->quiet = 0;
                g->events |= BQ_EV_HARD;
                return false;
            }
            break;
    }
    destroy(g, r, c);
    return true;
}

static void explode(bq_game_t *g, int r, int c)
{
    float cx = bq_brick_x(g, r, c);
    destroy(g, r, c);
    g->events |= BQ_EV_BOOM;
    for (int rr = r - 1; rr <= r + 1; rr++)
        for (int cc = 0; rr >= 0 && rr < BQ_ROWS && cc < BQ_COLS; cc++)
        {
            char k = g->grid[rr][cc];
            /* voisines à l'écran : les rangées roulantes sont décalées */
            if (k == '.' || k == 'P' || fabsf(bq_brick_x(g, rr, cc) - cx) >= 1.5f * BQ_BW)
                continue;
            if (k == '*')
            {
                if (!g->fuse[rr][cc])
                    g->fuse[rr][cc] = FUSE_STEPS;
            }
            else
                destroy(g, rr, cc);
        }
}

static void step_bricks(bq_game_t *g)
{
    for (int r = 0; r < BQ_ROWS; r++)
        for (int c = 0; c < BQ_COLS; c++)
            if (g->fuse[r][c] && --g->fuse[r][c] == 0)
                explode(g, r, c);

    if (g->def->slide)
    {
        float v = g->easy ? 0.35f : 0.6f;
        for (int r = 0; r < BQ_ROWS && g->def->slide[r]; r++)
        {
            char s = g->def->slide[r];
            if (s == '>')
                g->slide[r] += v;
            else if (s == '<')
                g->slide[r] -= v;
            if (g->slide[r] >= BQ_W) g->slide[r] -= BQ_W;
            if (g->slide[r] < 0)     g->slide[r] += BQ_W;
        }
    }

    /* Coup de pouce quand la balle ne trouve plus rien : une brique au hasard
     * explose toute seule (en ouvrant le métal voisin), ou les 3 dernières */
    if (++g->quiet > (g->easy ? 12 : 20) * SEC && g->left > 0)
    {
        int pick = (int)rnd(g, (uint32_t)g->left);
        for (int r = 0; r < BQ_ROWS; r++)
            for (int c = 0; c < BQ_COLS; c++)
                if (breakable(g->grid[r][c]) && (pick-- == 0 || g->left <= 3) && !g->fuse[r][c])
                    g->fuse[r][c] = FUSE_STEPS;
        g->quiet = 0;
    }
}

/* Bas de la brique à casser la plus basse */
static float lowest_y(const bq_game_t *g)
{
    for (int r = BQ_ROWS - 1; r >= 0; r--)
        for (int c = 0; c < BQ_COLS; c++)
            if (breakable(g->grid[r][c]))
                return g->grid_y + (r + 1) * BQ_BH;
    return 0;
}

/* ---- Balle ------------------------------------------------------------------ */

static bool boss_alive(const bq_game_t *g)
{
    return g->boss_hp > 0;
}

static void hit_boss(bq_game_t *g)
{
    g->boss_hp--;
    g->quiet = 0;
    g->boss_flash = 10;
    g->score += 50;
    g->events |= BQ_EV_BOSS;
    if (g->boss_hp == 0)
    {
        g->score += 1000;
        for (int i = 0; i < 8; i++)
            pop(g, '*', g->boss_x + (i % 3) * 20, g->boss_y + (i / 3) * 13);
    }
}

/* Brique touchée par un disque (assimilé à un carré) qui avance selon l'axe
 * donné : la plus proche parmi celles vers lesquelles il va. Une brique dont
 * il s'éloigne est ignorée, si bien qu'il ne reste jamais coincé dedans
 * (rangées roulantes, mur qui descend). */
static bool find_brick(const bq_game_t *g, float x, float y, float rad, float vx, float vy,
                       int *out_r, int *out_c)
{
    float best = 1e9f;
    int r0 = (int)floorf((y - rad - g->grid_y) / BQ_BH);
    int r1 = (int)floorf((y + rad - g->grid_y) / BQ_BH);
    for (int r = r0 < 0 ? 0 : r0; r <= r1 && r < BQ_ROWS; r++)
        for (int c = 0; c < BQ_COLS; c++)
        {
            if (g->grid[r][c] == '.')
                continue;
            float ex = bq_brick_x(g, r, c) + BQ_BW / 2 - x;
            if (ex > BQ_W / 2)  ex -= BQ_W;   /* brique à cheval sur les deux bords */
            if (ex < -BQ_W / 2) ex += BQ_W;
            float ey = g->grid_y + r * BQ_BH + BQ_BH / 2 - y;
            if (fabsf(ex) >= BQ_BW / 2 + rad || fabsf(ey) >= BQ_BH / 2 + rad)
                continue;
            if (ex * vx + ey * vy <= 0 && g->grid[r][c] != 'P')
                continue;
            float d = ex * ex + ey * ey;
            if (d < best)
            {
                best = d;
                *out_r = r;
                *out_c = c;
            }
        }
    return best < 1e9f;
}

/* Envoie la balle dans l'autre portail */
static void teleport(bq_game_t *g, bq_ball_t *b, int r, int c)
{
    for (int rr = 0; rr < BQ_ROWS; rr++)
        for (int cc = 0; cc < BQ_COLS; cc++)
            if (g->grid[rr][cc] == 'P' && (rr != r || cc != c))
            {
                b->x = bq_brick_x(g, rr, cc) + BQ_BW / 2;
                b->y = g->grid_y + rr * BQ_BH + BQ_BH / 2;
                b->in_portal = true;
                g->events |= BQ_EV_PORTAL;
                return;
            }
}

/* Avance selon un seul axe. Vrai s'il y a eu un rebond. */
static bool move_axis(bq_game_t *g, bq_ball_t *b, float vx, float vy)
{
    float rad = bq_ball_r(g), nx = b->x + vx, ny = b->y + vy;
    int r, c;

    if (find_brick(g, nx, ny, rad, vx, vy, &r, &c))
    {
        if (g->grid[r][c] == 'P')
        {
            if (!b->in_portal)
            {
                teleport(g, b, r, c);
                return false;
            }
        }
        else
        {
            bool fire = g->timer[BQ_BONUS_FIRE] > 0;
            if (!(hit_brick(g, r, c, fire) && fire))
                return true;
        }
    }
    else
        b->in_portal = false;

    if (boss_alive(g))
    {
        float ex = g->boss_x + BQ_BOSS_W / 2 - nx, ey = g->boss_y + BQ_BOSS_H / 2 - ny;
        if (fabsf(ex) < BQ_BOSS_W / 2 + rad && fabsf(ey) < BQ_BOSS_H / 2 + rad && ex * vx + ey * vy > 0)
        {
            hit_boss(g);
            return true;
        }
    }
    b->x = nx;
    b->y = ny;
    return false;
}

/* Remet la direction à la norme 1, sans trajectoire presque horizontale */
static void fix_dir(bq_ball_t *b)
{
    float n = sqrtf(b->dx * b->dx + b->dy * b->dy);
    b->dx /= n;
    b->dy /= n;
    if (fabsf(b->dy) < MIN_DY)
    {
        b->dy = b->dy < 0 ? -MIN_DY : MIN_DY;
        b->dx = (b->dx < 0 ? -1.0f : 1.0f) * sqrtf(1.0f - MIN_DY * MIN_DY);
    }
}

static void pad_bounce(bq_game_t *g, bq_ball_t *b)
{
    float off = clampf((b->x - g->pad_x) / (g->pad_w / 2), -1, 1);
    b->dx = sinf(off * MAX_ANGLE);
    b->dy = -cosf(off * MAX_ANGLE);
    b->idle = 0;
    g->combo = 0;
    g->events |= BQ_EV_PAD;
}

static void step_ball(bq_game_t *g, bq_ball_t *b)
{
    float rad = bq_ball_r(g);

    if (b->stuck)
    {
        b->off = clampf(b->off, -g->pad_w / 2, g->pad_w / 2);
        b->x = clampf(g->pad_x + b->off, rad, BQ_W - rad);
        b->y = BQ_PAD_Y - rad;
        return;
    }

    /* Trop longtemps sans revenir (boucle entre du métal) : on dévie un peu */
    if (++b->idle >= 8 * SEC)
    {
        b->idle = 5 * SEC;
        b->dx += ((int)rnd(g, 101) - 50) / 100.0f;
        fix_dir(b);
    }

    float v = g->speed * (g->timer[BQ_BONUS_SLOW] > 0 ? 0.65f : 1.0f);
    int n = (int)ceilf(v / SUBSTEP);
    v /= n;
    while (n-- > 0)
    {
        if (move_axis(g, b, b->dx * v, 0))
            b->dx = -b->dx;
        if (move_axis(g, b, 0, b->dy * v))
            b->dy = -b->dy;

        if ((b->x < rad && b->dx < 0) || (b->x > BQ_W - rad && b->dx > 0))
        {
            b->x = clampf(b->x, rad, BQ_W - rad);
            b->dx = -b->dx;
            g->events |= BQ_EV_WALL;
        }
        if (b->y < BQ_TOP + rad && b->dy < 0)
        {
            b->y = BQ_TOP + rad;
            b->dy = -b->dy;
            g->events |= BQ_EV_WALL;
        }

        if (b->dy > 0 && b->y + rad >= BQ_PAD_Y && b->y < BQ_PAD_Y + BQ_PAD_H &&
            fabsf(b->x - g->pad_x) < g->pad_w / 2 + rad)
        {
            b->y = BQ_PAD_Y - rad;
            pad_bounce(g, b);
            if (!g->easy)
                g->speed = fminf(g->speed * 1.012f, base_speed(g) * 1.45f);
            if (g->timer[BQ_BONUS_GLUE] > 0)
            {
                b->stuck = true;
                b->off = b->x - g->pad_x;
                return;
            }
        }
        if (g->shield && b->dy > 0 && b->y + rad >= BQ_SHIELD_Y)
        {
            g->shield = false;
            b->y = BQ_SHIELD_Y - rad;
            b->dy = -b->dy;
            g->events |= BQ_EV_WALL;
        }
        if (b->y > BQ_H + rad)
        {
            b->on = false;
            return;
        }
    }
    fix_dir(b);
}

/* ---- Raquette, tirs, capsules, boss ------------------------------------------ */

static void step_pad(bq_game_t *g, float steer)
{
    float w = g->easy ? PAD_W_EASY : PAD_W;
    if (g->timer[BQ_BONUS_WIDE] > 0)
        w *= 1.5f;
    if (g->timer[BQ_BONUS_SMALL] > 0)
        w *= 0.62f;
    g->pad_w += clampf(w - g->pad_w, -1.5f, 1.5f);   /* change de taille en douceur */

    if (g->stun > 0)
        g->stun--;
    else
        g->pad_x += steer * PAD_SPEED;
    g->pad_x = clampf(g->pad_x, g->pad_w / 2, BQ_W - g->pad_w / 2);
}

static bool on_pad(const bq_game_t *g, float x, float y, float half_w, float half_h)
{
    return fabsf(x - g->pad_x) < g->pad_w / 2 + half_w &&
           y + half_h > BQ_PAD_Y && y - half_h < BQ_PAD_Y + BQ_PAD_H;
}

static void step_things(bq_game_t *g, bool a_held)
{
    for (int i = 0; i < BQ_NB_BONUS; i++)
        if (g->timer[i] > 0)
            g->timer[i]--;
    if (g->last_bonus_t > 0)
        g->last_bonus_t--;

    for (int i = 0; i < BQ_DROPS; i++)
    {
        bq_drop_t *d = &g->drops[i];
        if (!d->on)
            continue;
        d->y += DROP_SPEED;
        if (on_pad(g, d->x, d->y, 10, 5))
        {
            d->on = false;
            take_bonus(g, d->kind);
        }
        else if (d->y > BQ_H + 6)
            d->on = false;
    }

    /* Laser : deux tirs à la fois, A tenu */
    if (g->reload > 0)
        g->reload--;
    if (g->timer[BQ_BONUS_LASER] > 0 && a_held && g->reload == 0)
    {
        int free = 0;
        for (int i = 0; i < BQ_SHOTS; i++)
            free += !g->shots[i].on;
        if (free >= 2)
        {
            int side = -1;
            for (int i = 0; i < BQ_SHOTS && side <= 1; i++)
                if (!g->shots[i].on)
                {
                    g->shots[i] = (bq_shot_t){true, g->pad_x + side * (g->pad_w / 2 - 3), BQ_PAD_Y - 4};
                    side += 2;
                }
            g->reload = 18;
            g->events |= BQ_EV_LASER;
        }
    }
    for (int i = 0; i < BQ_SHOTS; i++)
    {
        bq_shot_t *s = &g->shots[i];
        int r, c;
        if (!s->on)
            continue;
        s->y -= SHOT_SPEED;
        if (s->y < BQ_TOP)
            s->on = false;
        else if (find_brick(g, s->x, s->y, 1, 0, -1, &r, &c) && g->grid[r][c] != 'P')
        {
            s->on = false;
            hit_brick(g, r, c, false);
        }
        else if (boss_alive(g) && s->x > g->boss_x && s->x < g->boss_x + BQ_BOSS_W &&
                 s->y < g->boss_y + BQ_BOSS_H)
        {
            s->on = false;
            hit_boss(g);
        }
    }

    for (int i = 0; i < BQ_BOMBS; i++)
    {
        bq_shot_t *b = &g->bombs[i];
        if (!b->on)
            continue;
        b->y += g->easy ? 1.3f : BOMB_SPEED;
        if (on_pad(g, b->x, b->y, 3, 4))
        {
            b->on = false;
            g->stun = g->easy ? 25 : 50;
            g->events |= BQ_EV_TRAP;
        }
        else if (b->y > BQ_H + 6)
            b->on = false;
    }
}

/* Boss 1 : va et vient. 2 : répare son mur. 3 : bombes par deux, plonge un
 * peu. 4 : tout à la fois, et accélère quand il est blessé. */
static void step_boss(bq_game_t *g)
{
    int kind = g->def->boss;
    if (g->boss_flash > 0)
        g->boss_flash--;
    if (!boss_alive(g))
        return;

    float rate = 0.012f + 0.002f * kind;
    if (g->easy)
        rate *= 0.6f;
    g->boss_t++;
    float span = (BQ_W - BQ_BOSS_W) / 2 - 4;
    float target = span + 4 + span * sinf(g->boss_t * rate);
    float vmax = (kind == 4 && g->boss_hp * 2 < g->boss_max) ? 4.0f : 2.0f;
    g->boss_x += clampf(target - g->boss_x, -vmax, vmax);
    if (kind >= 3)
        g->boss_y = BQ_TOP + 14 + 8 * (1 - cosf(g->boss_t * 0.03f));

    int period = (g->easy ? 280 : 170) - 15 * kind;
    if (g->boss_t % period == 0)
    {
        int n = kind >= 3 ? 2 : 1;
        for (int i = 0; i < BQ_BOMBS && n > 0; i++)
            if (!g->bombs[i].on)
            {
                float x = g->boss_x + (kind >= 3 ? (n == 2 ? 12 : BQ_BOSS_W - 12) : BQ_BOSS_W / 2);
                g->bombs[i] = (bq_shot_t){true, x, g->boss_y + BQ_BOSS_H};
                n--;
            }
    }

    /* Une brique du mur revient */
    if ((kind == 2 || kind == 4) && !g->easy && g->boss_t % 240 == 0)
    {
        int r = 6 + (int)rnd(g, 2), c = (int)rnd(g, BQ_COLS);
        char k = g->def->rows[r][c];
        if (g->grid[r][c] == '.' && breakable(k))
        {
            g->grid[r][c] = k == '?' ? 'o' : k;   /* pas de bonus à volonté */
            g->left++;
        }
    }
}

/* ---- Pas de jeu --------------------------------------------------------------- */

static void lose_life(bq_game_t *g)
{
    g->lives--;
    g->events |= BQ_EV_LOST;
    set_state(g, BQ_LOST);
}

static void step_play(bq_game_t *g, float steer, bool a, bool a_held)
{
    step_pad(g, steer);

    if (a)
        for (int i = 0; i < BQ_BALLS; i++)
            if (g->balls[i].on && g->balls[i].stuck)
            {
                g->balls[i].stuck = false;
                pad_bounce(g, &g->balls[i]);
            }

    step_bricks(g);
    step_boss(g);

    int alive = 0;
    for (int i = 0; i < BQ_BALLS; i++)
        if (g->balls[i].on)
        {
            step_ball(g, &g->balls[i]);
            alive += g->balls[i].on;
        }
    step_things(g, a_held);

    if (g->def->boss ? !boss_alive(g) : g->left == 0)
    {
        g->score += 200 + 50 * (g->level % bq_nb_levels);
        g->events |= BQ_EV_CLEAR;
        set_state(g, BQ_CLEAR);
        return;
    }
    if (alive == 0)
    {
        lose_life(g);
        return;
    }

    if (g->def->descend > 0)
    {
        if (lowest_y(g) < BQ_LIMIT_Y)
            g->grid_y += g->def->descend * (g->easy ? 0.5f : 1.0f) / SEC;
        else if (!g->easy)   /* en mode facile, le mur s'arrête là */
        {
            g->grid_y = BQ_GRID_Y;
            lose_life(g);
        }
    }
}

void bq_step(bq_game_t *g, float steer, bool a, bool a_held)
{
    g->events = 0;
    g->state_t++;
    for (int i = 0; i < BQ_POPS; i++)
        if (g->pops[i].t > 0)
            g->pops[i].t--;

    switch (g->state)
    {
        case BQ_READY:
            step_pad(g, steer);
            step_ball(g, &g->balls[0]);
            if (a && g->state_t > READY_STEPS)
            {
                set_state(g, BQ_PLAY);
                step_play(g, steer, true, false);
            }
            break;
        case BQ_PLAY:
            step_play(g, steer, a, a_held);
            break;
        case BQ_LOST:
            if (g->state_t < LOST_STEPS)
                break;
            if (g->lives <= 0)
            {
                g->events |= BQ_EV_OVER;
                set_state(g, BQ_OVER);
                break;
            }
            new_ball(g);
            set_state(g, BQ_READY);
            break;
        case BQ_CLEAR:
            if (g->state_t >= CLEAR_STEPS)
            {
                g->level++;
                load_level(g);
            }
            break;
        case BQ_OVER:
            break;
    }
}
