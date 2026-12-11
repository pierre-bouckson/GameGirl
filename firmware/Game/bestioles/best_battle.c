/* Bestioles : combats.
 *
 * Moteur inspiré de PokeCClone (Leonardo Tórtoro Pereira, MIT, voir
 * LICENSE-PokeCClone.md) : attaques physiques / spéciales / de statut,
 * cible soi ou adversaire, effet avec une chance, paliers de stats
 * (x (2+n)/2 en hausse, x 2/(2+n) en baisse), dégâts
 * ((2 N / 5 + 2) x puissance x A / D) / 50 + 2, puis modificateurs (brûlure,
 * efficacité). Ajouts : niveau réel, bonus de même type, coups critiques,
 * variation aléatoire, précision et esquive, statuts complets, confusion,
 * IA des dresseurs, capture, expérience et évolutions. */

#include <string.h>
#include "best.h"
#include "buzzer.h"
#include "easy.h"
#include "main.h"

typedef struct {
    mon_t *m;
    int8_t stage[NB_STAGES];
    uint8_t confused, toxic_n;
    bool flinch;
    int disp_hp;
    int xoff, yoff;
    int size_pct;          /* taille affichée en %, pour les entrées et la capture */
    int blink;
    bool hidden;
} fighter_t;

static fighter_t P, E;
static mon_t enemy_party[PARTY_MAX];
static int enemy_n, enemy_cur, player_cur;
static bool wild, legend_fight;
static int trainer_id;
static uint8_t participated;
static int run_tries;
static bool enemy_used_heal;
static int trainer_look = -1;      /* dresseur affiché pendant l'intro */
static int trainer_xoff;
static int bocal_x = -1, bocal_y, bocal_open, bocal_shake;
uint8_t pending_evo[PARTY_MAX];

/* ---- Utilitaires --------------------------------------------------------- */

static const char *mname(const fighter_t *f)
{
    return species[f->m->sp].name;
}

static const char *who(const fighter_t *f)
{
    if (f == &P)
        return mname(f);
    return ui_fmt(wild ? "%s sauvage" : "%s ennemi", mname(f));
}

static int stat_with_stage(const fighter_t *f, int stat)
{
    int v = mon_stat(f->m, stat);
    int s = f->stage[stat];
    if (s > 0) v = v * (2 + s) / 2;
    if (s < 0) v = v * 2 / (2 - s);
    if (stat == STAT_VIT && f->m->status == ST_PARA)
        v /= 2;
    return v < 1 ? 1 : v;
}

static void reset_fighter(fighter_t *f, mon_t *m)
{
    memset(f, 0, sizeof *f);
    f->m = m;
    f->disp_hp = m->hp;
    f->size_pct = 100;
}

/* ---- Scène --------------------------------------------------------------- */

#define EN_CX 172
#define EN_BY 120
#define PL_CX 66
#define PL_BY 240

static void info_box(int x, int y, int w, const fighter_t *f, bool player)
{
    const mon_t *m = f->m;
    int h = player ? 46 : 34;
    gfx_fill(x + 2, y + 2, w, h, RGB565(30, 30, 40));
    gfx_fill(x, y, w, h, RGB565(60, 70, 90));
    gfx_fill(x + 1, y + 1, w - 2, h - 2, RGB565(250, 248, 236));
    ui_text(x + 6, y + 5, species[m->sp].name, COL_TEXT);
    const char *lv = ui_fmt("N%d", m->lv);
    ui_text(x + w - 6 - ui_text_w(lv), y + 5, lv, COL_TEXT);
    if (m->status && m->status != ST_KO)
    {
        static const uint16_t sc[] = { 0, RGB565(240, 100, 50), RGB565(230, 200, 40), RGB565(170, 80, 200),
                                       RGB565(170, 80, 200), RGB565(130, 130, 150), RGB565(120, 200, 230), 0 };
        gfx_fill(x + 6, y + 17, 26, 10, sc[m->status]);
        ui_text(x + 8, y + 18, status_name[m->status], COLOR_WHITE);
    }
    int bx = x + 36, bw = w - 42;
    ui_hpbar(bx, y + 20, bw, f->disp_hp, mon_maxhp(m));
    if (player)
    {
        const char *t = ui_fmt("%d/%d", f->disp_hp, mon_maxhp(m));
        ui_text(x + w - 6 - ui_text_w(t), y + 28, t, COL_TEXT);
        uint32_t a = xp_for_level(m->lv), b = xp_for_level(m->lv + 1);
        int xw = m->lv >= 100 ? 0 : (int)((m->xp - a) * (uint32_t)(w - 12) / (b - a + 1));
        gfx_fill(x + 6, y + h - 5, w - 12, 2, RGB565(200, 200, 210));
        gfx_fill(x + 6, y + h - 5, xw, 2, RGB565(70, 150, 240));
    }
}

static void draw_fighter(const fighter_t *f, int back, int cx, int by, int size)
{
    if (f->hidden || !f->m)
        return;
    if (f->blink && (f->blink / 2) % 2)
        return;
    int sz = size * f->size_pct / 100;
    if (sz < 2)
        return;
    mon_draw(f->m->sp, back, cx + f->xoff, by + f->yoff, sz, 0, 0, 0);
}

