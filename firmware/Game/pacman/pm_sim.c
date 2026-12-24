/* Règles de Pacman, sans accès matériel : voir pm_game.h */

#include <math.h>
#include <string.h>
#include "pm_game.h"

#define SEC           60
#define READY_STEPS   100
#define DYING_STEPS   80
#define CLEAR_STEPS   110
#define FREEZE_STEPS  25
#define SCATTER       (6 * SEC)
#define CHASE         (18 * SEC)
#define FRUIT_STEPS   (10 * SEC)
#define LIFE_SCORE    5000
#define LATE_TURN     4.0f    /* px après un croisement où un virage est encore accepté */
#define TOUCH         8.0f    /* distance de contact */

static const int DR[4] = {-1, 0, 1, 0};
static const int DC[4] = {0, -1, 0, 1};

static uint32_t rnd(pm_game_t *g, uint32_t n)
{
    g->rng ^= g->rng << 13;
    g->rng ^= g->rng >> 17;
    g->rng ^= g->rng << 5;
    return g->rng % n;
}

static int wrap_c(int c)
{
    return (c + PM_COLS) % PM_COLS;
}

bool pm_open(const pm_game_t *g, int r, int c)
{
    if (r < 0 || r >= PM_ROWS)
        return false;
    char k = g->grid[r][wrap_c(c)];
    return k != '#' && k != '-' && k != 'G';
}

static int row_of(const pm_actor_t *a) { return (int)(a->y / PM_T + 0.5f); }
static int col_of(const pm_actor_t *a) { return wrap_c((int)(a->x / PM_T + 0.5f)); }

static void wrap_x(pm_actor_t *a)
{
    if (a->x < 0)     a->x += PM_W;
    if (a->x >= PM_W) a->x -= PM_W;
}

/* Distance déjà parcourue depuis le dernier centre de case, dans sa direction */
static float past_center(const pm_actor_t *a)
{
    float p = (a->dir == PM_UP || a->dir == PM_DOWN) ? a->y : a->x;
    float d = p - floorf(p / PM_T) * PM_T;
    if (a->dir == PM_UP || a->dir == PM_LEFT)
        d = d > 0 ? PM_T - d : 0;
    return d;
}

static void shift(pm_actor_t *a, float d)
{
    a->x += DC[a->dir] * d;
    a->y += DR[a->dir] * d;
    wrap_x(a);
}

/* Se place exactement au centre de la case la plus proche */
static void snap(pm_actor_t *a)
{
    int r = row_of(a), c = col_of(a);
    a->x = c * PM_T;
    a->y = r * PM_T;
}

static float dist_x(float a, float b)
{
    float d = fabsf(a - b);
    return d > PM_W / 2 ? PM_W - d : d;
}

/* ---- Début de niveau et de vie --------------------------------------------- */

static void set_state(pm_game_t *g, pm_state_t s)
{
    g->state = s;
    g->state_t = 0;
}

static void place_actors(pm_game_t *g)
{
    static const int wait[PM_GHOSTS] = {0, 2 * SEC, 6 * SEC, 11 * SEC};

    g->pac = (pm_actor_t){PM_MID * PM_T, g->pac_r * PM_T, PM_LEFT};
    g->want = PM_LEFT;
    g->moving = false;
    for (int i = 0; i < PM_GHOSTS; i++)
    {
        pm_ghost_t *h = &g->ghosts[i];
        memset(h, 0, sizeof *h);
        h->state = i == 0 ? PM_G_OUT : PM_G_HOME;
        h->a.x = (PM_MID + (i == 2 ? -1 : (i == 3 ? 1 : 0))) * PM_T;
        h->a.y = (i == 0 ? PM_DOOR_R - 1 : PM_HOME_R) * PM_T;
        h->a.dir = PM_LEFT;
        h->wait = g->easy ? wait[i] * 2 : wait[i];
    }
    g->mode_t = SCATTER;
    g->chase = false;
    g->scared_t = g->freeze = g->pop_t = g->fruit_t = 0;
}

/* Distances à la case de sortie de la maison (parcours en largeur) */
static void fill_home(pm_game_t *g)
{
    uint16_t queue[PM_ROWS * PM_COLS];
    int head = 0, tail = 0;
    memset(g->home, 0xFF, sizeof g->home);
    g->home[PM_DOOR_R - 1][PM_MID] = 0;
    queue[tail++] = (PM_DOOR_R - 1) * PM_COLS + PM_MID;
    while (head < tail)
    {
        int r = queue[head] / PM_COLS, c = queue[head] % PM_COLS;
        head++;
        for (int d = 0; d < 4; d++)
        {
            int rr = r + DR[d], cc = wrap_c(c + DC[d]);
            if (!pm_open(g, rr, cc) || g->home[rr][cc] != 0xFF)
                continue;
            g->home[rr][cc] = g->home[r][c] + 1;
            queue[tail++] = rr * PM_COLS + cc;
        }
    }
}

