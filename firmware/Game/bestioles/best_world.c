/* Bestioles : exploration, menus du jeu et événements de l'histoire */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "best.h"
#include "buzzer.h"
#include "easy.h"
#include "main.h"

/* ---- État de la carte ---------------------------------------------------- */

#define MAX_CELLS 1024
#define MAX_NPCS  20

typedef struct {
    const npc_def_t *d;
    int8_t x, y;
    uint8_t dir;
    bool visible;
    int8_t mx, my;          /* déplacement en cours (pixels restants) */
    uint16_t timer;
} npc_t;

static char tiles[MAX_CELLS];

/* Tampon partagé par les listes (carnet, sac, boutique, pension) : une seule à la fois */
#define NAMES_N 96
#define NAMES_W 24
static char names[NAMES_N][NAMES_W];
_Static_assert(SP_COUNT <= NAMES_N && IT_COUNT <= NAMES_N && BOX_MAX <= NAMES_N, "tampon de noms trop petit");
static int mw, mh;
static const map_t *M;
static npc_t npcs[MAX_NPCS];
static int nnpc;

/* Joueur */
static int px, py;           /* case */
static int offx, offy;       /* décalage en pixels pendant un pas */
static int walk_frame;
static bool sliding;
static int hop;              /* saut de corniche : pixels restants */
static uint32_t banner_until;
static bool want_save;

static char tile_at(int x, int y)
{
    if (x < 0 || y < 0 || x >= mw || y >= mh)
        return M->border;
    return tiles[y * mw + x];
}

static void set_tile(int x, int y, char t)
{
    if (x >= 0 && y >= 0 && x < mw && y < mh)
        tiles[y * mw + x] = t;
}

int badge_count(void)
{
    int n = 0;
    for (int i = 0; i < 8; i++)
        n += (S.badges >> i) & 1;
    return n;
}

static bool npc_visible_def(const npc_def_t *d)
{
    if (d->vmask && !((d->vmask >> S.var) & 1))
        return false;
    int hide = d->hide_flag, show = d->show_flag;
    if (S.map == MAP_LIGUE && d->kind == NK_MASTER)
        hide = F_ELITE1 + S.var;
    if (hide && flag_get(hide))
        return false;
    if (show && !flag_get(show))
        return false;
    if (d->kind == NK_EVENT && d->arg == EV_LIGUE_GUARD && badge_count() >= 8)
        return false;
    return true;
}

static int npc_trainer_id(const npc_def_t *d)
{
    int id = d->arg;
    if (d->flags & NPCF_VAR)
        id += S.var * 2;
    return id;
}

static int npc_look(const npc_def_t *d)
{
    if (d->look != 0xFF)
        return d->look;
    if (d->kind == NK_TRAINER)
        return tclass_look[trainers[npc_trainer_id(d)].cls];
    if (d->kind == NK_MASTER)
    {
        if (S.map == MAP_LIGUE)
            return S.var < 3 ? LOOK_MYSTIC : LOOK_RIVAL;
        return tclass_look[trainers[TR_MASTER_BASE + S.var].cls];
    }
    return LOOK_KID;
}

static void load_map(int map)
{
    S.map = map;
    M = &maps[map];
    mw = M->w;
    mh = M->h;
    for (int y = 0; y < mh; y++)
        memcpy(&tiles[y * mw], M->rows + y * (mw + 1), mw);
    nnpc = 0;
    for (int i = 0; i < M->n_npcs && nnpc < MAX_NPCS; i++)
    {
        npc_t *n = &npcs[nnpc++];
        memset(n, 0, sizeof *n);
        n->d = &M->npcs[i];
        n->x = n->d->x;
        n->y = n->d->y;
        n->dir = n->d->dir;
        n->visible = npc_visible_def(n->d);
        n->timer = 60 + rnd_n(120);
    }
    music_play(M->music);
    banner_until = (M->theme != TH_INDOOR && map != MAP_LIGUE) ? ui_ticks + 120 : ui_ticks;
}

static void refresh_npcs(void)
{
    for (int i = 0; i < nnpc; i++)
        npcs[i].visible = npc_visible_def(npcs[i].d);
}

static npc_t *npc_at(int x, int y)
{
    for (int i = 0; i < nnpc; i++)
        if (npcs[i].visible && npcs[i].x == x && npcs[i].y == y)
            return &npcs[i];
    return NULL;
}

/* ---- Dessin -------------------------------------------------------------- */

static int cam_x, cam_y;

static void draw_darkness(int cx, int cy, int r)
{
    for (int y = 0; y < GFX_H; y++)
    {
        int dy = y - cy;
        if (dy * dy >= r * r)
        {
            gfx_fill(0, y, GFX_W, 1, RGB565(8, 6, 12));
            continue;
        }
        int span = 0;
        while ((span + 1) * (span + 1) + dy * dy < r * r)
            span++;
        int l = cx - span, rr = cx + span;
        if (l > 0) gfx_fill(0, y, l, 1, RGB565(8, 6, 12));
        if (rr < GFX_W) gfx_fill(rr, y, GFX_W - rr, 1, RGB565(8, 6, 12));
        int edge = span > 12 ? 12 : span;
        gfx_fill_blend(l, y, edge, 1, COLOR_BLACK, 14);
        gfx_fill_blend(rr - edge, y, edge, 1, COLOR_BLACK, 14);
    }
}

static void world_scene(void)
{
    int ppx = px * TILE + offx, ppy = py * TILE + offy;
    if (mw * TILE <= GFX_W)
        cam_x = (mw * TILE - GFX_W) / 2;
    else
    {
        cam_x = ppx + 8 - GFX_W / 2;
        if (cam_x < 0) cam_x = 0;
        if (cam_x > mw * TILE - GFX_W) cam_x = mw * TILE - GFX_W;
    }
    if (mh * TILE <= GFX_H)
        cam_y = (mh * TILE - GFX_H) / 2;
    else
    {
        cam_y = ppy + 8 - GFX_H / 2;
        if (cam_y < 0) cam_y = 0;
        if (cam_y > mh * TILE - GFX_H) cam_y = mh * TILE - GFX_H;
    }

    int tx0 = cam_x >= 0 ? cam_x / TILE : -((-cam_x + TILE - 1) / TILE);
    int ty0 = cam_y >= 0 ? cam_y / TILE : -((-cam_y + TILE - 1) / TILE);
    for (int ty = ty0; ty * TILE - cam_y < GFX_H; ty++)
        for (int tx = tx0; tx * TILE - cam_x < GFX_W; tx++)
            art_tile(tile_at(tx, ty), tx * TILE - cam_x, ty * TILE - cam_y, ui_ticks);

    /* personnages triés par y */
    int order[MAX_NPCS + 1], n = 0;
    for (int i = 0; i < nnpc; i++)
        if (npcs[i].visible && npcs[i].d->kind != NK_SIGN)
            order[n++] = i;
    order[n++] = -1;
    for (int a = 1; a < n; a++)
        for (int b = a; b > 0; b--)
        {
            int ya = order[b] < 0 ? py : npcs[order[b]].y;
            int yb = order[b - 1] < 0 ? py : npcs[order[b - 1]].y;
            if (ya >= yb) break;
            int t = order[b]; order[b] = order[b - 1]; order[b - 1] = t;
        }
    for (int k = 0; k < n; k++)
    {
        if (order[k] < 0)
        {
            int sx = ppx - cam_x, sy = ppy - cam_y;
            if (hop)
                sy -= (hop > 16 ? 32 - hop : hop) / 2;
            if (S.surf)
            {
                gfx_disc(sx + 8, sy + 10, 8, RGB565(240, 80, 80));
                gfx_disc(sx + 8, sy + 10, 4, RGB565(250, 250, 250));
                art_person(S.look, S.dir, 0, sx, sy - 4);
            }
            else
                art_person(S.look, S.dir, (offx || offy) && !sliding ? walk_frame : 0, sx, sy);
            continue;
        }
        npc_t *np = &npcs[order[k]];
        int sx = np->x * TILE + np->mx - cam_x, sy = np->y * TILE + np->my - cam_y;
        if (sx < -16 || sx > GFX_W || sy < -24 || sy > GFX_H)
            continue;
        int look = npc_look(np->d);
        if (look == LOOK_ITEM)
            art_item(sx, sy);
        else if (look == LOOK_MON)
        {
            int bob = (ui_ticks / 20) % 2;
            mon_draw(np->d->arg, 0, sx + 8, sy + 16 - bob, 40, 0, 0, 0);
        }
        else
            art_person(look, np->dir, (np->mx || np->my) ? 1 + ((ui_ticks / 8) & 1) : 0, sx, sy);
    }

    if (M->dark && !S.bag[IT_LANTERNE])
        draw_darkness(ppx - cam_x + 8, ppy - cam_y + 6, 40);
    else if (M->dark)
        draw_darkness(ppx - cam_x + 8, ppy - cam_y + 6, 130);

    if ((int32_t)(banner_until - ui_ticks) > 0)
    {
        int w = ui_text_w(M->name) + 20;
        ui_box(6, 6, w, 24);
        ui_text(16, 14, M->name, COL_TEXT);
    }
}

/* ---- Utilitaires de jeu -------------------------------------------------- */

void world_heal_party(void)
{
    for (int i = 0; i < S.party_n; i++)
        mon_heal(&S.party[i]);
}

void bag_add(int item, int n)
{
    int v = S.bag[item] + n;
    S.bag[item] = v > 99 ? 99 : v;
}

void dex_mark(int sp, bool caught)
{
    bit_set(S.seen, sp);
    if (caught)
        bit_set(S.caught, sp);
}