static void battle_scene(void)
{
    /* ciel et sol selon le lieu */
    static const uint16_t sky[][2] = {
        { RGB565(150, 200, 250), RGB565(220, 240, 255) },   /* extérieur */
        { RGB565(60, 50, 50), RGB565(110, 90, 80) },        /* grotte */
        { RGB565(170, 200, 230), RGB565(240, 245, 255) },   /* neige */
        { RGB565(120, 40, 30), RGB565(220, 110, 60) },      /* volcan */
        { RGB565(60, 40, 90), RGB565(120, 90, 150) },       /* tour */
        { RGB565(90, 150, 230), RGB565(250, 220, 240) },    /* ciel */
    };
    static const uint16_t ground[] = {
        RGB565(120, 190, 100), RGB565(140, 120, 100), RGB565(230, 240, 250),
        RGB565(110, 70, 60), RGB565(90, 80, 110), RGB565(250, 250, 255),
    };
    int th = maps[S.map].theme, k = 0;
    if (th == TH_CAVE || th == TH_DARK) k = 1;
    else if (th == TH_SNOW) k = 2;
    else if (th == TH_VOLCANO) k = 3;
    else if (th == TH_TOWER) k = 4;
    else if (th == TH_SKY) k = 5;
    gfx_vgradient(0, 0, GFX_W, 150, sky[k][0], sky[k][1]);
    gfx_fill(0, 150, GFX_W, 94, ground[k]);
    gfx_fill_blend(0, 150, GFX_W, 3, COLOR_BLACK, 4);
    /* estrades */
    gfx_shadow(EN_CX, EN_BY - 4, 56, 12, 12);
    gfx_shadow(PL_CX, PL_BY - 4, 62, 13, 12);

    if (trainer_look >= 0)
    {
        art_person_big(trainer_look, EN_CX - 24 + trainer_xoff, EN_BY - 70, 3);
    }
    draw_fighter(&E, 0, EN_CX, EN_BY, 96);
    draw_fighter(&P, 1, PL_CX, PL_BY, 112);

    if (bocal_x >= 0)
    {
        int sx = bocal_shake ? ((bocal_shake / 3) % 2 ? 3 : -3) : 0;
        art_bocal(bocal_x - 12 + sx, bocal_y - 24, 2, bocal_open);
    }

    if (E.m && !E.hidden)
        info_box(6, 10, 132, &E, false);
    if (P.m && !P.hidden)
        info_box(104, 178, 132, &P, true);
}

/* ---- Animations ---------------------------------------------------------- */

static void frame(void)
{
    battle_scene();
    ui_frame();
}

static void anim_hp(fighter_t *f)
{
    int target = f->m->hp;
    int step = mon_maxhp(f->m) / 40 + 1;
    while (f->disp_hp != target)
    {
        if (f->disp_hp > target) { f->disp_hp -= step; if (f->disp_hp < target) f->disp_hp = target; }
        else { f->disp_hp += step; if (f->disp_hp > target) f->disp_hp = target; }
        frame();
    }
}

static void anim_lunge(fighter_t *f)
{
    int dir = f == &P ? 1 : -1;
    for (int i = 0; i < 8; i++)
    {
        int d = i < 4 ? i * 4 : (8 - i) * 4;
        f->xoff = dir * d;
        f->yoff = -dir * d / 2;
        frame();
    }
    f->xoff = f->yoff = 0;
}

static void anim_effect(int type, bool on_enemy, bool self)
{
    int cx = on_enemy ? EN_CX : PL_CX, cy = on_enemy ? EN_BY - 40 : PL_BY - 50;
    uint16_t c = type_color[type];
    for (int t = 0; t < 24; t++)
    {
        battle_scene();
        for (int i = 0; i < 10; i++)
        {
            int a = (int)((i * 37 + t * 11) % 64);
            int ox = (int)((i * 53) % 70) - 35, oy = (int)((i * 29) % 60) - 30;
            int px = cx, py = cy;
            if (self)
            {
                px = cx + ox;
                py = cy + 30 - (t * 3 + i * 5) % 70;
                gfx_fill(px, py, 3, 3, gfx_blend(c, COLOR_WHITE, 20));
                continue;
            }
            switch (type)
            {
                case T_FEU:
                    px = cx + ox / 2; py = cy + 20 - (t * 4 + i * 7) % 60;
                    gfx_disc(px, py, 4 - (t + i) % 3, (i & 1) ? RGB565(255, 220, 60) : RGB565(240, 90, 30));
                    break;
                case T_EAU:
                    px = cx + ox; py = cy - 30 + (t * 5 + i * 9) % 70;
                    gfx_disc(px, py, 3, (i & 1) ? RGB565(150, 210, 250) : RGB565(60, 120, 230));
                    break;
                case T_PLANTE:
                {
                    int r = 10 + t * 2;
                    px = cx + (r * (a - 32)) / 32; py = cy + (r * ((a * 7) % 64 - 32)) / 40;
                    gfx_fill(px, py, 5, 3, (i & 1) ? RGB565(120, 210, 80) : RGB565(40, 140, 60));
                    break;
                }
                case T_FOUDRE:
                    if ((t / 3) % 2 == 0 && i < 3)
                    {
                        int x = cx - 20 + i * 20;
                        for (int s = 0; s < 6; s++)
                            gfx_fill(x + ((s & 1) ? 6 : 0), cy - 50 + s * 14, 3, 15, RGB565(255, 240, 80));
                    }
                    break;
                case T_ROCHE:
                    px = cx + ox; py = cy - 60 + (t * 6 + i * 13) % 90;
                    gfx_fill(px, py, 7, 6, RGB565(150, 110, 70));
                    gfx_fill(px + 1, py + 1, 3, 2, RGB565(200, 170, 120));
                    break;
                case T_VENT:
                    px = cx - 50 + (t * 9 + i * 17) % 100; py = cy + oy;
                    gfx_fill(px, py, 14, 2, RGB565(240, 245, 255));
                    break;
                case T_GLACE:
                    px = cx + ox; py = cy + oy;
                    if ((t + i) % 4 < 2)
                    {
                        gfx_fill(px - 3, py, 7, 1, RGB565(220, 250, 255));
                        gfx_fill(px, py - 3, 1, 7, RGB565(220, 250, 255));
                    }
                    gfx_fill(px, py, 2, 2, RGB565(120, 220, 240));
                    break;
                case T_INSECTE:
                    px = cx + ox + ((t * (i + 1)) % 9) - 4; py = cy + oy + ((t * (i + 2)) % 7) - 3;
                    gfx_fill(px, py, 3, 3, RGB565(170, 200, 40));
                    break;
                case T_METAL:
                    px = cx + ox / 2; py = cy + oy / 2;
                    if ((t + i) % 3 == 0)
                    {
                        gfx_fill(px - 5, py, 11, 2, RGB565(230, 230, 240));
                        gfx_fill(px, py - 5, 2, 11, RGB565(230, 230, 240));
                    }
                    break;
                case T_OMBRE:
                {
                    int r = (t * 3 + i * 4) % 50;
                    gfx_fill_blend(cx - r, cy - r / 2, 2 * r, 2, RGB565(60, 20, 90), 20);
                    gfx_fill_blend(cx - r, cy + r / 2, 2 * r, 2, RGB565(60, 20, 90), 20);
                    break;
                }
                case T_ESPRIT:
                {
                    int r = (t * 3 + i * 6) % 48;
                    gfx_frame(cx - r, cy - r, 2 * r, 2 * r, RGB565(250, 120, 190));
                    break;
                }
                default:
                    if (t > 6 && t < 16 && i < 4)
                    {
                        int r = (t - 6) * 3;
                        gfx_fill(cx - r, cy - 1 + i - 2, 2 * r, 2, COLOR_WHITE);
                        gfx_fill(cx - 1 + i - 2, cy - r, 2, 2 * r, COLOR_WHITE);
                    }
                    break;
            }
        }
        (void)c;
        ui_frame();
    }
}