static void load_level(pm_game_t *g)
{
    const char *const *rows = pm_mazes[g->level % pm_nb_mazes];
    g->dots = 0;
    for (int r = 0; r < PM_ROWS; r++)
        for (int c = 0; c < PM_COLS; c++)
        {
            char k = rows[r][c < PM_HALF ? c : PM_COLS - 1 - c];
            if (k == 'P')
            {
                g->pac_r = r;
                k = ' ';
            }
            g->grid[r][c] = k;
            g->dots += k == '.' || k == 'o';
        }
    g->dots_total = g->dots;
    g->fruits = 0;
    fill_home(g);
    place_actors(g);
    set_state(g, PM_READY);
}

void pm_start(pm_game_t *g, bool easy, uint32_t seed)
{
    memset(g, 0, sizeof *g);
    g->easy = easy;
    g->rng = seed ? seed : 1;
    g->lives = easy ? 5 : 3;
    g->nb_ghosts = easy ? 2 : PM_GHOSTS;
    g->next_life = LIFE_SCORE;
    load_level(g);
}

/* ---- Pacman ----------------------------------------------------------------- */

static void add_score(pm_game_t *g, int points)
{
    g->score += (uint32_t)points;
    if (g->score >= g->next_life)
    {
        g->next_life += LIFE_SCORE;
        if (g->lives < PM_LIVES_MAX)
        {
            g->lives++;
            g->events |= PM_EV_LIFE;
        }
    }
}

static void show_points(pm_game_t *g, int value, float x, float y)
{
    g->pop_t = 50;
    g->pop_value = value;
    g->pop_x = x;
    g->pop_y = y;
}

int pm_fruit_value(const pm_game_t *g)
{
    static const int values[] = {100, 300, 500, 700, 1000};
    return values[g->level < 5 ? g->level : 4];
}

static void scare_ghosts(pm_game_t *g)
{
    float s = g->easy ? 9.0f : fmaxf(7.0f - 0.5f * g->level, 2.5f);
    g->scared_t = (int)(s * SEC);
    g->chain = 0;
    for (int i = 0; i < g->nb_ghosts; i++)
    {
        pm_ghost_t *h = &g->ghosts[i];
        if (h->state == PM_G_EYES || h->state == PM_G_ENTER)
            continue;
        h->scared = true;
        h->turn_back = true;
    }
}

static void eat(pm_game_t *g)
{
    int r = row_of(&g->pac), c = col_of(&g->pac);
    char k = g->grid[r][c];
    if (k == '.' || k == 'o')
    {
        g->grid[r][c] = ' ';
        g->dots--;
        add_score(g, k == 'o' ? 50 : 10);
        g->events |= k == 'o' ? PM_EV_POWER : PM_EV_DOT;
        if (k == 'o')
            scare_ghosts(g);

        /* Fruit au tiers puis aux deux tiers des pastilles */
        int eaten = g->dots_total - g->dots;
        if (g->fruits < 2 && eaten * 3 >= g->dots_total * (g->fruits + 1))
        {
            g->fruits++;
            g->fruit_t = FRUIT_STEPS;
        }
    }
    if (g->fruit_t > 0 && r == PM_FRUIT_R && c == PM_MID)
    {
        g->fruit_t = 0;
        add_score(g, pm_fruit_value(g));
        show_points(g, pm_fruit_value(g), g->pac.x, g->pac.y);
        g->events |= PM_EV_FRUIT;
    }
}

static bool can_go(const pm_game_t *g, const pm_actor_t *a, pm_dir_t d)
{
    return pm_open(g, row_of(a) + DR[d], col_of(a) + DC[d]);
}

static void step_pac(pm_game_t *g, pm_dir_t want)
{
    pm_actor_t *a = &g->pac;
    float left = g->easy ? 1.1f : 1.25f;

    if (want != PM_NONE)
        g->want = want;
    /* Demi-tour : tout de suite */
    if (g->want != a->dir && (g->want + 2) % 4 == a->dir)
        a->dir = g->want;
    /* Virage demandé juste après le croisement : on revient au centre */
    else if (g->want != a->dir)
    {
        float over = past_center(a);
        if (over > 0 && over <= LATE_TURN && can_go(g, a, g->want))
        {
            snap(a);
            a->dir = g->want;
        }
    }

    g->moving = true;
    while (left > 0)
    {
        float over = past_center(a);
        if (over == 0)
        {
            if (can_go(g, a, g->want))
                a->dir = g->want;
            if (!can_go(g, a, a->dir))
            {
                g->moving = false;
                break;
            }
        }
        float next = PM_T - over;
        if (left < next)
        {
            shift(a, left);
            break;
        }
        shift(a, next);
        snap(a);
        left -= next;
    }
    eat(g);
}