static int dex_count(const uint8_t *b)
{
    int n = 0;
    for (int i = 1; i < SP_COUNT; i++)
        n += bit_get(b, i);
    return n;
}

bool give_mon(int sp, int lv)
{
    mon_t m;
    mon_create(&m, sp, lv, rnd());
    dex_mark(sp, true);
    if (S.party_n < PARTY_MAX)
    {
        S.party[S.party_n++] = m;
        return true;
    }
    if (S.box_n < BOX_MAX)
    {
        S.box[S.box_n++] = m;
        ui_msg("Votre equipe est pleine : %s part a la pension.", species[sp].name);
        return true;
    }
    return false;
}

static void receive_item(int item, int n)
{
    sfx(SFX_ITEM);
    bag_add(item, n);
    if (n > 1)
        ui_msg("%s recoit %s x%d !", PLAYER_NAME, items[item].name, n);
    else
        ui_msg("%s recoit %s !", PLAYER_NAME, items[item].name);
}

bool learn_move_prompt(mon_t *m, int mv)
{
    const char *nm = species[m->sp].name;
    for (int i = 0; i < 4; i++)
        if (!m->mv[i])
        {
            m->mv[i] = mv;
            m->pp[i] = move_maxpp(mv);
            sfx(SFX_LEVEL);
            ui_msg("%s apprend %s !", nm, moves[mv].name);
            return true;
        }
    ui_msg("%s veut apprendre %s, mais il connait deja quatre attaques.", nm, moves[mv].name);
    while (ui_yesno("Oublier une attaque pour apprendre %s ?", moves[mv].name))
    {
        const char *opts[4];
        for (int i = 0; i < 4; i++)
            opts[i] = moves[m->mv[i]].name;
        int k = ui_menu_caption("Quelle attaque oublier ?", 90, 120, 146, opts, 4, 0);
        if (k < 0)
            continue;
        ui_msg("1, 2, et... hop ! %s oublie %s...", nm, moves[m->mv[k]].name);
        m->mv[k] = mv;
        m->pp[k] = move_maxpp(mv);
        sfx(SFX_LEVEL);
        ui_msg("... et apprend %s !", moves[mv].name);
        return true;
    }
    ui_msg("%s n'apprend pas %s.", nm, moves[mv].name);
    return false;
}

/* Texte coupé aux espaces pour tenir dans w pixels ; renvoie le nombre de lignes */
static int text_wrap(int x, int y, int w, int lh, const char *s, uint16_t color)
{
    char line[64];
    int n = 0;
    while (*s)
    {
        int len = 0, cut = 0;
        while (s[len] && len < (int)sizeof line - 1)
        {
            line[len] = s[len];
            line[len + 1] = 0;
            if (ui_text_w(line) > w)
                break;
            len++;
            if (s[len] == ' ' || !s[len])
                cut = len;
        }
        if (!cut)
            cut = len ? len : 1;
        memcpy(line, s, cut);
        line[cut] = 0;
        ui_text(x, y + n * lh, line, color);
        n++;
        s += cut;
        while (*s == ' ')
            s++;
    }
    return n;
}

/* ---- Évolution ----------------------------------------------------------- */

static int evo_from, evo_to, evo_phase;

static void evo_scene(void)
{
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(30, 30, 60), RGB565(90, 60, 120));
    for (int i = 0; i < 24; i++)
    {
        int x = (int)((i * 73 + ui_ticks * (1 + i % 3)) % GFX_W);
        int y = (int)((i * 41 + ui_ticks * 2) % 240);
        gfx_fill(x, y, 2, 2, RGB565(250, 240, 200));
    }
    int sp = evo_phase ? evo_to : evo_from;
    mon_draw(sp, 0, GFX_W / 2, 190, 120, 0, COLOR_WHITE, evo_phase == 2 ? 28 : 0);
}

void evolve_screen(int slot, int to)
{
    mon_t *m = &S.party[slot];
    void (*old)(void) = ui_scene;
    evo_from = m->sp;
    evo_to = to;
    evo_phase = 0;
    ui_scene = evo_scene;
    music_play(MUS_NONE);
    ui_msg("Quoi ? %s evolue !", species[m->sp].name);
    bool cancel = false;
    for (int t = 0; t < 150 && !cancel; t++)
    {
        int period = 24 - t / 7;
        if (period < 2) period = 2;
        evo_phase = ((t / period) % 2) ? 2 : 0;
        evo_scene();
        gfx_fill_blend(0, 0, GFX_W, GFX_H, COLOR_WHITE, (uint32_t)(t / 10));
        ui_frame();
        if (in.b)
            cancel = true;
    }
    if (cancel)
    {
        evo_phase = 0;
        ui_msg("Hein ? %s n'a pas evolue.", species[m->sp].name);
        ui_scene = old;
        return;
    }
    ui_flash(COLOR_WHITE, 8);
    evo_phase = 1;
    sfx(SFX_EVOLVE);
    int old_max = mon_maxhp(m);
    const char *old_name = species[m->sp].name;
    m->sp = to;
    m->hp += mon_maxhp(m) - old_max;
    dex_mark(to, true);
    ui_msg("Felicitations ! %s a evolue en %s !", old_name, species[to].name);
    uint8_t lm[6];
    int n = learnset(to, m->lv, m->lv, lm, 6);
    for (int i = 0; i < n; i++)
    {
        bool known = false;
        for (int k = 0; k < 4; k++)
            known |= m->mv[k] == lm[i];
        if (!known)
            learn_move_prompt(m, lm[i]);
    }
    ui_scene = old;
}

/* ---- Objets -------------------------------------------------------------- */

static bool level_up_item(mon_t *m)
{
    if (m->lv >= 100)
        return false;
    int old_max = mon_maxhp(m);
    m->lv++;
    m->xp = xp_for_level(m->lv);
    m->hp += mon_maxhp(m) - old_max;
    sfx(SFX_LEVEL);
    ui_msg("%s monte au niveau %d !", species[m->sp].name, m->lv);
    uint8_t lm[6];
    int n = learnset(m->sp, m->lv, m->lv, lm, 6);
    for (int i = 0; i < n; i++)
        learn_move_prompt(m, lm[i]);
    const species_t *s = &species[m->sp];
    if (s->evo_to && m->lv >= s->evo_level)
        evolve_screen((int)(m - S.party), s->evo_to);
    return true;
}

bool item_use_on(int item, mon_t *m, bool in_battle)
{
    const item_def_t *it = &items[item];
    const char *nm = species[m->sp].name;
    int max = mon_maxhp(m);
    bool ok = false;
    switch (it->kind)
    {
        case IK_HEAL:
            if (m->hp == 0 || (m->hp >= max && !(it->arg == 255 && m->status)))
                break;
            m->hp = (it->arg == 255 || m->hp + it->arg > max) ? max : m->hp + it->arg;
            if (it->arg == 255)
                m->status = ST_OK;
            sfx(SFX_HEAL);
            ui_msg("%s recupere des PV !", nm);
            ok = true;
            break;
        case IK_CURE:
            if (m->hp == 0 || m->status == ST_OK)
                break;
            if (it->arg && it->arg != m->status && !(it->arg == ST_POISON && m->status == ST_TOXIK))
                break;
            m->status = ST_OK;
            m->sleep = 0;
            sfx(SFX_HEAL);
            ui_msg("%s est soigne !", nm);
            ok = true;
            break;
        case IK_REVIVE:
            if (m->hp != 0)
                break;
            m->hp = max * it->arg / 100;
            m->status = ST_OK;
            sfx(SFX_HEAL);
            ui_msg("%s est ranime !", nm);
            ok = true;
            break;
        case IK_PP:
            for (int i = 0; i < 4; i++)
                if (m->mv[i] && m->pp[i] < move_maxpp(m->mv[i]))
                {
                    int v = m->pp[i] + it->arg;
                    m->pp[i] = v > move_maxpp(m->mv[i]) ? move_maxpp(m->mv[i]) : v;
                    ok = true;
                }
            if (ok)
            {
                sfx(SFX_HEAL);
                ui_msg("Les PP de %s sont restaures.", nm);
            }
            break;
        case IK_LEVEL:
            if (in_battle)
                break;
            ok = level_up_item(m);
            break;
        case IK_STONE:
        {
            const species_t *s = &species[m->sp];
            if (in_battle || !s->evo_to || (s->type1 != it->arg && s->type2 != it->arg))
                break;
            S.bag[item]--;
            evolve_screen((int)(m - S.party), s->evo_to);
            return true;
        }
        default:
            break;
    }
    if (!ok)
    {
        ui_msg("Ca n'aura aucun effet.");
        return false;
    }
    S.bag[item]--;
    return true;
}

/* ---- Écran d'équipe ------------------------------------------------------ */

static int party_sel, party_swap = -1;
static int party_mode_cur;