static void anim_hit(fighter_t *f)
{
    for (int i = 0; i < 12; i++)
    {
        f->blink = i + 1;
        frame();
    }
    f->blink = 0;
}

static void anim_faint(fighter_t *f)
{
    sfx(SFX_FAINT);
    for (int i = 0; i < 14; i++)
    {
        f->yoff = i * 6;
        f->size_pct = 100 - i * 6;
        frame();
    }
    f->hidden = true;
    f->yoff = 0;
    f->size_pct = 100;
}

static void anim_enter(fighter_t *f)
{
    f->hidden = false;
    for (int i = 0; i <= 10; i++)
    {
        f->size_pct = i * 10;
        frame();
    }
    f->size_pct = 100;
}

static void anim_withdraw(fighter_t *f)
{
    for (int i = 10; i >= 0; i--)
    {
        f->size_pct = i * 10;
        frame();
    }
    f->hidden = true;
    f->size_pct = 100;
}

/* ---- Dégâts et effets ---------------------------------------------------- */

static bool immune_to(const mon_t *m, int st)
{
    const species_t *s = &species[m->sp];
    int t1 = s->type1, t2 = s->type2;
#define HAS(T) (t1 == (T) || t2 == (T))
    if (st == ST_BRULE && HAS(T_FEU)) return true;
    if (st == ST_GEL && HAS(T_GLACE)) return true;
    if (st == ST_PARA && HAS(T_FOUDRE)) return true;
    if ((st == ST_POISON || st == ST_TOXIK) && HAS(T_METAL)) return true;
#undef HAS
    return false;
}

/* Inflige un statut si possible ; message */
static void apply_status(fighter_t *f, int st, bool announce_fail)
{
    mon_t *m = f->m;
    if (m->status != ST_OK || m->hp == 0 || immune_to(m, st))
    {
        if (announce_fail)
            ui_msg("Mais cela echoue...");
        return;
    }
    m->status = st;
    switch (st)
    {
        case ST_BRULE:   ui_msg("%s est brule !", who(f)); break;
        case ST_PARA:    ui_msg("%s est paralyse ! Il aura du mal a attaquer.", who(f)); break;
        case ST_POISON:  ui_msg("%s est empoisonne !", who(f)); break;
        case ST_TOXIK:   ui_msg("%s est gravement empoisonne !", who(f)); f->toxic_n = 1; break;
        case ST_SOMMEIL: ui_msg("%s s'endort !", who(f)); m->sleep = 1 + rnd_n(3); break;
        case ST_GEL:     ui_msg("%s est gele !", who(f)); break;
    }
}

static void change_stage(fighter_t *f, int stat, int delta)
{
    static const char *const sn[] = { "L'attaque", "La defense", "L'attaque spe.", "La defense spe.",
                                      "La vitesse", "La precision", "L'esquive" };
    int s = f->stage[stat] + delta;
    if (s > 6 || s < -6)
    {
        ui_msg("%s de %s ne peut plus %s !", sn[stat], who(f), delta > 0 ? "monter" : "baisser");
        return;
    }
    f->stage[stat] = s;
    const char *how = delta >= 2 ? "monte beaucoup" : delta > 0 ? "monte" : delta <= -2 ? "baisse beaucoup" : "baisse";
    ui_msg("%s de %s %s !", sn[stat], who(f), how);
}

static void heal(fighter_t *f, int amount)
{
    int max = mon_maxhp(f->m);
    if (f->m->hp >= max)
        return;
    f->m->hp += amount;
    if (f->m->hp > max)
        f->m->hp = max;
    anim_hp(f);
}

static void damage(fighter_t *f, int amount)
{
    if (amount < 1)
        amount = 1;
    f->m->hp = f->m->hp > amount ? f->m->hp - amount : 0;
    anim_hp(f);
}

/* Dégâts d'une attaque (formule de PokeCClone, avec le niveau) */
static int calc_damage(fighter_t *att, fighter_t *def, const move_def_t *mv, bool *crit, int *eff)
{
    const species_t *as = &species[att->m->sp], *ds = &species[def->m->sp];
    int stat_a = mv->cat == CAT_PHYS ? STAT_ATQ : STAT_ATS;
    int stat_d = mv->cat == CAT_PHYS ? STAT_DEF : STAT_DFS;
    int crit_rate = mv->effect == EF_CRIT ? 8 : 24;
    *crit = rnd_n(crit_rate) == 0;
    int A = stat_with_stage(att, stat_a), D = stat_with_stage(def, stat_d);
    if (*crit)
    {
        /* un critique ignore les baisses de l'attaquant et les hausses du défenseur */
        if (att->stage[stat_a] < 0) A = mon_stat(att->m, stat_a);
        if (def->stage[stat_d] > 0) D = mon_stat(def->m, stat_d);
    }
    int L = att->m->lv;
    int32_t d = ((2 * L / 5 + 2) * mv->power * A / D) / 50 + 2;
    if (mv->type == as->type1 || mv->type == as->type2)
        d = d * 3 / 2;
    *eff = type_eff(mv->type, ds->type1, ds->type2);
    d = d * *eff / 4;
    if (*crit)
        d = d * 3 / 2;
    if (mv->cat == CAT_PHYS && att->m->status == ST_BRULE)
        d /= 2;
    d = d * (85 + rnd_n(16)) / 100;
    if (easy_mode() && def == &P)
        d = d * 2 / 3;
    if (*eff == 0)
        return 0;
    return d < 1 ? 1 : (int)d;
}