/* ---- Fantômes ---------------------------------------------------------------- */

/* Case visée : chacun a son caractère */
static void target(const pm_game_t *g, int i, int *r, int *c)
{
    static const int corner[PM_GHOSTS][2] = {
        {0, PM_COLS - 2}, {0, 1}, {PM_ROWS - 1, PM_COLS - 2}, {PM_ROWS - 1, 1}};
    int pr = row_of(&g->pac), pc = col_of(&g->pac), d = g->pac.dir;
    int gr = row_of(&g->ghosts[i].a), gc = col_of(&g->ghosts[i].a);

    *r = corner[i][0];
    *c = corner[i][1];
    if (!g->chase)
        return;
    switch (i)
    {
        case 0:   /* rouge : droit sur Pacman */
            *r = pr;
            *c = pc;
            break;
        case 1:   /* rose : devant lui */
            *r = pr + 4 * DR[d];
            *c = pc + 4 * DC[d];
            break;
        case 2:   /* cyan : à l'opposé du rouge, pour le prendre en tenaille */
            *r = 2 * (pr + 2 * DR[d]) - row_of(&g->ghosts[0].a);
            *c = 2 * (pc + 2 * DC[d]) - col_of(&g->ghosts[0].a);
            break;
        case 3:   /* orange : s'approche, puis prend peur et repart */
            if ((pr - gr) * (pr - gr) + (pc - gc) * (pc - gc) > 36)
            {
                *r = pr;
                *c = pc;
            }
            break;
    }
}

static void choose_dir(pm_game_t *g, int i)
{
    pm_ghost_t *h = &g->ghosts[i];
    pm_actor_t *a = &h->a;
    int r = row_of(a), c = col_of(a), back = (a->dir + 2) % 4;

    if (h->turn_back)
    {
        h->turn_back = false;
        if (can_go(g, a, (pm_dir_t)back))
        {
            a->dir = (pm_dir_t)back;
            return;
        }
    }

    int tr, tc, best = 1 << 30, pick = back, n = 0;
    target(g, i, &tr, &tc);
    for (int d = 0; d < 4; d++)
    {
        if (!can_go(g, a, (pm_dir_t)d))
            continue;
        int rr = r + DR[d], cc = wrap_c(c + DC[d]);
        int cost;
        if (h->state == PM_G_EYES)
            cost = g->home[rr][cc];
        else if (d == back)
            continue;   /* jamais de demi-tour de lui-même */
        else if (h->scared)
            cost = rnd(g, (uint32_t)++n) == 0 ? -n : 0;   /* au hasard */
        else
            cost = (rr - tr) * (rr - tr) + (cc - tc) * (cc - tc);
        if (cost < best)
        {
            best = cost;
            pick = d;
        }
    }
    a->dir = (pm_dir_t)pick;
}

static float ghost_speed(const pm_game_t *g, const pm_ghost_t *h)
{
    float v = g->easy ? 0.7f + 0.02f * g->level : 1.0f + 0.04f * g->level;
    float max = g->easy ? 0.9f : 1.2f;
    if (v > max)
        v = max;
    if (h->state == PM_G_EYES)
        return 2.4f;
    if (h->scared)
        return 0.6f;
    int c = col_of(&h->a);
    if (c < 3 && g->grid[row_of(&h->a)][0] != '#')   /* ralenti dans les tunnels */
        v *= 0.6f;
    else if (c >= PM_COLS - 3 && g->grid[row_of(&h->a)][0] != '#')
        v *= 0.6f;
    return v;
}

static float toward(float v, float to, float step)
{
    if (v < to)
        return v + step > to ? to : v + step;
    return v - step < to ? to : v - step;
}