static void party_scene(void)
{
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(70, 120, 200), RGB565(40, 70, 140));
    gfx_text(10, 8, "EQUIPE", 2, COLOR_WHITE, RGB565(200, 220, 255), RGB565(20, 30, 70));
    for (int i = 0; i < PARTY_MAX; i++)
    {
        int y = 32 + i * 42;
        bool sel = i == party_sel;
        if (i >= S.party_n)
        {
            gfx_fill_blend(8, y, 224, 40, COLOR_BLACK, 8);
            continue;
        }
        mon_t *m = &S.party[i];
        uint16_t bg = m->hp == 0 ? RGB565(230, 170, 170) : sel ? RGB565(255, 240, 200) : RGB565(240, 244, 250);
        if (i == party_swap)
            bg = RGB565(200, 240, 200);
        gfx_fill(8, y, 224, 40, sel ? COL_SEL : RGB565(30, 40, 80));
        gfx_fill(10, y + 2, 220, 36, bg);
        int bob = sel && m->hp ? (ui_ticks / 10) % 2 : 0;
        mon_draw(m->sp, 0, 30, y + 38 - bob, 36, 0, 0, 0);
        ui_text(54, y + 5, species[m->sp].name, COL_TEXT);
        ui_text(150, y + 5, ui_fmt("N%d", m->lv), COL_TEXT);
        if (m->status)
            ui_text(190, y + 5, m->hp ? status_name[m->status] : "KO", COL_SEL);
        ui_hpbar(54, y + 19, 104, m->hp, mon_maxhp(m));
        const char *hp = ui_fmt("%d/%d", m->hp, mon_maxhp(m));
        ui_text(226 - ui_text_w(hp), y + 17, hp, COL_TEXT);
        gfx_fill(54, y + 29, 30, 6, type_color[species[m->sp].type1]);
        if (species[m->sp].type2 != T_NONE && species[m->sp].type2 != species[m->sp].type1)
            gfx_fill(86, y + 29, 30, 6, type_color[species[m->sp].type2]);
    }
}

static void summary_scene_for(const mon_t *m)
{
    const species_t *s = &species[m->sp];
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(240, 236, 220), RGB565(210, 200, 180));
    gfx_fill(0, 0, GFX_W, 26, RGB565(60, 80, 140));
    gfx_text(8, 5, s->name, 2, COLOR_WHITE, RGB565(220, 230, 255), GFX_NONE);
    ui_text(180, 9, ui_fmt("N%d", m->lv), COLOR_WHITE);
    gfx_shadow(60, 112, 40, 8, 10);
    mon_draw(m->sp, 0, 60, 112, 96, 0, 0, 0);
    gfx_fill(120, 36, 52, 12, type_color[s->type1]);
    ui_text(124, 38, type_name[s->type1], COLOR_WHITE);
    if (s->type2 != T_NONE && s->type2 != s->type1)
    {
        gfx_fill(176, 36, 56, 12, type_color[s->type2]);
        ui_text(180, 38, type_name[s->type2], COLOR_WHITE);
    }
    static const char *const sn[] = { "ATQ", "DEF", "ATS", "DFS", "VIT" };
    ui_text(120, 56, ui_fmt("PV  %d/%d", m->hp, mon_maxhp(m)), COL_TEXT);
    for (int i = 0; i < 5; i++)
    {
        int v = mon_stat(m, i);
        ui_text(120, 70 + i * 12, sn[i], COL_TEXT);
        ui_text(150, 70 + i * 12, ui_fmt("%d", v), COL_TEXT);
        int w = v * 50 / (m->lv * 2 + 20);
        if (w > 50) w = 50;
        gfx_fill(180, 72 + i * 12, w, 5, RGB565(90, 160, 90));
    }
    uint32_t next = m->lv >= 100 ? 0 : xp_for_level(m->lv + 1) - m->xp;
    ui_text(10, 132, ui_fmt("XP %lu   prochain niveau : %lu", (unsigned long)m->xp, (unsigned long)next), COL_TEXT);
    for (int i = 0; i < 4; i++)
    {
        int y = 150 + i * 26;
        int id = m->mv[i];
        gfx_fill(8, y, 224, 22, RGB565(250, 250, 245));
        gfx_frame(8, y, 224, 22, RGB565(150, 140, 120));
        if (!id)
            continue;
        const move_def_t *mv = &moves[id];
        gfx_fill(12, y + 4, 46, 14, type_color[mv->type]);
        ui_text(14, y + 7, type_name[mv->type], COLOR_WHITE);
        ui_text(64, y + 7, mv->name, COL_TEXT);
        ui_text(176, y + 7, ui_fmt("%d/%d", m->pp[i], mv->pp), COL_TEXT);
    }
    gfx_fill(8, 258, 224, 54, RGB565(250, 250, 245));
    text_wrap(14, 264, 212, 14, s->desc, COL_TEXT);
}

static const mon_t *summary_mon;
static void summary_scene(void) { summary_scene_for(summary_mon); }

static void show_summary(const mon_t *m)
{
    void (*old)(void) = ui_scene;
    summary_mon = m;
    ui_scene = summary_scene;
    for (;;)
    {
        summary_scene();
        ui_frame();
        if (in.a || in.b)
            break;
    }
    ui_scene = old;
}

int party_menu(int mode)
{
    if (S.party_n == 0)
    {
        ui_msg("Vous n'avez pas encore de bestiole.");
        return -1;
    }
    void (*old)(void) = ui_scene;
    ui_scene = party_scene;
    party_mode_cur = mode;
    party_swap = -1;
    if (party_sel >= S.party_n)
        party_sel = 0;
    if (mode == PARTY_SWITCH_BATTLE && S.party[party_sel].hp == 0)
        for (int i = 0; i < S.party_n; i++)
            if (S.party[i].hp > 0)
            {
                party_sel = i;
                break;
            }
    int result = -1;
    for (;;)
    {
        party_scene();
        ui_box(4, 300 - 8, 232, 24);
        const char *hint = mode == PARTY_VIEW ? (party_swap >= 0 ? "Echanger avec qui ?" : "A : choisir   B : retour")
                         : mode == PARTY_ITEM ? "Sur quelle bestiole ?" : "Quelle bestiole envoyer ?";
        ui_text(14, 300, hint, COL_TEXT);
        ui_frame();
        if (in.dir == DIR_UP) { party_sel = (party_sel + S.party_n - 1) % S.party_n; buzzer_play(SND_MOVE); }
        if (in.dir == DIR_DOWN) { party_sel = (party_sel + 1) % S.party_n; buzzer_play(SND_MOVE); }
        if (in.b)
        {
            buzzer_play(SND_BACK);
            if (party_swap >= 0) { party_swap = -1; continue; }
            break;
        }
        if (!in.a)
            continue;
        buzzer_play(SND_SELECT);
        if (mode != PARTY_VIEW)
        {
            result = party_sel;
            break;
        }
        if (party_swap >= 0)
        {
            mon_t t = S.party[party_swap];
            S.party[party_swap] = S.party[party_sel];
            S.party[party_sel] = t;
            party_swap = -1;
            continue;
        }
        static const char *const opts[] = { "RESUME", "ORDRE", "RETOUR" };
        int c = ui_menu(150, 150, 86, opts, 3, 0);
        if (c == 0)
            show_summary(&S.party[party_sel]);
        else if (c == 1)
            party_swap = party_sel;
    }
    ui_scene = old;
    return result;
}

/* ---- Sac ----------------------------------------------------------------- */

static void bag_scene(void)
{
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(220, 150, 80), RGB565(150, 90, 50));
    gfx_text(10, 8, "SAC", 2, COLOR_WHITE, RGB565(255, 230, 200), RGB565(80, 40, 20));
    ui_text(150, 14, ui_fmt("%lu P", (unsigned long)S.money), COLOR_WHITE);
}

int bag_menu(bool in_battle)
{
    void (*old)(void) = ui_scene;
    ui_scene = bag_scene;
    static int start = 0;
    int chosen = 0;
    for (;;)
    {
        const char *opts[IT_COUNT];
        uint8_t ids[IT_COUNT];
        int n = 0;
        for (int i = 1; i < IT_COUNT; i++)
            if (S.bag[i])
            {
                ids[n] = i;
                if (items[i].kind == IK_KEY)
                    snprintf(names[n], NAMES_W, "%s", items[i].name);
                else
                    snprintf(names[n], NAMES_W, "%s x%d", items[i].name, S.bag[i]);
                opts[n] = names[n];
                n++;
            }
        if (n == 0)
        {
            ui_msg("Le sac est vide.");
            break;
        }
        int k = ui_menu(10, 36, 220, opts, n, start < n ? start : 0);
        if (k < 0)
            break;
        start = k;
        int it = ids[k];
        const item_def_t *d = &items[it];
        if (in_battle)
        {
            if (d->kind == IK_BALL || d->kind == IK_HEAL || d->kind == IK_CURE || d->kind == IK_REVIVE || d->kind == IK_PP)
            {
                chosen = it;
                break;
            }
            ui_msg("Ce n'est pas le moment d'utiliser ca !");
            continue;
        }
        ui_msg("%s", d->desc);
        switch (d->kind)
        {
            case IK_HEAL: case IK_CURE: case IK_REVIVE: case IK_PP: case IK_LEVEL: case IK_STONE:
            {
                int t = party_menu(PARTY_ITEM);
                ui_scene = bag_scene;
                if (t >= 0)
                    item_use_on(it, &S.party[t], false);
                break;
            }
            case IK_REPEL:
                S.repel = d->arg;
                S.bag[it]--;
                ui_msg("Le parfum se repand. Les bestioles sauvages vont fuir !");
                break;
            case IK_ESCAPE:
                if (M->theme == TH_INDOOR)
                {
                    ui_msg("Ca ne marche pas a l'interieur.");
                    break;
                }
                if (ui_yesno("Retourner a la derniere auberge ?"))
                {
                    S.bag[it]--;
                    chosen = -1;   /* traité par l'appelant */
                    ui_scene = old;
                    return -1;
                }
                break;
            case IK_BALL:
                ui_msg("A utiliser pendant un combat contre une bestiole sauvage.");
                break;
            default:
                break;
        }
    }
    ui_scene = old;
    return chosen;
}

/* ---- Carnet (bestiaire) -------------------------------------------------- */

static int dex_sel;