static bool hit_check(fighter_t *att, fighter_t *def, const move_def_t *mv)
{
    if (mv->acc == 0)
        return true;
    int s = att->stage[STAT_PRE] - def->stage[STAT_ESQ];
    if (s > 6) s = 6;
    if (s < -6) s = -6;
    int acc = mv->acc;
    if (s > 0) acc = acc * (3 + s) / 3;
    if (s < 0) acc = acc * 3 / (3 - s);
    return rnd_n(100) < acc;
}

/* Exécute l'attaque mv de att sur def. Renvoie faux si att n'a pas pu agir. */
static void do_move(fighter_t *att, fighter_t *def, int slot)
{
    mon_t *m = att->m;
    if (m->hp == 0)
        return;

    /* empêchements */
    if (m->status == ST_SOMMEIL)
    {
        if (m->sleep > 0)
            m->sleep--;
        if (m->sleep == 0)
        {
            m->status = ST_OK;
            ui_msg("%s se reveille !", who(att));
        }
        else
        {
            ui_msg("%s dort profondement.", who(att));
            return;
        }
    }
    if (m->status == ST_GEL)
    {
        if (rnd_n(5) == 0)
        {
            m->status = ST_OK;
            ui_msg("%s degele !", who(att));
        }
        else
        {
            ui_msg("%s est gele et ne peut pas bouger !", who(att));
            return;
        }
    }
    if (att->flinch)
    {
        att->flinch = false;
        ui_msg("%s a peur et ne peut pas attaquer !", who(att));
        return;
    }
    if (m->status == ST_PARA && rnd_n(4) == 0)
    {
        ui_msg("%s est paralyse ! Il ne peut pas attaquer !", who(att));
        return;
    }
    if (att->confused)
    {
        att->confused--;
        if (att->confused == 0)
            ui_msg("%s n'est plus confus.", who(att));
        else
        {
            ui_msg("%s est confus...", who(att));
            if (rnd_n(3) == 0)
            {
                ui_msg("Il se blesse dans sa confusion !");
                int A = stat_with_stage(att, STAT_ATQ), D = stat_with_stage(att, STAT_DEF);
                int d = ((2 * m->lv / 5 + 2) * 40 * A / D) / 50 + 2;
                anim_hit(att);
                damage(att, d);
                return;
            }
        }
    }

    int mvid = slot >= 0 ? m->mv[slot] : MV_LUTTE;
    const move_def_t *mv = &moves[mvid];
    if (slot >= 0 && m->pp[slot] > 0)
        m->pp[slot]--;
    ui_msg("%s utilise %s !", who(att), mv->name);

    fighter_t *tgt = mv->target == TGT_SELF ? att : def;
    if (tgt == def && def->m->hp == 0)
    {
        ui_msg("Mais il n'y a pas de cible...");
        return;
    }
    if (tgt == def && !hit_check(att, def, mv))
    {
        ui_msg("Mais %s esquive !", who(def));
        return;
    }

    if (mv->cat == CAT_STATUS)
    {
        anim_effect(mv->type, tgt == &E, tgt == att);
        switch (mv->effect)
        {
            case EF_STATUS: apply_status(tgt, mv->arg, true); break;
            case EF_CONFUSE:
                if (tgt->confused) ui_msg("%s est deja confus !", who(tgt));
                else { tgt->confused = 2 + rnd_n(3); ui_msg("%s devient confus !", who(tgt)); }
                break;
            case EF_STAT: change_stage(tgt, mv->statid, mv->arg); break;
            case EF_HEAL:
                if (att->m->hp >= mon_maxhp(att->m)) ui_msg("Ses PV sont deja au maximum !");
                else { heal(att, mon_maxhp(att->m) * mv->arg / 100); ui_msg("%s recupere des PV !", who(att)); }
                break;
            case EF_REST:
                if (att->m->hp >= mon_maxhp(att->m)) { ui_msg("Mais cela echoue..."); break; }
                att->m->status = ST_SOMMEIL;
                att->m->sleep = 3;
                heal(att, mon_maxhp(att->m));
                ui_msg("%s dort et recupere tous ses PV !", who(att));
                break;
            default: break;
        }
        return;
    }

    /* attaque offensive */
    int hits = 1;
    if (mv->effect == EF_MULTI)
    {
        int r = rnd_n(8);
        hits = r < 3 ? 2 : r < 6 ? 3 : r < 7 ? 4 : 5;
    }
    int total = 0, eff = 4, done = 0;
    bool crit = false;
    anim_lunge(att);
    for (int h = 0; h < hits && def->m->hp > 0; h++)
    {
        int d;
        if (mv->effect == EF_FIXED)
        {
            d = att->m->lv;
            eff = type_eff(mv->type, species[def->m->sp].type1, species[def->m->sp].type2) ? 4 : 0;
            if (!eff) d = 0;
        }
        else
            d = calc_damage(att, def, mv, &crit, &eff);
        if (eff == 0)
            break;
        anim_effect(mv->type, def == &E, false);
        sfx(eff > 4 ? SFX_SUPER : eff < 4 ? SFX_WEAK : SFX_HIT);
        anim_hit(def);
        damage(def, d);
        total += d;
        done++;
        if (crit)
            ui_msg("Coup critique !");
    }
    if (eff == 0)
    {
        ui_msg("Ca n'affecte pas %s...", who(def));
        return;
    }
    if (eff > 4)
        ui_msg("C'est super efficace !");
    else if (eff < 4)
        ui_msg("Ce n'est pas tres efficace...");
    if (hits > 1)
        ui_msg("Touche %d fois !", done);

    /* effets secondaires */
    bool roll = mv->chance >= 100 || rnd_n(100) < mv->chance;
    switch (mv->effect)
    {
        case EF_STATUS: if (roll && def->m->hp) apply_status(def, mv->arg, false); break;
        case EF_CONFUSE:
            if (roll && def->m->hp && !def->confused)
            {
                def->confused = 2 + rnd_n(3);
                ui_msg("%s devient confus !", who(def));
            }
            break;
        case EF_FLINCH: if (roll && def->m->hp) def->flinch = true; break;
        case EF_STAT: if (roll && def->m->hp) change_stage(def, mv->statid, mv->arg); break;
        case EF_STAT_SELF: if (roll) change_stage(att, mv->statid, mv->arg); break;
        case EF_DRAIN:
            if (total > 0 && att->m->hp < mon_maxhp(att->m))
            {
                heal(att, total * mv->arg / 100 + 1);
                ui_msg("%s absorbe de l'energie !", who(def));
            }
            break;
        case EF_RECOIL:
            if (total > 0)
            {
                ui_msg("%s se blesse en frappant !", who(att));
                damage(att, total * mv->arg / 100 + 1);
            }
            break;
        case EF_ALLUP:
            if (roll)
                for (int s = 0; s < 5; s++)
                    if (att->stage[s] < 6)
                        att->stage[s]++;
            if (roll)
                ui_msg("Toutes les stats de %s montent !", who(att));
            break;
        default: break;
    }
    /* un adversaire gelé dégèle quand il est touché par le feu */
    if (mv->type == T_FEU && def->m->status == ST_GEL && def->m->hp)
    {
        def->m->status = ST_OK;
        ui_msg("%s degele !", who(def));
    }
}