static void step_ghost(pm_game_t *g, int i)
{
    pm_ghost_t *h = &g->ghosts[i];
    pm_actor_t *a = &h->a;
    const float mid = PM_MID * PM_T, out = (PM_DOOR_R - 1) * PM_T, in = PM_HOME_R * PM_T;

    switch (h->state)
    {
        case PM_G_HOME:
            a->y = in + 1.5f * sinf(g->state_t * 0.12f + i);
            if (h->wait-- <= 0)
                h->state = PM_G_LEAVE;
            return;
        case PM_G_LEAVE:
            if (a->x != mid)
                a->x = toward(a->x, mid, 0.6f);
            else
                a->y = toward(a->y, out, 0.6f);
            a->dir = PM_UP;
            if (a->x == mid && a->y == out)
            {
                h->state = PM_G_OUT;
                h->turn_back = false;
                a->dir = rnd(g, 2) ? PM_LEFT : PM_RIGHT;
            }
            return;
        case PM_G_ENTER:
            a->y = toward(a->y, in, 1.5f);
            a->dir = PM_DOWN;
            if (a->y == in)
                h->state = PM_G_LEAVE;
            return;
        default:
            break;
    }

    float left = ghost_speed(g, h);
    while (left > 0)
    {
        float over = past_center(a);
        if (over == 0)
        {
            if (h->state == PM_G_EYES && a->x == mid && a->y == out)
            {
                h->state = PM_G_ENTER;
                return;
            }
            choose_dir(g, i);
        }
        float next = PM_T - over;
        if (left < next)
        {
            shift(a, left);
            break;
        }
        shift(a, next);
        snap(a);
        left -= next;
    }
}

static void step_modes(pm_game_t *g)
{
    if (g->scared_t > 0)
    {
        if (--g->scared_t == 0)
            for (int i = 0; i < PM_GHOSTS; i++)
                g->ghosts[i].scared = false;
        return;   /* l'alternance s'arrête pendant l'effet */
    }
    if (--g->mode_t > 0)
        return;
    g->chase = !g->chase;
    g->mode_t = g->chase ? CHASE + g->level * 2 * SEC : (g->easy ? 2 * SCATTER : SCATTER);
    for (int i = 0; i < g->nb_ghosts; i++)
        if (g->ghosts[i].state == PM_G_OUT)
            g->ghosts[i].turn_back = true;
}

static void contacts(pm_game_t *g)
{
    for (int i = 0; i < g->nb_ghosts; i++)
    {
        pm_ghost_t *h = &g->ghosts[i];
        if (h->state != PM_G_OUT)
            continue;
        if (dist_x(h->a.x, g->pac.x) + fabsf(h->a.y - g->pac.y) >= TOUCH)
            continue;
        if (h->scared)
        {
            int points = 200 << g->chain;
            if (g->chain < 3)
                g->chain++;
            h->scared = false;
            h->state = PM_G_EYES;
            add_score(g, points);
            show_points(g, points, h->a.x, h->a.y);
            g->freeze = FREEZE_STEPS;
            g->events |= PM_EV_GHOST;
        }
        else
        {
            g->events |= PM_EV_DEAD;
            set_state(g, PM_DYING);
            return;
        }
    }
}

/* ---- Pas de jeu ----------------------------------------------------------------- */

static void step_play(pm_game_t *g, pm_dir_t want)
{
    if (g->pop_t > 0)
        g->pop_t--;
    if (g->freeze > 0)
    {
        g->freeze--;
        if (want != PM_NONE)
            g->want = want;
        return;
    }
    if (g->fruit_t > 0)
        g->fruit_t--;

    step_modes(g);
    step_pac(g, want);
    contacts(g);   /* avant et après : deux acteurs qui se croisent se touchent */
    if (g->state != PM_PLAY || g->freeze > 0)
        return;
    for (int i = 0; i < g->nb_ghosts; i++)
        step_ghost(g, i);
    contacts(g);

    if (g->state == PM_PLAY && g->dots == 0)
    {
        g->events |= PM_EV_CLEAR;
        set_state(g, PM_CLEAR);
    }
}

void pm_step(pm_game_t *g, pm_dir_t want)
{
    g->events = 0;
    g->state_t++;
    switch (g->state)
    {
        case PM_READY:
            if (want != PM_NONE)
                g->want = want;
            if (g->state_t >= READY_STEPS)
                set_state(g, PM_PLAY);
            break;
        case PM_PLAY:
            step_play(g, want);
            break;
        case PM_DYING:
            if (g->state_t < DYING_STEPS)
                break;
            if (--g->lives <= 0)
            {
                g->events |= PM_EV_OVER;
                set_state(g, PM_OVER);
                break;
            }
            place_actors(g);
            set_state(g, PM_READY);
            break;
        case PM_CLEAR:
            if (g->state_t >= CLEAR_STEPS)
            {
                g->level++;
                load_level(g);
            }
            break;
        case PM_OVER:
            break;
    }
}