static void dex_detail_scene(void)
{
    int sp = dex_sel;
    const species_t *s = &species[sp];
    bool caught = bit_get(S.caught, sp);
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(200, 60, 60), RGB565(120, 30, 40));
    gfx_fill(8, 8, 224, 304, RGB565(245, 240, 225));
    gfx_text(16, 14, ui_fmt("%03d %s", sp, s->name), 2, COL_TEXT, COL_TEXT, GFX_NONE);
    gfx_shadow(120, 150, 50, 10, 10);
    mon_draw(sp, 0, 120, 150, 120, 0, RGB565(20, 20, 30), caught ? 0 : 32);
    gfx_fill(30, 160, 80, 14, type_color[s->type1]);
    ui_text(36, 163, type_name[s->type1], COLOR_WHITE);
    if (s->type2 != T_NONE && s->type2 != s->type1)
    {
        gfx_fill(130, 160, 80, 14, type_color[s->type2]);
        ui_text(136, 163, type_name[s->type2], COLOR_WHITE);
    }
    if (caught)
    {
        static const char *const sn[] = { "PV", "ATQ", "DEF", "ATS", "DFS", "VIT" };
        const uint8_t v[6] = { s->hp, s->atk, s->def, s->ats, s->dfs, s->vit };
        for (int i = 0; i < 6; i++)
        {
            ui_text(20, 186 + i * 12, sn[i], COL_TEXT);
            gfx_fill(56, 188 + i * 12, v[i] * 150 / 140, 6, RGB565(80, 150, 230));
        }
        int nl = text_wrap(20, 262, 204, 13, s->desc, COL_TEXT);
        if (s->evo_to)
            ui_text(20, 264 + nl * 13, ui_fmt("Evolue en %s au niveau %d.", species[s->evo_to].name, s->evo_level), COL_TEXT_DIM);
    }
    else
        ui_text(20, 200, "Pas encore attrape.", COL_TEXT_DIM);
}

static void dex_menu(void)
{
    void (*old)(void) = ui_scene;
    const char *opts[SP_COUNT];
    for (int i = 1; i < SP_COUNT; i++)
    {
        const char *nm = bit_get(S.seen, i) ? species[i].name : "???";
        snprintf(names[i], NAMES_W, "%03d %s%s", i, nm, bit_get(S.caught, i) ? "  *" : "");
        opts[i - 1] = names[i];
    }
    ui_scene = bag_scene;
    int start = 0;
    for (;;)
    {
        ui_msg_timed(1, "Vus : %d   Attrapes : %d", dex_count(S.seen), dex_count(S.caught));
        int k = ui_menu(10, 10, 220, opts, SP_COUNT - 1, start);
        if (k < 0)
            break;
        start = k;
        if (!bit_get(S.seen, k + 1))
        {
            ui_msg("Bestiole jamais vue.");
            continue;
        }
        dex_sel = k + 1;
        ui_scene = dex_detail_scene;
        for (;;)
        {
            dex_detail_scene();
            ui_frame();
            if (in.a || in.b)
                break;
        }
        ui_scene = bag_scene;
    }
    ui_scene = old;
}

/* ---- Profil -------------------------------------------------------------- */

static const char *const badge_name[8];   /* définis avec les événements */

static void profile_scene(void)
{
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(80, 160, 120), RGB565(40, 100, 80));
    gfx_fill(10, 20, 220, 280, RGB565(245, 245, 235));
    gfx_frame(10, 20, 220, 280, RGB565(40, 80, 60));
    gfx_text(22, 30, "CARTE DRESSEUR", 1, COL_TEXT, COL_TEXT, GFX_NONE);
    art_person_big(S.look, 184, 26, 2);
    ui_text(22, 54, ui_fmt("Nom : %s", PLAYER_NAME), COL_TEXT);
    ui_text(22, 70, ui_fmt("Argent : %lu P", (unsigned long)S.money), COL_TEXT);
    ui_text(22, 86, ui_fmt("Carnet : %d vus, %d attrapes", dex_count(S.seen), dex_count(S.caught)), COL_TEXT);
    uint32_t t = S.seconds;
    ui_text(22, 102, ui_fmt("Temps de jeu : %luh%02lu", (unsigned long)(t / 3600), (unsigned long)(t / 60 % 60)), COL_TEXT);
    ui_text(22, 130, "ECUSSONS", COL_TEXT);
    for (int i = 0; i < 8; i++)
    {
        int x = 26 + (i % 4) * 50, y = 146 + (i / 4) * 50;
        gfx_fill(x - 2, y - 2, 40, 40, RGB565(220, 220, 210));
        if ((S.badges >> i) & 1)
            art_badge(i, x + 10, y + 6);
        ui_text(x + 18 - ui_text_w(badge_name[i]) / 2, y + 30, badge_name[i], (S.badges >> i) & 1 ? COL_TEXT : COL_TEXT_DIM);
    }
    if (flag_get(F_CHAMPION))
        gfx_text_center(120, 262, "CHAMPION DU VAL D'AMBRE", 1, RGB565(200, 140, 20), RGB565(160, 90, 10), GFX_NONE);
}

static void show_profile(void)
{
    void (*old)(void) = ui_scene;
    ui_scene = profile_scene;
    for (;;)
    {
        profile_scene();
        ui_frame();
        if (in.a || in.b)
            break;
    }
    ui_scene = old;
}

/* ---- Boutique et pension ------------------------------------------------- */

static void shop(void)
{
    static const char *const top[] = { "ACHETER", "VENDRE", "AU REVOIR" };
    ui_msg("Bienvenue ! Que puis-je pour vous ?");
    for (;;)
    {
        int c = ui_menu_caption(ui_fmt("Votre argent : %lu P", (unsigned long)S.money), 130, 150, 106, top, 3, 0);
        if (c == 0)
        {
            const char *opts[IT_COUNT];
            uint8_t ids[IT_COUNT];
            int n = 0;
            for (int i = 1; i < IT_KEY_FIRST; i++)
                if (items[i].price && items[i].badges <= badge_count())
                {
                    snprintf(names[n], NAMES_W, "%-14s %u P", items[i].name, items[i].price);
                    opts[n] = names[n];
                    ids[n++] = i;
                }
            int sel = 0;
            for (;;)
            {
                int k = ui_menu(10, 20, 220, opts, n, sel);
                if (k < 0)
                    break;
                sel = k;
                int it = ids[k];
                int maxq = (int)(S.money / items[it].price);
                if (maxq > 99 - S.bag[it]) maxq = 99 - S.bag[it];
                if (maxq <= 0)
                {
                    ui_msg("Vous n'avez pas assez d'argent.");
                    continue;
                }
                ui_msg_timed(1, "%s : %s", items[it].name, items[it].desc);
                int q = ui_quantity(maxq, items[it].price);
                if (!q)
                    continue;
                S.money -= (uint32_t)q * items[it].price;
                bag_add(it, q);
                sfx(SFX_ITEM);
                ui_msg("Voici %d %s. Merci !", q, items[it].name);
                if (it == IT_BOCAL && q >= 10)
                {
                    bag_add(IT_SUPER_BOCAL, 1);
                    ui_msg("En cadeau, un Super Bocal !");
                }
            }
        }
        else if (c == 1)
        {
            for (;;)
            {
                const char *opts[IT_COUNT];
                uint8_t ids[IT_COUNT];
                int n = 0;
                for (int i = 1; i < IT_KEY_FIRST; i++)
                    if (S.bag[i] && items[i].price)
                    {
                        snprintf(names[n], NAMES_W, "%-14s x%d", items[i].name, S.bag[i]);
                        opts[n] = names[n];
                        ids[n++] = i;
                    }
                if (!n)
                {
                    ui_msg("Vous n'avez rien a vendre.");
                    break;
                }
                int k = ui_menu(10, 20, 220, opts, n, 0);
                if (k < 0)
                    break;
                int it = ids[k];
                int q = ui_quantity(S.bag[it], items[it].price / 2);
                if (!q)
                    continue;
                S.bag[it] -= q;
                S.money += (uint32_t)q * (items[it].price / 2);
                sfx(SFX_ITEM);
            }
        }
        else
            break;
    }
    ui_msg("A bientot !");
}

static void pc_menu(void)
{
    static const char *const top[] = { "DEPOSER", "RETIRER", "QUITTER" };
    ui_msg("%s allume le terminal de la pension.", PLAYER_NAME);
    for (;;)
    {
        int c = ui_menu_caption(ui_fmt("Pension : %d/%d bestioles", S.box_n, BOX_MAX), 130, 150, 106, top, 3, 0);
        if (c == 0)
        {
            if (S.party_n <= 1)
            {
                ui_msg("Il faut garder au moins une bestiole !");
                continue;
            }
            if (S.box_n >= BOX_MAX)
            {
                ui_msg("La pension est pleine.");
                continue;
            }
            int t = party_menu(PARTY_PICK);
            if (t < 0)
                continue;
            int alive = 0;
            for (int i = 0; i < S.party_n; i++)
                if (i != t && S.party[i].hp > 0) alive++;
            if (!alive)
            {
                ui_msg("Il te faut au moins une bestiole en forme !");
                continue;
            }
            S.box[S.box_n++] = S.party[t];
            ui_msg("%s est depose a la pension.", species[S.party[t].sp].name);
            for (int i = t; i < S.party_n - 1; i++)
                S.party[i] = S.party[i + 1];
            S.party_n--;
        }
        else if (c == 1)
        {
            if (!S.box_n)
            {
                ui_msg("La pension est vide.");
                continue;
            }
            const char *opts[BOX_MAX];
            for (int i = 0; i < S.box_n; i++)
            {
                snprintf(names[i], NAMES_W, "%-12s N%d", species[S.box[i].sp].name, S.box[i].lv);
                opts[i] = names[i];
            }
            int k = ui_menu(10, 20, 220, opts, S.box_n, 0);
            if (k < 0)
                continue;
            if (S.party_n >= PARTY_MAX)
            {
                ui_msg("Votre equipe est deja complete.");
                continue;
            }
            mon_heal(&S.box[k]);
            S.party[S.party_n++] = S.box[k];
            ui_msg("%s rejoint votre equipe.", species[S.box[k].sp].name);
            for (int i = k; i < S.box_n - 1; i++)
                S.box[i] = S.box[i + 1];
            S.box_n--;
        }
        else
            break;
    }
}