static void end_of_turn(fighter_t *f)
{
    mon_t *m = f->m;
    if (!m || m->hp == 0)
        return;
    int max = mon_maxhp(m);
    switch (m->status)
    {
        case ST_BRULE:
            ui_msg("%s souffre de sa brulure.", who(f));
            anim_hit(f);
            damage(f, max / 16);
            break;
        case ST_POISON:
            ui_msg("%s souffre du poison.", who(f));
            anim_hit(f);
            damage(f, max / 8);
            break;
        case ST_TOXIK:
            ui_msg("%s souffre du poison.", who(f));
            anim_hit(f);
            damage(f, max * (f->toxic_n ? f->toxic_n : 1) / 16);
            if (f->toxic_n < 15)
                f->toxic_n++;
            break;
    }
}

/* ---- IA ------------------------------------------------------------------ */

static int usable_moves(const mon_t *m)
{
    int n = 0;
    for (int i = 0; i < 4; i++)
        if (m->mv[i] && m->pp[i] > 0)
            n++;
    return n;
}

static int ai_choose(void)
{
    mon_t *m = E.m;
    if (!usable_moves(m))
        return -1;
    int best = -1, best_score = -1;
    bool smart = !wild;
    for (int i = 0; i < 4; i++)
    {
        int id = m->mv[i];
        if (!id || !m->pp[i])
            continue;
        const move_def_t *mv = &moves[id];
        int score = 10 + rnd_n(smart ? 30 : 100);
        if (smart)
        {
            if (mv->cat != CAT_STATUS)
            {
                const species_t *ds = &species[P.m->sp], *as = &species[m->sp];
                int e = type_eff(mv->type, ds->type1, ds->type2);
                int stab = (mv->type == as->type1 || mv->type == as->type2) ? 3 : 2;
                int pw = mv->effect == EF_FIXED ? m->lv : mv->power;
                score += pw * e * stab * (mv->acc ? mv->acc : 100) / 800;
            }
            else
            {
                if (mv->effect == EF_STATUS && P.m->status == ST_OK && !immune_to(P.m, mv->arg)) score += 45;
                else if (mv->effect == EF_STAT && mv->target == TGT_SELF && E.stage[mv->statid] < 2) score += 30;
                else if (mv->effect == EF_STAT && mv->target == TGT_ENEMY && P.stage[mv->statid] > -2) score += 20;
                else if ((mv->effect == EF_HEAL || mv->effect == EF_REST) && m->hp * 2 < mon_maxhp(m)) score += 70;
                else if (mv->effect == EF_CONFUSE && !P.confused) score += 25;
                else score = 1;
            }
        }
        if (score > best_score)
        {
            best_score = score;
            best = i;
        }
    }
    return best;
}

/* ---- Menus du joueur ----------------------------------------------------- */

static void draw_choice_box(const char *const *opts, int sel, int cols)
{
    ui_box(4, 244, 232, 72);
    for (int i = 0; i < 4; i++)
    {
        int x = 22 + (i % cols) * 110, y = 256 + (i / cols) * 26;
        ui_text(x, y, opts[i], COL_TEXT);
        if (i == sel)
            for (int j = 0; j < 4; j++)
                gfx_fill(x - 12 + j, y + j, 1, 8 - 2 * j, COL_SEL);
    }
}

enum { ACT_MOVE, ACT_BAG, ACT_PARTY, ACT_RUN };

static int choose_action(void)
{
    static const char *const opts[4] = { "ATTAQUE", "SAC", "EQUIPE", "FUITE" };
    static int sel = 0;
    for (;;)
    {
        battle_scene();
        draw_choice_box(opts, sel, 2);
        ui_box(4, 222, 150, 22);
        ui_text(12, 229, ui_fmt("Que doit faire %s ?", mname(&P)), COL_TEXT);
        ui_frame();
        if (in.dir == DIR_UP || in.dir == DIR_DOWN) { sel ^= 2; buzzer_play(SND_MOVE); }
        if (in.dir == DIR_LEFT || in.dir == DIR_RIGHT) { sel ^= 1; buzzer_play(SND_MOVE); }
        if (in.a) { buzzer_play(SND_SELECT); return sel; }
    }
}