/* ---- Combats depuis le monde --------------------------------------------- */

static void go_to(int map, int x, int y, int dir);

static void blackout(void)
{
    ui_msg("%s n'a plus de bestiole en forme...", PLAYER_NAME);
    if (!easy_mode())
    {
        uint32_t lost = S.money / 2;
        S.money -= lost;
        if (lost)
            ui_msg("%s perd %lu P dans la panique...", PLAYER_NAME, (unsigned long)lost);
    }
    ui_scene = world_scene;
    ui_fade_out();
    world_heal_party();
    S.surf = 0;
    S.var = S.inn_var;
    go_to(S.inn_map, S.inn_x, S.inn_y, DIR_DOWN);
    ui_msg("Vos bestioles ont ete soignees. Faites plus attention !");
    want_save = true;
}

/* Combat de dresseur ; vrai si gagné */
static bool fight_trainer(int t)
{
    int r = battle_trainer(t);
    ui_scene = world_scene;
    if (r == BR_LOSE && t >= TR_RIVAL_BASE && t < TR_RIVAL_BASE + 3)
    {
        /* premier combat contre Basile : perdre n'a pas de conséquence */
        music_play(M->music);
        ui_msg("%s : Ha ha ! J'ai gagne ! Mon choix etait le meilleur !", RIVAL_NAME);
        world_heal_party();
        return false;
    }
    if (r == BR_LOSE)
    {
        blackout();
        return false;
    }
    beaten_set(t);
    battle_evolutions();
    ui_scene = world_scene;
    music_play(M->music);
    want_save = true;
    return true;
}

static void fight_wild(int sp, int lv)
{
    int r = battle_wild(sp, lv, false);
    ui_scene = world_scene;
    if (r == BR_LOSE)
    {
        blackout();
        return;
    }
    if (r == BR_WIN || r == BR_CATCH)
        battle_evolutions();
    ui_scene = world_scene;
    music_play(M->music);
    if (r == BR_CATCH)
        want_save = true;
}

/* ---- Téléportations ------------------------------------------------------ */

static void go_to(int map, int x, int y, int dir)
{
    load_map(map);
    px = x;
    py = y;
    offx = offy = 0;
    S.dir = dir;
    hop = 0;
    sliding = false;
    if (S.surf && tile_at(px, py) != '~')
        S.surf = 0;
}

static void do_warp(const warp_t *w)
{
    sfx(SFX_DOOR);
    ui_fade_out();
    int dest = w->dest, x = w->dx, y = w->dy;
    if (dest == MAP_RETURN)
    {
        dest = S.ret_map;
        x = S.ret_x;
        y = S.ret_y;
        S.var = 0;
        go_to(dest, x, y, DIR_DOWN);
    }
    else
    {
        int var = w->var;
        if (var == 0xFF) var = S.var + 1;
        else if (var == 0xFE) var = S.var - 1;
        if (dest == MAP_TOUR && (var < 0 || var > 2))
        {
            go_to(S.map, px, py + (S.dir == DIR_UP ? 1 : -1), S.dir);
            return;
        }
        if (dest == MAP_LIGUE && var > 3)
            return;
        /* point de retour : devant la porte d'un lieu extérieur */
        if (maps[S.map].theme != TH_INDOOR && S.map != MAP_TOUR && S.map != MAP_LIGUE)
        {
            S.ret_map = S.map;
            S.ret_x = px;
            S.ret_y = py + 1;
        }
        if (dest == MAP_LIGUE && var == 0 && !flag_get(F_CHAMPION))
        {
            S.flags[F_ELITE1 >> 3] &= ~(1 << (F_ELITE1 & 7));
            S.flags[F_ELITE2 >> 3] &= ~(1 << (F_ELITE2 & 7));
            S.flags[F_ELITE3 >> 3] &= ~(1 << (F_ELITE3 & 7));
        }
        S.var = var;
        go_to(dest, x, y, (maps[dest].theme == TH_INDOOR || dest == MAP_LIGUE || dest == MAP_TOUR) ? DIR_UP : DIR_DOWN);
    }
    want_save = true;
}

static const warp_t *warp_at(int x, int y)
{
    for (int i = 0; i < M->n_warps; i++)
        if (M->warps[i].x == x && M->warps[i].y == y)
            return &M->warps[i];
    return NULL;
}

/* ---- Événements ---------------------------------------------------------- */

static const char *const badge_name[8] = { "Galet", "Vague", "Dynamo", "Givre", "Braise", "Plume", "Nuit", "Astre" };
static const char *const master_intro[8] = {
    "Je suis Brique, maitre du dojo de Roche ! Mes bestioles sont dures comme la pierre !",
    "Je suis Neree, maitresse du dojo d'Eau. Laisse-toi emporter par la vague !",
    "Je suis Ferrand ! Mes bestioles de foudre vont te secouer !",
    "Je suis Hiverne. Le froid de la montagne va te figer sur place.",
    "Je suis Ardent ! Mon feu ne s'eteint jamais !",
    "Je suis Brise, maitresse du ciel. Peux-tu suivre le vent ?",
    "Je suis Corbin. L'ombre est ma demeure. Entre, si tu l'oses.",
    "Je suis Sibylle. J'ai vu ce combat dans mes reves... Montre-moi ta force.",
};
static const char *const dojo_hint[8] = {
    "Le Maitre Brique utilise la roche. L'eau, la plante et le metal sont efficaces !",
    "La Maitresse Neree utilise l'eau. Essaie la plante ou la foudre !",
    "Le Maitre Ferrand utilise la foudre. La roche ne craint rien de ses eclairs !",
    "La Maitresse Hiverne utilise la glace. Le feu, la roche et le metal la font fondre !",
    "Le Maitre Ardent utilise le feu. L'eau et la roche l'eteignent !",
    "La Maitresse Brise utilise le vent. La foudre, la glace et la roche la font tomber !",
    "Le Maitre Corbin utilise l'ombre. Les insectes et l'esprit... non, surtout les insectes !",
    "La Maitresse Sibylle utilise l'esprit. L'ombre et les insectes la troublent !",
};

static void rival_battle(int idx, const char *before)
{
    music_play(MUS_TRAINER);
    ui_msg("%s : %s", RIVAL_NAME, before);
    fight_trainer(TR_RIVAL_BASE + idx * 3 + S.starter);
}

static void credits(void);

static void starter_event(int i)
{
    static const uint8_t st[3] = { SP_BRINDILLE, SP_BRAISOU, SP_GOUTTIN };
    int sp = st[i];
    void (*old)(void) = ui_scene;
    dex_sel = sp;
    bit_set(S.seen, sp);
    ui_msg("C'est un bocal avec %s, une bestiole de type %s.", species[sp].name, type_name[species[sp].type1]);
    ui_scene = dex_detail_scene;
    bool yes = ui_yesno("Choisir %s ?", species[sp].name);
    ui_scene = old;
    if (!yes)
        return;
    give_mon(sp, 5);
    S.starter = i;
    flag_set(F_STARTER);
    refresh_npcs();
    sfx(SFX_ITEM);
    ui_msg("%s recoit %s !", PLAYER_NAME, species[sp].name);
    ui_msg("Pr. Tilleul : Excellent choix ! Prends-en bien soin.");
    static const uint8_t rival_sp[3] = { SP_BRAISOU, SP_GOUTTIN, SP_BRINDILLE };
    ui_msg("%s : Alors moi, je prends %s ! Il est plus fort que le tien !", RIVAL_NAME, species[rival_sp[i]].name);
    rival_battle(0, "On teste nos bestioles ? Allez, combat !");
    flag_set(F_RIVAL1);
    refresh_npcs();
    world_heal_party();
    ui_scene = world_scene;
    music_play(M->music);
    ui_msg("%s : Je vais devenir le meilleur dresseur du Val d'Ambre ! A plus !", RIVAL_NAME);
    ui_msg("Pr. Tilleul : Tiens, prends ces bocaux. Lance-les sur les bestioles sauvages affaiblies !");
    receive_item(IT_BOCAL, 5);
    receive_item(IT_TISANE, 3);
    flag_set(F_BOCAUX);
    ui_msg("Pr. Tilleul : Remplis le Carnet avec toutes les bestioles du Val d'Ambre ! Et va defier les huit dojos !");
    S.inn_map = MAP_BOURG; S.inn_x = 4; S.inn_y = 5; S.inn_var = 0;
    want_save = true;
}

static void house_event(void)
{
    switch (S.var)
    {
        case 1:
            if (!flag_get(F_GALET_GIFT))
            {
                ui_msg("Je ne peux plus m'occuper de mon Lapinou... Tu veux bien le prendre ?");
                if (ui_yesno("Prendre Lapinou ?"))
                {
                    if (give_mon(SP_LAPINOU, 10))
                    {
                        flag_set(F_GALET_GIFT);
                        sfx(SFX_ITEM);
                        ui_msg("%s recoit Lapinou !", PLAYER_NAME);
                    }
                }
                return;
            }
            ui_msg("Prends bien soin de Lapinou !");
            return;
        case 3:
            if (!flag_get(F_GIFT_FOSSIL))
            {
                ui_msg("Mon fils a ranime un fossile ! C'est une bestiole d'avant. Elle sera mieux avec toi.");
                if (give_mon(SP_FOSSILIX, 20))
                {
                    flag_set(F_GIFT_FOSSIL);
                    sfx(SFX_ITEM);
                    ui_msg("%s recoit Fossilix !", PLAYER_NAME);
                }
                return;
            }
            break;
        case 4:
            if (!flag_get(F_BOUEE))
            {
                if (badge_count() >= 4)
                {
                    ui_msg("Tu as battu la Maitresse Hiverne ? Alors tu merites ma vieille bouee !");
                    receive_item(IT_BOUEE, 1);
                    flag_set(F_BOUEE);
                    ui_msg("Mets-toi face a l'eau et appuie sur A pour nager.");
                }
                else
                    ui_msg("Je donnerai ma bouee a qui aura l'Ecusson Givre du dojo.");
                return;
            }
            break;
        case 6:
            if (!flag_get(F_GIFT_EGG))
            {
                ui_msg("J'ai trouve ce petit dragon dans les nuages. Il veut voyager !");
                if (give_mon(SP_DRAKELET, 25))
                {
                    flag_set(F_GIFT_EGG);
                    sfx(SFX_ITEM);
                    ui_msg("%s recoit Drakelet !", PLAYER_NAME);
                }
                return;
            }
            break;
    }
    ui_msg("%s", house_text[S.var < nb_house_text ? S.var : 0]);
}

static void event(npc_t *n)
{
    int ev = n->d->arg;
    switch (ev)
    {
        case EV_STARTER0: case EV_STARTER1: case EV_STARTER2:
            if (!flag_get(F_STARTER))
                starter_event(ev - EV_STARTER0);
            break;
        case EV_PROF:
            if (!flag_get(F_STARTER))
            {
                ui_msg("Pr. Tilleul : Ah, %s ! Te voila enfin. Le monde est plein de bestioles !", PLAYER_NAME);
                ui_msg("Pr. Tilleul : Choisis l'un de ces trois bocaux. Ce sera ton premier compagnon !");
                break;
            }
            {
                int seen = dex_count(S.seen), caught = dex_count(S.caught);
                ui_msg("Pr. Tilleul : Ton Carnet contient %d bestioles vues et %d attrapees.", seen, caught);
                if (caught >= 40 && !flag_get(F_DEX_PRIZE))
                {
                    ui_msg("Pr. Tilleul : Quarante ! Formidable ! Prends ce tresor.");
                    receive_item(IT_BOCAL_DORE, 1);
                    flag_set(F_DEX_PRIZE);
                }
                else if (caught >= SP_COUNT - 1)
                    ui_msg("Pr. Tilleul : Toutes ! Tu es le plus grand expert des bestioles !");
                else
                    ui_msg(caught < 10 ? "Pr. Tilleul : C'est un bon debut. Continue !" :
                           caught < 40 ? "Pr. Tilleul : Pas mal du tout ! Attrapes-en quarante et je te recompense."
                                       : "Pr. Tilleul : Impressionnant. Il en reste encore a trouver !");
            }
            break;
        case EV_RIVAL_LAB:
            ui_msg("%s : Le professeur m'a dit d'attendre. Vas-y, choisis en premier... je prendrai le meilleur !", RIVAL_NAME);
            break;
        case EV_MOM:
            if (!flag_get(F_STARTER))
            {
                ui_msg("Maman : Le Pr. Tilleul te cherchait ! Son labo est au milieu du village.");
                break;
            }
            ui_msg("Maman : Tu as l'air fatigue. Repose-toi un peu !");
            world_heal_party();
            music_play(MUS_NONE);
            sfx(SFX_HEAL);
            ui_wait_frames(90);
            music_play(M->music);
            ui_msg("Maman : Voila, tes bestioles sont en pleine forme. Fais attention a toi !");
            S.inn_map = MAP_BOURG; S.inn_x = 4; S.inn_y = 5; S.inn_var = 0;
            want_save = true;
            break;
        case EV_BOIS_CHEF:
            music_play(MUS_VILLAIN);
            ui_msg("Grimaud : Les Rodeurs prennent toutes les bestioles de ce bois ! Tu veux nous en empecher ?");
            if (fight_trainer(TR_BOSS_BASE + 0))
            {
                ui_msg("Grimaud : Grr... On s'en va ! Mais on se reverra !");
                flag_set(F_BOIS_RODEURS);
                refresh_npcs();
                ui_msg("Un garde forestier accourt : Merci ! Tu as sauve le bois. Prends cette hachette.");
                receive_item(IT_HACHETTE, 1);
                flag_set(F_HACHETTE);
                ui_msg("Elle coupe les petits arbustes. Mets-toi devant et appuie sur A.");
            }
            break;
        case EV_LANTERNE:
            if (badge_count() >= 1)
            {
                ui_msg("Tu as l'Ecusson Galet ! La Grotte Echo, au nord de Port-Ruisseau, est tres sombre. Prends ca.");
                receive_item(IT_LANTERNE, 1);
                flag_set(F_LANTERNE);
                refresh_npcs();
            }
            else
                ui_msg("J'ai une lanterne pour les dresseurs qui ont l'Ecusson Galet du dojo d'ici.");
            break;
        case EV_DOJO_HINT:
            ui_msg("Bienvenue au dojo de %s ! %s", dojo_town[S.var & 7], dojo_hint[S.var & 7]);
            break;
        case EV_VOLCAN_CHEF:
            music_play(MUS_VILLAIN);
            ui_msg("Grimaud : Encore toi ! Morgane veut la Pierre de Feu, et rien ne nous arretera !");
            if (fight_trainer(TR_BOSS_BASE + 1))
            {
                ui_msg("Grimaud : Je file prevenir Morgane a la Tour Sombre !");
                flag_set(F_VOLCAN_RODEURS);
                refresh_npcs();
                ui_msg("Les gardes d'Ile-Braise vont rouvrir la route du nord.");
                receive_item(IT_BONBON, 1);
            }
            break;
        case EV_MORGANE:
            music_play(MUS_VILLAIN);
            ui_msg("Morgane : Alors c'est toi qui deranges les Rodeurs ? Avec les bestioles legendaires, nous dominerons le Val d'Ambre !");
            if (fight_trainer(TR_BOSS_BASE + 2))
            {
                ui_msg("Morgane : Impossible... Les Rodeurs se retirent. Pour cette fois.");
                flag_set(F_TOUR_DONE);
                refresh_npcs();
                ui_msg("Une presence etrange emplit la tour...");
            }
            break;
        case EV_PORT_GIFT:
            ui_msg("Tu pars a l'aventure ? Tiens, des bocaux de pecheur, bien solides !");
            receive_item(IT_SUPER_BOCAL, 3);
            flag_set(F_PORT_GIFT);
            refresh_npcs();
            break;
        case EV_BRAISE_GUARD:
            ui_msg("Garde : Des Rodeurs se cachent dans le volcan au sud. Personne ne passe tant qu'ils sont la !");
            break;
        case EV_BRUME_GUARD:
            ui_msg("Le Maitre Corbin ne recoit personne tant que les Rodeurs occupent la Tour Sombre.");
            break;
        case EV_LIGUE_GUARD:
            ui_msg("Garde : Seuls les dresseurs qui ont les huit ecussons peuvent franchir le Col des Braves. Tu en as %d.", badge_count());
            break;
        case EV_PASSE:
            if (badge_count() >= 8)
            {
                ui_msg("Garde : Huit ecussons ! Voici ton Passe Ligue. Bonne chance !");
                receive_item(IT_PASSE, 1);
                flag_set(F_PASSE);
                refresh_npcs();
            }
            else
                ui_msg("Garde : Il faut les huit ecussons.");
            break;
        default:
            if (n->d->text)
                ui_msg("%s", n->d->text);
            break;
    }
}

static void master(npc_t *n)
{
    if (S.map == MAP_LIGUE)
    {
        int v = S.var;
        int t = v < 3 ? TR_ELITE_BASE + v : TR_RIVAL_BASE + 4 * 3 + S.starter;
        if (v < 3)
        {
            static const char *const intro[3] = {
                "Je suis Vesper, de l'Elite. Les ombres vont t'engloutir.",
                "Je suis Titan, de l'Elite. Aucune bestiole n'a jamais fissure mes rochers.",
                "Je suis Aria, de l'Elite. Le vent et la glace sont mes allies.",
            };
            ui_msg("%s", intro[v]);
        }
        else
            ui_msg("%s : Tu es enfin la ! Je suis le Champion de la Ligue. Ce combat decidera qui est le meilleur !", RIVAL_NAME);
        if (fight_trainer(t))
        {
            flag_set(F_ELITE1 + v);
            refresh_npcs();
            if (v == 3)
                credits();
            else
                ui_msg("La salle suivante est ouverte. Avance sur le teleporteur.");
        }
        return;
    }
    int v = S.var & 7;
    int t = TR_MASTER_BASE + v;
    if ((S.badges >> v) & 1)
    {
        ui_msg("Tu as deja l'Ecusson %s. Continue ton voyage, la Ligue t'attend !", badge_name[v]);
        return;
    }
    ui_msg("%s", master_intro[v]);
    if (fight_trainer(t))
    {
        S.badges |= 1 << v;
        sfx(SFX_BADGE);
        ui_msg("%s recoit l'Ecusson %s !", PLAYER_NAME, badge_name[v]);
        static const uint8_t reward[8] = { IT_SUPER_TISANE, IT_SUPER_BOCAL, IT_HUILE, IT_GRANDE_TISANE,
                                           IT_HYPER_BOCAL, IT_ELIXIR, IT_GRANDE_PLUME, IT_BONBON };
        receive_item(reward[v], 2);
        if (v == 0)
            ui_msg("Avec cet ecusson, la boutique te vendra de meilleurs objets. Et un savant de la ville t'attend !");
    }
}