/* Choix d'une attaque ; -1 = retour, 4 = Lutte */
static int choose_move(void)
{
    static int sel = 0;
    mon_t *m = P.m;
    if (!usable_moves(m))
    {
        ui_msg("%s n'a plus d'attaque utilisable !", mname(&P));
        return 4;
    }
    const char *opts[4];
    for (int i = 0; i < 4; i++)
        opts[i] = m->mv[i] ? moves[m->mv[i]].name : "-";
    if (!m->mv[sel])
        sel = 0;
    for (;;)
    {
        battle_scene();
        draw_choice_box(opts, sel, 2);
        int id = m->mv[sel];
        if (id)
        {
            const move_def_t *mv = &moves[id];
            /* en bas à gauche, sur le dos de la bestiole : la boîte de PV reste visible */
            ui_box(4, 196, 96, 48);
            gfx_fill(10, 202, 52, 10, type_color[mv->type]);
            ui_text(12, 203, type_name[mv->type], COLOR_WHITE);
            ui_text(10, 216, ui_fmt("PP %d/%d", m->pp[sel], mv->pp), m->pp[sel] ? COL_TEXT : COL_SEL);
            ui_text(10, 229, mv->cat == CAT_STATUS ? "Statut" : ui_fmt("%s %d", mv->cat == CAT_PHYS ? "Phys." : "Spec.", mv->power), COL_TEXT_DIM);
        }
        ui_frame();
        int nsel = sel;
        if (in.dir == DIR_UP || in.dir == DIR_DOWN) nsel = sel ^ 2;
        if (in.dir == DIR_LEFT || in.dir == DIR_RIGHT) nsel = sel ^ 1;
        if (nsel != sel && m->mv[nsel]) { sel = nsel; buzzer_play(SND_MOVE); }
        if (in.b) { buzzer_play(SND_BACK); return -1; }
        if (in.a)
        {
            if (m->pp[sel] == 0)
            {
                ui_msg("Plus de PP pour cette attaque !");
                continue;
            }
            buzzer_play(SND_SELECT);
            return sel;
        }
    }
}

/* ---- Expérience ---------------------------------------------------------- */

static void level_up_moves(mon_t *m, int lv)
{
    uint8_t lm[6];
    int n = learnset(m->sp, lv, lv, lm, 6);
    for (int i = 0; i < n; i++)
    {
        bool known = false;
        for (int k = 0; k < 4; k++)
            known |= m->mv[k] == lm[i];
        if (known)
            continue;
        learn_move_prompt(m, lm[i]);
    }
}

static void give_xp(int slot, uint32_t amount)
{
    mon_t *m = &S.party[slot];
    if (m->hp == 0 || m->lv >= 100)
        return;
    ui_msg("%s gagne %lu points d'experience.", species[m->sp].name, (unsigned long)amount);
    m->xp += amount;
    while (m->lv < 100 && m->xp >= xp_for_level(m->lv + 1))
    {
        int old_max = mon_maxhp(m);
        m->lv++;
        m->hp += mon_maxhp(m) - old_max;
        if (slot == player_cur)
            P.disp_hp = m->hp;
        sfx(SFX_LEVEL);
        ui_msg("%s monte au niveau %d !", species[m->sp].name, m->lv);
        level_up_moves(m, m->lv);
        const species_t *s = &species[m->sp];
        if (s->evo_to && m->lv >= s->evo_level)
            pending_evo[slot] = 1;
    }
}

static void award_xp(void)
{
    const species_t *s = &species[E.m->sp];
    uint32_t base = (uint32_t)s->xp_yield * E.m->lv / 7;
    if (!wild) base = base * 3 / 2;
    if (easy_mode()) base = base * 3 / 2;
    int n = 0;
    for (int i = 0; i < S.party_n; i++)
        if ((participated >> i) & 1 && S.party[i].hp > 0)
            n++;
    if (n == 0)
        return;
    for (int i = 0; i < S.party_n; i++)
        if ((participated >> i) & 1 && S.party[i].hp > 0)
            give_xp(i, base / n + 1);
}

/* ---- Envoi et remplacement ----------------------------------------------- */

static int first_alive(void)
{
    for (int i = 0; i < S.party_n; i++)
        if (S.party[i].hp > 0)
            return i;
    return -1;
}

static void send_player(int slot)
{
    player_cur = slot;
    reset_fighter(&P, &S.party[slot]);
    P.hidden = true;
    participated |= 1 << slot;
    ui_msg_timed(500, "Vas-y, %s !", species[S.party[slot].sp].name);
    anim_enter(&P);
}

static void send_enemy(int i)
{
    enemy_cur = i;
    reset_fighter(&E, &enemy_party[i]);
    E.hidden = true;
    participated = 1 << player_cur;
    dex_mark(E.m->sp, false);
    if (!wild)
        ui_msg_timed(600, "%s %s envoie %s !", tclass_name[trainers[trainer_id].cls], trainers[trainer_id].name, mname(&E));
    anim_enter(&E);
}

/* ---- Capture ------------------------------------------------------------- */

static bool try_catch(int item)
{
    const item_def_t *it = &items[item];
    mon_t *m = E.m;
    int max = mon_maxhp(m);
    int rate = species[m->sp].catch_rate;
    bool sure = it->arg == 255;
    int32_t a = (int32_t)(3 * max - 2 * m->hp) * rate * it->arg / 2 / (3 * max);
    if (m->status == ST_SOMMEIL || m->status == ST_GEL) a *= 2;
    else if (m->status != ST_OK) a = a * 3 / 2;
    if (easy_mode()) a *= 2;
    bool caught = sure || a >= 255 || rnd_n(255) < a;
    int shakes = caught ? 3 : (a > 120 ? 2 : a > 40 ? 1 : 0) + rnd_n(2);
    if (shakes > 3) shakes = 3;

    ui_msg_timed(300, "Vous lancez un %s !", it->name);
    /* vol du bocal */
    for (int t = 0; t <= 16; t++)
    {
        bocal_x = PL_CX + (EN_CX - PL_CX) * t / 16;
        bocal_y = (PL_BY - 60) + ((EN_BY - 50) - (PL_BY - 60)) * t / 16 - t * (16 - t) / 2;
        bocal_open = 0;
        frame();
    }
    bocal_open = 1;
    for (int i = 10; i >= 0; i--)
    {
        E.size_pct = i * 10;
        frame();
    }
    E.hidden = true;
    E.size_pct = 100;
    bocal_open = 0;
    for (int t = 0; t < 8; t++)
    {
        bocal_y += 4;
        frame();
    }
    for (int s = 0; s < shakes; s++)
    {
        ui_wait_frames(20);
        sfx(SFX_SHAKE);
        for (int t = 1; t <= 12; t++)
        {
            bocal_shake = t;
            frame();
        }
        bocal_shake = 0;
    }
    ui_wait_frames(20);
    if (!caught)
    {
        bocal_open = 1;
        frame();
        bocal_x = -1;
        anim_enter(&E);
        static const char *const fails[] = { "Oh non ! La bestiole s'est liberee !", "Raah ! Presque !", "Zut ! C'etait tout pres !", "Argh ! Elle a failli etre attrapee !" };
        ui_msg("%s", fails[shakes]);
        return false;
    }
    sfx(SFX_CATCH);
    ui_msg("Et hop ! %s est attrape !", mname(&E));
    bocal_x = -1;
    dex_mark(m->sp, true);
    mon_t copy = *m;
    copy.sleep = 0;
    if (S.party_n < PARTY_MAX)
    {
        S.party[S.party_n++] = copy;
    }
    else if (S.box_n < BOX_MAX)
    {
        S.box[S.box_n++] = copy;
        ui_msg("Votre equipe est pleine. %s est envoye a la pension.", mname(&E));
    }
    else
        ui_msg("La pension est pleine... %s est relache.", mname(&E));
    return true;
}

/* ---- Boucle de combat ---------------------------------------------------- */

static bool try_run(void)
{
    if (!wild)
    {
        ui_msg("On ne fuit pas un combat de dresseur !");
        return false;
    }
    if (legend_fight && rnd_n(2))
    {
        ui_msg("Impossible de fuir !");
        return false;
    }
    run_tries++;
    int a = stat_with_stage(&P, STAT_VIT), b = stat_with_stage(&E, STAT_VIT);
    int f = a * 128 / (b ? b : 1) + 30 * run_tries;
    if (f > 255 || rnd_n(256) < f)
    {
        sfx(SFX_RUN);
        ui_msg("Vous prenez la fuite !");
        return true;
    }
    ui_msg("Impossible de fuir !");
    return false;
}

static int move_priority(fighter_t *f, int slot)
{
    if (slot < 0) return 0;
    return moves[f->m->mv[slot]].effect == EF_PRIO ? 1 : 0;
}

/* Le joueur doit remplacer une bestiole K.O. ; faux s'il n'en reste plus */
static bool replace_player(void)
{
    if (first_alive() < 0)
        return false;
    int slot;
    do
        slot = party_menu(PARTY_SWITCH_BATTLE);
    while (slot < 0 || S.party[slot].hp == 0);
    ui_scene = battle_scene;
    send_player(slot);
    return true;
}

static void enemy_heal_item(void)
{
    mon_t *m = E.m;
    enemy_used_heal = true;
    ui_msg("%s utilise une Super Tisane.", trainers[trainer_id].name);
    sfx(SFX_HEAL);
    heal(&E, 60);
    (void)m;
}

static int run_battle(void)
{
    ui_scene = battle_scene;
    run_tries = 0;
    enemy_used_heal = false;
    memset(pending_evo, 0, sizeof pending_evo);

    for (;;)
    {
        /* choix du joueur */
        int act = choose_action(), pslot = -1, item = 0;
        bool player_acts_move = false;
        if (act == ACT_MOVE)
        {
            pslot = choose_move();
            if (pslot < 0)
                continue;
            if (pslot == 4)
                pslot = -1;   /* Lutte */
            player_acts_move = true;
        }
        else if (act == ACT_BAG)
        {
            item = bag_menu(true);
            ui_scene = battle_scene;
            if (!item)
                continue;
            const item_def_t *it = &items[item];
            if (it->kind == IK_BALL)
            {
                if (!wild)
                {
                    ui_msg("Le dresseur bloque le bocal ! On ne vole pas les bestioles des autres !");
                    continue;
                }
                S.bag[item]--;
                if (try_catch(item))
                    return BR_CATCH;
            }
            else
            {
                int t = party_menu(PARTY_ITEM);
                ui_scene = battle_scene;
                if (t < 0)
                    continue;
                if (!item_use_on(item, &S.party[t], true))
                    continue;
                if (t == player_cur)
                    anim_hp(&P);
            }
        }
        else if (act == ACT_PARTY)
        {
            int t = party_menu(PARTY_SWITCH_BATTLE);
            ui_scene = battle_scene;
            if (t < 0 || t == player_cur)
                continue;
            if (S.party[t].hp == 0)
            {
                ui_msg("%s n'est pas en etat de se battre !", species[S.party[t].sp].name);
                continue;
            }
            ui_msg_timed(400, "Reviens, %s !", mname(&P));
            anim_withdraw(&P);
            send_player(t);
        }
        else if (act == ACT_RUN)
        {
            if (try_run())
                return BR_RUN;
        }

        /* choix de l'adversaire */
        int eslot = ai_choose();
        bool enemy_heals = !wild && !enemy_used_heal && E.m->hp * 4 < mon_maxhp(E.m) && E.m->hp > 0 &&
                           (trainers[trainer_id].cls == TC_MAITRE || trainers[trainer_id].cls == TC_MAITRESSE ||
                            trainers[trainer_id].cls >= TC_ELITE) && rnd_n(2);

        /* ordre */
        if (player_acts_move)
        {
            int pp = move_priority(&P, pslot), ep = enemy_heals ? 2 : move_priority(&E, eslot);
            int vp = stat_with_stage(&P, STAT_VIT), ve = stat_with_stage(&E, STAT_VIT);
            bool player_first = pp > ep || (pp == ep && (vp > ve || (vp == ve && rnd_n(2))));
            if (player_first)
            {
                do_move(&P, &E, pslot);
                if (E.m->hp > 0)
                {
                    if (enemy_heals) enemy_heal_item();
                    else do_move(&E, &P, eslot);
                }
            }
            else
            {
                if (enemy_heals) enemy_heal_item();
                else do_move(&E, &P, eslot);
                if (P.m->hp > 0)
                    do_move(&P, &E, pslot);
            }
        }
        else if (E.m->hp > 0)
        {
            if (enemy_heals) enemy_heal_item();
            else do_move(&E, &P, eslot);
        }

        end_of_turn(&P);
        end_of_turn(&E);
        P.flinch = E.flinch = false;

        /* K.O. */
        if (E.m->hp == 0)
        {
            ui_msg_timed(300, "%s est K.O. !", who(&E));
            anim_faint(&E);
            award_xp();
            int next = -1;
            for (int i = enemy_cur + 1; i < enemy_n; i++)
                if (enemy_party[i].hp > 0) { next = i; break; }
            if (next < 0)
                return BR_WIN;
            if (P.m->hp > 0)
                send_enemy(next);
            else
                enemy_cur = next - 1;   /* envoyé après le remplacement */
        }
        if (P.m->hp == 0)
        {
            ui_msg_timed(300, "%s est K.O. !", mname(&P));
            anim_faint(&P);
            if (!replace_player())
                return BR_LOSE;
            if (E.m->hp == 0)
                send_enemy(enemy_cur + 1);
        }
    }
}