static void trainer_talk(npc_t *n)
{
    int t = npc_trainer_id(n->d);
    if (beaten_get(t))
    {
        ui_msg("%s", trainers[t].lose);
        return;
    }
    music_play(MUS_TRAINER);
    if (n->d->text)
        ui_msg("%s", n->d->text);
    fight_trainer(t);
}

static void face_player(npc_t *n)
{
    if (n->d->flags & NPCF_STILL)
        return;
    if (px < n->x) n->dir = DIR_LEFT;
    else if (px > n->x) n->dir = DIR_RIGHT;
    else if (py < n->y) n->dir = DIR_UP;
    else n->dir = DIR_DOWN;
}

static void nurse(void)
{
    ui_msg("Bienvenue a l'auberge ! On soigne vos bestioles gratuitement.");
    if (!ui_yesno("Voulez-vous soigner vos bestioles ?"))
    {
        ui_msg("A bientot !");
        return;
    }
    music_play(MUS_NONE);
    sfx(SFX_HEAL);
    ui_wait_frames(100);
    world_heal_party();
    music_play(M->music);
    ui_msg("Vos bestioles sont en pleine forme ! A bientot !");
    S.inn_map = S.ret_map;
    S.inn_x = S.ret_x;
    S.inn_y = S.ret_y;
    S.inn_var = 0;
    want_save = true;
}

static void legend(npc_t *n)
{
    int sp = n->d->arg;
    ui_msg("Grrrooaaar !");
    int r = battle_wild(sp, sp == SP_AURORAX ? 60 : 50, true);
    ui_scene = world_scene;
    if (r == BR_LOSE)
    {
        blackout();
        return;
    }
    battle_evolutions();
    ui_scene = world_scene;
    music_play(M->music);
    if (r == BR_CATCH || r == BR_WIN)
    {
        flag_set(n->d->hide_flag);
        refresh_npcs();
        if (r == BR_WIN)
            ui_msg("%s a disparu...", species[sp].name);
        want_save = true;
    }
}

static void interact_npc(npc_t *n)
{
    face_player(n);
    switch (n->d->kind)
    {
        case NK_TALK: case NK_GUARD: case NK_SIGN:
            if (n->d->text) ui_msg("%s", n->d->text);
            break;
        case NK_TRAINER: trainer_talk(n); break;
        case NK_ITEM:
        {
            int it = n->d->arg;
            sfx(SFX_ITEM);
            bag_add(it, 1);
            flag_set(n->d->hide_flag);
            n->visible = false;
            ui_msg("%s trouve %s !", PLAYER_NAME, items[it].name);
            if (items[it].kind == IK_KEY)
                ui_msg("%s", items[it].desc);
            break;
        }
        case NK_NURSE: nurse(); break;
        case NK_SHOP: shop(); break;
        case NK_EVENT: event(n); break;
        case NK_MASTER: master(n); break;
        case NK_LEGEND: legend(n); break;
        case NK_HOUSE: house_event(); break;
    }
}

static void interact(void)
{
    int fx = px + dir_dx[S.dir], fy = py + dir_dy[S.dir];
    npc_t *n = npc_at(fx, fy);
    char t = tile_at(fx, fy);
    if (!n && t == 'd')
        n = npc_at(fx + dir_dx[S.dir], fy + dir_dy[S.dir]);
    if (n)
    {
        interact_npc(n);
        return;
    }
    switch (t)
    {
        case 't':
            if (S.bag[IT_HACHETTE])
            {
                if (ui_yesno("Un arbuste bloque le passage. Le couper avec la Hachette ?"))
                {
                    sfx(SFX_HIT);
                    set_tile(fx, fy, '.');
                }
            }
            else
                ui_msg("Un arbuste bloque le passage. Il faudrait le couper.");
            break;
        case 'R':
            if (S.bag[IT_PIOCHE])
            {
                if (ui_yesno("Une roche fendue. La briser avec la Pioche ?"))
                {
                    sfx(SFX_SUPER);
                    set_tile(fx, fy, 'G');
                }
            }
            else
                ui_msg("Une roche fendue. Un bon coup de pioche la briserait.");
            break;
        case '~':
            if (S.surf)
                break;
            if (S.bag[IT_BOUEE])
            {
                if (ui_yesno("L'eau est calme. Nager avec la Bouee ?") && !npc_at(fx, fy))
                {
                    S.surf = 1;
                    px = fx;
                    py = fy;
                }
            }
            else
                ui_msg("L'eau est profonde. Il faudrait une bouee pour nager.");
            break;
        case 'Q':
            pc_menu();
            break;
        case 'k':
            ui_msg("Des livres sur les bestioles. \"Les types et leurs faiblesses\", \"Elever un Gluon\"...");
            break;
        case 'h':
            ui_msg("Un lit bien moelleux.");
            break;
        default:
            break;
    }
}

/* ---- Regard des dresseurs ------------------------------------------------ */

static void walk_npc_to(npc_t *n, int tx, int ty)
{
    while (n->x != tx || n->y != ty)
    {
        int dx = tx > n->x ? 1 : tx < n->x ? -1 : 0, dy = ty > n->y ? 1 : ty < n->y ? -1 : 0;
        for (int s = 0; s < 8; s++)
        {
            n->mx = (int8_t)(dx * s * 2);
            n->my = (int8_t)(dy * s * 2);
            world_scene();
            ui_frame();
        }
        n->x += dx;
        n->y += dy;
        n->mx = n->my = 0;
    }
}

static bool check_trainers(void)
{
    for (int i = 0; i < nnpc; i++)
    {
        npc_t *n = &npcs[i];
        if (!n->visible || n->d->kind != NK_TRAINER || !n->d->sight)
            continue;
        if (beaten_get(npc_trainer_id(n->d)))
            continue;
        int dx = dir_dx[n->dir], dy = dir_dy[n->dir];
        for (int k = 1; k <= n->d->sight; k++)
        {
            int x = n->x + dx * k, y = n->y + dy * k;
            if (x == px && y == py)
            {
                /* repéré ! */
                music_play(MUS_TRAINER);
                for (int f = 0; f < 30; f++)
                {
                    world_scene();
                    int bx = n->x * TILE - cam_x + 4, by = n->y * TILE - cam_y - 22;
                    gfx_fill(bx, by, 9, 12, COLOR_WHITE);
                    gfx_frame(bx, by, 9, 12, COLOR_BLACK);
                    gfx_fill(bx + 3, by + 2, 3, 6, COL_SEL);
                    gfx_fill(bx + 3, by + 9, 3, 2, COL_SEL);
                    ui_frame();
                }
                walk_npc_to(n, px - dx, py - dy);
                S.dir = n->dir == DIR_UP ? DIR_DOWN : n->dir == DIR_DOWN ? DIR_UP : n->dir == DIR_LEFT ? DIR_RIGHT : DIR_LEFT;
                trainer_talk(n);
                return true;
            }
            if (tile_solid(tile_at(x, y)) || npc_at(x, y))
                break;
        }
    }
    return false;
}

/* ---- Rencontres et événements de pas ------------------------------------- */

static bool encounter_tile(char t)
{
    if (t == ',')
        return true;
    if (M->theme == TH_CAVE || M->theme == TH_VOLCANO || M->theme == TH_TOWER || S.map == MAP_GIVRE)
        return t == 'c' || t == 'v' || t == 'K' || t == '*' || t == 'G' || t == 'i';
    return false;
}

static bool check_encounter(void)
{
    char t = tile_at(px, py);
    const enc_t *tab = NULL;
    int n = 0, chance = 0;
    if (S.surf && t == '~' && M->n_water)
    {
        tab = M->water; n = M->n_water; chance = 12;
    }
    else if (!S.surf && M->n_grass && encounter_tile(t))
    {
        tab = M->grass; n = M->n_grass; chance = t == ',' ? 9 : 14;
    }
    if (!tab)
        return false;
    if (S.repel)
    {
        if (--S.repel == 0)
            ui_msg("Le parfum s'est dissipe.");
        return false;
    }
    if (rnd_n(chance) != 0)
        return false;
    int total = 0;
    for (int i = 0; i < n; i++)
        total += tab[i].weight;
    int r = rnd_n(total);
    const enc_t *e = tab;
    for (int i = 0; i < n; i++)
    {
        if (r < tab[i].weight) { e = &tab[i]; break; }
        r -= tab[i].weight;
    }
    int lv = e->lo + rnd_n(e->hi - e->lo + 1);
    if (easy_mode() && lv > 2)
        lv--;
    fight_wild(e->sp, lv);
    return true;
}

static void step_events(void)
{
    if (S.map == MAP_PORT && py <= 1 && badge_count() >= 2 && !flag_get(F_RIVAL2) && S.party_n)
    {
        rival_battle(1, "He ! Tu as deja deux ecussons ? Moi aussi ! Voyons qui a le plus progresse !");
        flag_set(F_RIVAL2);
        ui_msg("%s : On se retrouvera plus loin. Je file !", RIVAL_NAME);
    }
    if (S.map == MAP_FORGE && py <= 1 && badge_count() >= 3 && !flag_get(F_RIVAL3))
    {
        rival_battle(2, "Toi ici ! J'ai entraine mes bestioles sans relache. Prepare-toi !");
        flag_set(F_RIVAL3);
        ui_msg("%s : Le Mont Givre est droit devant. On fait la course ?", RIVAL_NAME);
    }
    if (S.map == MAP_VICTOIRE && py >= 19 && !flag_get(F_RIVAL4))
    {
        rival_battle(3, "Huit ecussons, hein ? Avant la Ligue, il faudra passer par moi !");
        flag_set(F_RIVAL4);
        ui_msg("%s : Je t'attendrai au sommet. Ne me decois pas !", RIVAL_NAME);
    }
}