/* ---- Entrées ------------------------------------------------------------- */

static void intro_transition(void)
{
    for (int i = 0; i < 6; i++)
    {
        if (ui_scene)
            ui_scene();
        if (i & 1)
            gfx_fill(0, 0, GFX_W, GFX_H, COLOR_BLACK);
        ui_frame();
    }
    for (int r = 0; r < GFX_H / 2; r += 12)
    {
        if (ui_scene)
            ui_scene();
        gfx_fill(0, 0, GFX_W, r, COLOR_BLACK);
        gfx_fill(0, GFX_H - r, GFX_W, r, COLOR_BLACK);
        ui_frame();
    }
}

static void start_common(void)
{
    participated = 0;
    reset_fighter(&P, &S.party[0]);
    P.hidden = true;
    E.m = NULL;
    trainer_look = -1;
    bocal_x = -1;
}

int battle_wild(int sp, int lv, bool legend)
{
    int first = first_alive();
    if (first < 0)
        return BR_LOSE;
    wild = true;
    legend_fight = legend;
    music_play(legend ? MUS_LEGEND : MUS_BATTLE);
    intro_transition();
    start_common();
    enemy_n = 1;
    mon_create(&enemy_party[0], sp, lv, rnd());
    reset_fighter(&E, &enemy_party[0]);
    E.hidden = true;
    dex_mark(sp, false);
    ui_scene = battle_scene;
    for (int i = 0; i <= 12; i++)
    {
        E.hidden = false;
        E.xoff = -(12 - i) * 16;
        frame();
    }
    E.xoff = 0;
    if (legend)
        ui_msg("%s vous fixe intensement !", mname(&E));
    else
        ui_msg("Un %s sauvage apparait !", mname(&E));
    player_cur = first;
    send_player(first);
    return run_battle();
}

int battle_trainer(int t)
{
    int first = first_alive();
    if (first < 0)
        return BR_LOSE;
    const trainer_t *tr = &trainers[t];
    wild = false;
    legend_fight = false;
    trainer_id = t;
    music_play(tr->cls >= TC_MAITRE && tr->cls != TC_RODEUR && tr->cls != TC_RODEUSE ? MUS_MASTER :
               (tr->cls == TC_RODEUR || tr->cls == TC_RODEUSE || tr->cls == TC_CHEF) ? MUS_VILLAIN : MUS_TRAINER);
    intro_transition();
    start_common();
    enemy_n = tr->n;
    for (int i = 0; i < tr->n; i++)
    {
        int lv = tr->team[i].lv;
        if (easy_mode() && lv > 3)
            lv = lv * 9 / 10;
        mon_create(&enemy_party[i], tr->team[i].sp, lv, (uint32_t)(t * 977 + i * 131));
    }
    ui_scene = battle_scene;
    trainer_look = tclass_look[tr->cls];
    for (int i = 0; i <= 10; i++)
    {
        trainer_xoff = -(10 - i) * 20;
        frame();
    }
    ui_msg("%s %s veut se battre !", tclass_name[tr->cls], tr->name);
    for (int i = 0; i <= 10; i++)
    {
        trainer_xoff = i * 12;
        frame();
    }
    trainer_look = -1;
    player_cur = first;
    reset_fighter(&P, &S.party[first]);
    P.hidden = true;
    send_enemy(0);
    send_player(first);
    participated = 1 << first;

    int r = run_battle();
    if (r == BR_WIN)
    {
        music_play(MUS_NONE);
        sfx(SFX_BADGE);
        trainer_look = tclass_look[tr->cls];
        trainer_xoff = 0;
        E.hidden = true;
        ui_msg("Vous avez battu %s %s !", tclass_name[tr->cls], tr->name);
        ui_msg("%s", tr->lose);
        uint32_t gain = (uint32_t)tclass_pay[tr->cls] * tr->team[tr->n - 1].lv;
        S.money += gain;
        if (S.money > 999999) S.money = 999999;
        ui_msg("Vous recevez %lu P.", (unsigned long)gain);
        trainer_look = -1;
    }
    return r;
}

void battle_evolutions(void)
{
    for (int i = 0; i < S.party_n; i++)
        if (pending_evo[i])
        {
            pending_evo[i] = 0;
            const species_t *s = &species[S.party[i].sp];
            if (s->evo_to && S.party[i].lv >= s->evo_level)
                evolve_screen(i, s->evo_to);
        }
}