/* Bord de la carte franchi : carte voisine */
static bool try_edge(int nx, int ny, int dir)
{
    int conn = M->conn[dir];
    if (conn < 0)
        return false;
    const map_t *dm = &maps[conn];
    int off = M->conn_off[dir];
    int tx, ty;
    if (dir == DIR_UP)        { tx = nx + off; ty = dm->h - 1; }
    else if (dir == DIR_DOWN) { tx = nx + off; ty = 0; }
    else if (dir == DIR_LEFT) { tx = dm->w - 1; ty = ny + off; }
    else                      { tx = 0; ty = ny + off; }
    if (tx < 0 || ty < 0 || tx >= dm->w || ty >= dm->h)
        return false;
    char t = dm->rows[ty * (dm->w + 1) + tx];
    if (tile_solid(t) && !(S.surf && t == '~'))
        return false;
    if (S.map == MAP_BOURG && dir == DIR_UP && !flag_get(F_STARTER))
    {
        ui_msg("Pr. Tilleul (au loin) : Attends ! Ne va pas dans les hautes herbes sans bestiole ! Viens a mon labo !");
        return true;   /* bloqué, mais géré */
    }
    go_to(conn, tx, ty, dir);
    want_save = true;
    return true;
}

/* ---- Déplacement --------------------------------------------------------- */

static bool can_enter(int x, int y, int dir)
{
    char t = tile_at(x, y);
    if (npc_at(x, y))
        return false;
    if (S.surf)
        return t == '~' || !tile_solid(t);
    if (t == 'L')
        return dir == DIR_DOWN;
    return !tile_solid(t);
}

static void animate_step(int dir, int pixels, bool slide)
{
    sliding = slide;
    int moved = 0;
    while (moved < pixels)
    {
        int st = ui_frame();
        int d = st * 2;
        if (d > pixels - moved) d = pixels - moved;
        moved += d;
        offx = dir_dx[dir] * moved;
        offy = dir_dy[dir] * moved;
        if (hop)
            hop = 32 - moved;
        world_scene();
    }
    offx = offy = 0;
    sliding = false;
}

static void do_step(int dir)
{
    int nx = px + dir_dx[dir], ny = py + dir_dy[dir];
    if (nx < 0 || ny < 0 || nx >= mw || ny >= mh)
    {
        if (!try_edge(nx, ny, dir))
            sfx(SFX_BUMP);
        return;
    }
    if (!can_enter(nx, ny, dir))
    {
        sfx(SFX_BUMP);
        ui_wait_frames(8);
        return;
    }
    walk_frame = walk_frame == 1 ? 2 : 1;
    if (tile_at(nx, ny) == 'L')
    {
        /* saut de corniche : deux cases */
        if (!can_enter(nx, ny + 1, DIR_DOWN) || tile_at(nx, ny + 1) == 'L')
            return;
        hop = 32;
        animate_step(DIR_DOWN, 32, false);
        hop = 0;
        py += 2;
    }
    else
    {
        bool on_ice = tile_at(px, py) == 'i' && !S.bag[IT_CRAMPONS];
        animate_step(dir, TILE, on_ice);
        px = nx;
        py = ny;
        if (S.surf && tile_at(px, py) != '~')
            S.surf = 0;
    }
    S.steps++;

    const warp_t *w = warp_at(px, py);
    if (w)
    {
        do_warp(w);
        return;
    }
    step_events();
    if (check_trainers())
        return;
    if (check_encounter())
        return;
    /* glissade */
    while (tile_at(px, py) == 'i' && !S.bag[IT_CRAMPONS])
    {
        int sx = px + dir_dx[dir], sy = py + dir_dy[dir];
        if (sx < 0 || sy < 0 || sx >= mw || sy >= mh || !can_enter(sx, sy, dir))
            break;
        animate_step(dir, TILE, true);
        px = sx;
        py = sy;
    }
}

static void wander_npcs(int steps)
{
    for (int i = 0; i < nnpc; i++)
    {
        npc_t *n = &npcs[i];
        if (!n->visible || !(n->d->flags & NPCF_WANDER))
            continue;
        if (n->timer > steps) { n->timer -= steps; continue; }
        n->timer = 90 + rnd_n(150);
        int d = rnd_n(4);
        n->dir = d;
        int nx = n->x + dir_dx[d], ny = n->y + dir_dy[d];
        if (abs(nx - n->d->x) > 2 || abs(ny - n->d->y) > 2)
            continue;
        if (tile_solid(tile_at(nx, ny)) || npc_at(nx, ny) || (nx == px && ny == py) || warp_at(nx, ny))
            continue;
        n->x = nx;
        n->y = ny;
    }
}

/* ---- Menu principal (B) -------------------------------------------------- */

static bool start_menu(void)
{
    static const char *const opts[] = { "EQUIPE", "SAC", "CARNET", "PROFIL", "SAUVER", "QUITTER" };
    static int sel = 0;
    for (;;)
    {
        int k = ui_menu(140, 8, 96, opts, 6, sel);
        if (k < 0)
            return false;
        sel = k;
        switch (k)
        {
            case 0:
                if (S.party_n) party_menu(PARTY_VIEW);
                break;
            case 1:
                if (bag_menu(false) == -1)
                {
                    ui_fade_out();
                    S.var = S.inn_var;
                    go_to(S.inn_map, S.inn_x, S.inn_y, DIR_DOWN);
                    return false;
                }
                break;
            case 2: dex_menu(); break;
            case 3: show_profile(); break;
            case 4:
                save_write();
                sfx(SFX_ITEM);
                ui_msg("Partie sauvegardee !");
                return false;
            case 5:
                if (ui_yesno("Sauvegarder et revenir au titre ?"))
                {
                    save_write();
                    return true;
                }
                break;
        }
    }
}

/* ---- Fin du jeu ---------------------------------------------------------- */

static uint32_t credits_t0;

static void credits_scene(void)
{
    uint32_t t = ui_ticks - credits_t0;
    gfx_vgradient(0, 0, GFX_W, GFX_H, RGB565(20, 20, 60), RGB565(120, 60, 120));
    for (int i = 0; i < 40; i++)
        gfx_fill((int)((i * 97) % GFX_W), (int)((i * 61 + t / 2) % GFX_H), 2, 2, RGB565(250, 240, 200));
    static const char *const lines[] = {
        "FELICITATIONS !", "", "Vous etes le nouveau", "Champion du Val d'Ambre !", "", "",
        "BESTIOLES", "un jeu pour la GameGirl", "", "Monde, bestioles,", "musique et graphismes", "originaux", "",
        "Moteur de combat inspire", "de PokeCClone (MIT)", "", "Merci d'avoir joue !", "", "",
        "Des bestioles legendaires", "se sont reveillees...", "Le Mont Givre, la Grotte Echo", "et le Sanctuaire celeste", "vous attendent.",
    };
    int n = sizeof lines / sizeof lines[0];
    int y0 = GFX_H - (int)t / 2;
    for (int i = 0; i < n; i++)
    {
        int y = y0 + i * 18;
        if (y > -20 && y < GFX_H)
            gfx_text_center(GFX_W / 2, y, lines[i], i == 0 || i == 6 ? 2 : 1, COLOR_WHITE, RGB565(220, 200, 255), GFX_NONE);
    }
    /* l'équipe défile en bas */
    for (int i = 0; i < S.party_n; i++)
        mon_draw(S.party[i].sp, 0, 20 + i * 40, GFX_H - 4 - (int)((t / 10 + i) % 2), 40, 0, 0, 0);
}

static void credits(void)
{
    flag_set(F_CHAMPION);
    save_write();
    music_play(MUS_TITLE);
    credits_t0 = ui_ticks;
    void (*old)(void) = ui_scene;
    ui_scene = credits_scene;
    while (ui_ticks - credits_t0 < 2 * (GFX_H + 24 * 18 + 40))
    {
        credits_scene();
        ui_frame();
        if (in.a && ui_ticks - credits_t0 > 120)
            break;
    }
    ui_scene = old;
    world_heal_party();
    S.var = 0;
    go_to(MAP_BOURG, 4, 5, DIR_DOWN);
    S.inn_map = MAP_BOURG; S.inn_x = 4; S.inn_y = 5; S.inn_var = 0;
    want_save = true;
    ui_msg("De retour a Bourg-Mousse. Maman doit etre fiere de toi !");
}

/* ---- Boucle -------------------------------------------------------------- */

void world_run(void)
{
    load_map(S.map);
    px = S.x;
    py = S.y;
    ui_scene = world_scene;
    ui_flash(COLOR_BLACK, 2);
    int still = 0;
    for (;;)
    {
        world_scene();
        int st = ui_frame();
        wander_npcs(st);
        if (want_save)
        {
            want_save = false;
            S.x = px; S.y = py;
            save_write();
        }
        if (in.a)
        {
            interact();
            continue;
        }
        if (in.b)
        {
            S.x = px; S.y = py;
            if (start_menu())
                return;
            ui_scene = world_scene;
            continue;
        }
        int d = in.held_dir;
        if (d == DIR_NONE)
        {
            still = 0;
            continue;
        }
        if (d != S.dir)
        {
            S.dir = d;
            still = 0;
            ui_wait_frames(4);
            if (in.held_dir != d)
                continue;
        }
        still++;
        do_step(d);
        S.x = px;
        S.y = py;
    }
}
