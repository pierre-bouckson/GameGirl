/* Bestioles : entrées, boucle d'image, boîtes de texte, menus, musique */

#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include "best.h"
#include "input.h"
#include "buzzer.h"
#include "main.h"

input_t in;
uint32_t ui_ticks;
void (*ui_scene)(void);

const int8_t dir_dx[4] = { 0, 0, -1, 1 };
const int8_t dir_dy[4] = { 1, -1, 0, 0 };

/* ---- Hasard -------------------------------------------------------------- */

static uint32_t rnd_state = 0x12345678;

void rnd_seed(uint32_t s)
{
    rnd_state = s ? s : 1;
}

uint32_t rnd(void)
{
    /* xorshift32 */
    uint32_t x = rnd_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    rnd_state = x;
    return x;
}

/* ---- Boucle d'image ------------------------------------------------------ */

static uint32_t last_ms, acc3, sec_ms;
static bool prev_a = true, prev_b = true;   /* le A qui a lancé le jeu ne compte pas */
static int rep_dir = DIR_NONE;
static uint32_t rep_t;

static int read_dir(void)
{
    joy_mv_t mv = selection_joy();
    if (mv.x == 1) return DIR_UP;
    if (mv.x == -1) return DIR_DOWN;
    if (mv.y == 1) return DIR_RIGHT;
    if (mv.y == -1) return DIR_LEFT;
    return DIR_NONE;
}

int ui_frame(void)
{
    gfx_present();
    music_tick();

    uint32_t now = HAL_GetTick();
    if (last_ms == 0)
        last_ms = now;
    uint32_t dt = now - last_ms;
    last_ms = now;
    if (dt > 100)
        dt = 100;
    acc3 += dt * 3;
    int steps = 0;
    while (acc3 >= 50 && steps < 4)
    {
        acc3 -= 50;
        steps++;
    }
    if (acc3 > 150)
        acc3 = 0;
    ui_ticks += steps;

    sec_ms += dt;
    while (sec_ms >= 1000)
    {
        sec_ms -= 1000;
        if (S.seconds < 0xFFFFFF00UL)
            S.seconds++;
    }

    bool a = button_a(), b = button_b();
    in.a = a && !prev_a;
    in.b = b && !prev_b;
    in.a_held = a;
    in.b_held = b;
    prev_a = a;
    prev_b = b;

    int d = read_dir();
    in.held_dir = d;
    in.dir = DIR_NONE;
    if (d != rep_dir)
    {
        rep_dir = d;
        rep_t = now + 260;
        in.dir = d;
    }
    else if (d != DIR_NONE && (int32_t)(now - rep_t) >= 0)
    {
        rep_t = now + 90;
        in.dir = d;
    }
    return steps;
}

/* Remise à zéro de l'état des entrées au lancement du jeu */
void ui_reset(void)
{
    last_ms = 0;
    acc3 = 0;
    sec_ms = 0;
    prev_a = prev_b = true;
    rep_dir = DIR_NONE;
    memset(&in, 0, sizeof in);
    ui_scene = NULL;
}

void ui_wait_frames(int n)
{
    uint32_t end = ui_ticks + n;
    while ((int32_t)(ui_ticks - end) < 0)
    {
        if (ui_scene)
            ui_scene();
        ui_frame();
    }
}

/* ---- Dessin -------------------------------------------------------------- */

void ui_box(int x, int y, int w, int h)
{
    gfx_fill(x + 2, y + 2, w, h, RGB565(20, 20, 30));          /* ombre */
    gfx_fill(x, y, w, h, COL_BOX_EDGE);
    gfx_fill(x + 2, y + 2, w - 4, h - 4, RGB565(150, 180, 230));
    gfx_fill(x + 3, y + 3, w - 6, h - 6, COL_BOX);
}

void ui_text(int x, int y, const char *s, uint16_t color)
{
    gfx_text(x, y, s, 1, color, color, GFX_NONE);
}

int ui_text_w(const char *s)
{
    return gfx_text_width(s, 1);
}

const char *ui_fmt(const char *fmt, ...)
{
    static char buf[4][96];
    static int k;
    k = (k + 1) & 3;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf[k], sizeof buf[k], fmt, ap);
    va_end(ap);
    return buf[k];
}

void ui_hpbar(int x, int y, int w, int hp, int max)
{
    if (max <= 0) max = 1;
    if (hp < 0) hp = 0;
    int f = hp * (w - 2) / max;
    if (hp > 0 && f == 0) f = 1;
    uint16_t c = hp * 2 > max ? RGB565(80, 210, 90) : hp * 5 > max ? RGB565(240, 200, 40) : RGB565(230, 60, 50);
    gfx_fill(x, y, w, 5, RGB565(40, 40, 50));
    gfx_fill(x + 1, y + 1, w - 2, 3, RGB565(90, 90, 100));
    gfx_fill(x + 1, y + 1, f, 3, c);
}

/* ---- Boîte de message ---------------------------------------------------- */

#define MSG_X 4
#define MSG_Y 244
#define MSG_W 232
#define MSG_H 72
#define LINE_H 15
#define MAX_LINES 4
#define TEXT_W (MSG_W - 20)

static char msg_buf[400];

/* Coupe le texte en lignes (pointeurs de début et longueurs) */
static int wrap(const char *s, const char *starts[], int lens[], int max)
{
    int n = 0;
    char line[64];
    while (*s && n < max)
    {
        const char *p = s, *best_end = NULL;
        int len = 0;
        while (p[len] && p[len] != '\n')
        {
            if (len >= 60)
                break;
            memcpy(line, p, len + 1);
            line[len + 1] = 0;
            if (ui_text_w(line) > TEXT_W)
                break;
            len++;
            if (p[len] == ' ' || p[len] == 0 || p[len] == '\n')
                best_end = p + len;
        }
        if (!best_end || p[len] == 0 || p[len] == '\n')
            best_end = p + len;
        starts[n] = p;
        lens[n] = (int)(best_end - p);
        n++;
        s = best_end;
        while (*s == ' ' || *s == '\n')
            s++;
    }
    return n;
}

static void draw_msg_lines(const char *starts[], const int lens[], int first, int n, int chars, bool arrow)
{
    char line[64];
    ui_box(MSG_X, MSG_Y, MSG_W, MSG_H);
    for (int i = 0; i < MAX_LINES && first + i < n; i++)
    {
        int l = lens[first + i];
        if (chars >= 0 && l > chars) l = chars;
        if (l < 0) l = 0;
        memcpy(line, starts[first + i], l);
        line[l] = 0;
        ui_text(MSG_X + 10, MSG_Y + 9 + i * LINE_H, line, COL_TEXT);
        if (chars >= 0)
            chars -= lens[first + i];
    }
    if (arrow && (ui_ticks / 16) % 2)
    {
        int ax = MSG_X + MSG_W - 14, ay = MSG_Y + MSG_H - 12;
        for (int j = 0; j < 4; j++)
            gfx_fill(ax + j, ay + j, 7 - 2 * j, 1, COL_SEL);
    }
}

/* Texte affiché (sans attente) sous un menu : voir ui_menu */
static const char *menu_caption;

static void show_message(const char *text, bool wait, int timed_ms)
{
    const char *starts[24];
    int lens[24];
    int n = wrap(text, starts, lens, 24);
    for (int first = 0; first < n || first == 0; first += MAX_LINES)
    {
        int total = 0;
        for (int i = first; i < first + MAX_LINES && i < n; i++)
            total += lens[i];
        int shown = 0;
        uint32_t t0 = HAL_GetTick();
        bool last = first + MAX_LINES >= n;
        for (;;)
        {
            if (ui_scene)
                ui_scene();
            draw_msg_lines(starts, lens, first, n, shown, shown >= total && wait);
            int st = ui_frame();
            if (shown < total)
            {
                shown += st * 2;
                if (in.a || in.b)
                    shown = total;
                continue;
            }
            if (!wait)
            {
                if (timed_ms <= 0 || HAL_GetTick() - t0 >= (uint32_t)timed_ms)
                    break;
                continue;
            }
            if (in.a || in.b)
            {
                buzzer_play(SND_MOVE);
                break;
            }
        }
        if (last)
            break;
    }
}

void ui_msg(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg_buf, sizeof msg_buf, fmt, ap);
    va_end(ap);
    show_message(msg_buf, true, 0);
}

void ui_msg_timed(int ms, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg_buf, sizeof msg_buf, fmt, ap);
    va_end(ap);
    show_message(msg_buf, false, ms);
}

static void draw_caption(void)
{
    if (!menu_caption)
        return;
    const char *starts[8];
    int lens[8];
    int n = wrap(menu_caption, starts, lens, 8);
    draw_msg_lines(starts, lens, 0, n, -1, false);
}

/* ---- Menus --------------------------------------------------------------- */

static void draw_cursor(int x, int y)
{
    for (int j = 0; j < 4; j++)
        gfx_fill(x + j, y + j, 1, 8 - 2 * j, COL_SEL);
}

int ui_menu(int x, int y, int w, const char *const *opts, int n, int start)
{
    int vis = n;
    int maxvis = (GFX_H - 8 - y - 10) / LINE_H;
    if (menu_caption && y + 10 + n * LINE_H > MSG_Y)
        maxvis = (MSG_Y - 4 - y - 10) / LINE_H;
    if (vis > maxvis) vis = maxvis;
    if (vis < 1) vis = 1;
    int sel = start < n ? start : 0, top = 0;
    int h = vis * LINE_H + 10;

    for (;;)
    {
        if (sel < top) top = sel;
        if (sel >= top + vis) top = sel - vis + 1;
        if (ui_scene)
            ui_scene();
        draw_caption();
        ui_box(x, y, w, h);
        for (int i = 0; i < vis && top + i < n; i++)
        {
            int ty = y + 7 + i * LINE_H;
            ui_text(x + 16, ty, opts[top + i], COL_TEXT);
            if (top + i == sel)
                draw_cursor(x + 7, ty);
        }
        if (top > 0)
            gfx_fill(x + w - 10, y + 4, 4, 2, COL_SEL);
        if (top + vis < n)
            gfx_fill(x + w - 10, y + h - 6, 4, 2, COL_SEL);
        ui_frame();
        if (in.dir == DIR_UP) { sel = (sel + n - 1) % n; buzzer_play(SND_MOVE); }
        if (in.dir == DIR_DOWN) { sel = (sel + 1) % n; buzzer_play(SND_MOVE); }
        if (in.a) { buzzer_play(SND_SELECT); return sel; }
        if (in.b) { buzzer_play(SND_BACK); return -1; }
    }
}

bool ui_yesno(const char *fmt, ...)
{
    static const char *const yn[] = { "OUI", "NON" };
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(msg_buf, sizeof msg_buf, fmt, ap);
    va_end(ap);
    show_message(msg_buf, false, 0);
    menu_caption = msg_buf;
    int r = ui_menu(170, MSG_Y - 46, 64, yn, 2, 0);
    menu_caption = NULL;
    return r == 0;
}

int ui_quantity(int max, uint32_t price)
{
    int q = 1;
    if (max < 1)
        return 0;
    for (;;)
    {
        if (ui_scene)
            ui_scene();
        draw_caption();
        ui_box(120, MSG_Y - 40, 114, 34);
        ui_text(130, MSG_Y - 30, ui_fmt("x %d", q), COL_TEXT);
        if (price)
            ui_text(170, MSG_Y - 30, ui_fmt("%lu P", (unsigned long)(price * q)), COL_TEXT);
        ui_frame();
        if (in.dir == DIR_UP || in.dir == DIR_RIGHT) { q = q % max + 1; buzzer_play(SND_MOVE); }
        if (in.dir == DIR_DOWN || in.dir == DIR_LEFT) { q = (q + max - 2) % max + 1; buzzer_play(SND_MOVE); }
        if (in.a) { buzzer_play(SND_SELECT); return q; }
        if (in.b) { buzzer_play(SND_BACK); return 0; }
    }
}

/* Variante avec texte affiché pendant le menu (boutique, choix) */
int ui_menu_caption(const char *caption, int x, int y, int w, const char *const *opts, int n, int start)
{
    menu_caption = caption;
    int r = ui_menu(x, y, w, opts, n, start);
    menu_caption = NULL;
    return r;
}

void ui_fade_out(void)
{
    for (int a = 4; a <= 32; a += 4)
    {
        if (ui_scene)
            ui_scene();
        gfx_fill_blend(0, 0, GFX_W, GFX_H, COLOR_BLACK, a);
        ui_frame();
    }
}

void ui_flash(uint16_t color, int frames)
{
    for (int i = 0; i < frames; i++)
    {
        if (ui_scene)
            ui_scene();
        if (i & 1)
            gfx_fill_blend(0, 0, GFX_W, GFX_H, color, 24);
        ui_frame();
    }
}

/* ---- Musique ------------------------------------------------------------- */

#define C4 262
#define D4 294
#define E4 330
#define F4 349
#define G4 392
#define A4 440
#define B4 494
#define C5 523
#define D5 587
#define E5 659
#define F5 698
#define G5 784
#define A5 880
#define B5 988
#define C6 1047
#define D6 1175
#define E6 1319
#define Bb4 466
#define Eb5 622
#define Ab4 415
#define Fs5 740
#define Cs5 554
#define R 0

#define Q 220   /* noire */
#define H 440
#define E 110

static const note_t mus_title[] = {
    { C5, Q }, { E5, Q }, { G5, Q }, { C6, H }, { B5, E }, { A5, E }, { G5, Q }, { E5, Q },
    { F5, Q }, { A5, Q }, { G5, H }, { R, E }, { E5, Q }, { D5, Q }, { C5, Q }, { D5, Q },
    { E5, H }, { G4, Q }, { C5, H + Q }, { R, H }, { 0, 0 }
};
static const note_t mus_town[] = {
    { E5, Q }, { G5, E }, { E5, E }, { D5, Q }, { C5, Q }, { D5, Q }, { E5, Q }, { G4, H },
    { A4, Q }, { C5, E }, { A4, E }, { G4, Q }, { E4, Q }, { F4, Q }, { G4, Q }, { C5, H },
    { R, Q }, { 0, 0 }
};
static const note_t mus_route[] = {
    { G4, E }, { C5, E }, { E5, Q }, { E5, E }, { D5, E }, { C5, Q }, { D5, E }, { E5, E },
    { F5, Q }, { E5, E }, { D5, E }, { G5, H }, { A5, E }, { G5, E }, { F5, Q }, { E5, E },
    { D5, E }, { C5, Q }, { D5, Q }, { C5, H }, { R, Q }, { 0, 0 }
};
static const note_t mus_cave[] = {
    { A4, H }, { R, E }, { C5, Q }, { B4, Q }, { E4, H }, { R, Q }, { F4, Q }, { E4, Q },
    { D4, Q }, { E4, H + Q }, { R, H }, { 0, 0 }
};
static const note_t mus_battle[] = {
    { A4, E }, { A4, E }, { C5, E }, { A4, E }, { D5, E }, { A4, E }, { E5, E }, { D5, E },
    { A4, E }, { A4, E }, { C5, E }, { A4, E }, { G5, E }, { F5, E }, { E5, E }, { D5, E },
    { F4, E }, { F4, E }, { A4, E }, { F4, E }, { C5, E }, { F4, E }, { D5, E }, { C5, E },
    { G4, E }, { G4, E }, { B4, E }, { G4, E }, { D5, E }, { E5, E }, { D5, E }, { B4, E },
    { 0, 0 }
};
static const note_t mus_trainer[] = {
    { E5, E }, { E5, E }, { G5, E }, { E5, E }, { A5, E }, { G5, E }, { E5, E }, { D5, E },
    { C5, E }, { C5, E }, { E5, E }, { C5, E }, { G5, E }, { F5, E }, { E5, E }, { D5, E },
    { F5, E }, { F5, E }, { A5, E }, { F5, E }, { C6, E }, { B5, E }, { A5, E }, { G5, E },
    { Fs5, E }, { G5, E }, { A5, E }, { B5, E }, { C6, Q }, { B5, Q }, { 0, 0 }
};
static const note_t mus_master[] = {
    { D5, E }, { F5, E }, { A5, E }, { D6, E }, { C6, E }, { A5, E }, { Bb4, Q },
    { C5, E }, { Eb5, E }, { G5, E }, { C6, E }, { Bb4, E }, { G5, E }, { A5, Q },
    { D5, E }, { F5, E }, { A5, E }, { D6, E }, { E6, E }, { D6, E }, { C6, E }, { A5, E },
    { Bb4, E }, { C5, E }, { D5, E }, { E5, E }, { F5, Q }, { E5, Q }, { 0, 0 }
};
static const note_t mus_villain[] = {
    { A4, E }, { R, E }, { A4, E }, { Bb4, E }, { A4, E }, { R, E }, { G4, E }, { A4, E },
    { E5, Q }, { D5, E }, { Cs5, E }, { D5, Q }, { A4, Q },
    { A4, E }, { R, E }, { A4, E }, { Bb4, E }, { A4, E }, { R, E }, { G4, E }, { A4, E },
    { F5, Q }, { E5, E }, { D5, E }, { E5, H }, { 0, 0 }
};
static const note_t mus_legend[] = {
    { E5, Q }, { B5, Q }, { A5, Q }, { E5, Q }, { F5, H }, { E5, Q }, { D5, Q },
    { E5, Q }, { C6, Q }, { B5, Q }, { G5, Q }, { A5, H + Q }, { R, Q }, { 0, 0 }
};
static const note_t mus_sky[] = {
    { G5, Q }, { D6, Q }, { B5, Q }, { G5, Q }, { A5, Q }, { E6, Q }, { C6, H },
    { B5, Q }, { G5, Q }, { A5, Q }, { F5, Q }, { G5, H + Q }, { R, Q }, { 0, 0 }
};

static const note_t *const musics[MUS_COUNT] = {
    NULL, mus_title, mus_town, mus_route, mus_cave, mus_battle, mus_trainer,
    mus_master, mus_villain, mus_legend, mus_sky
};

static const note_t sfx_heal[] = { { C5, 120 }, { E5, 120 }, { G5, 120 }, { C6, 120 }, { G5, 120 }, { C6, 360 }, { 0, 0 } };
static const note_t sfx_item[] = { { G5, 100 }, { C6, 100 }, { E6, 100 }, { G5, 100 }, { C6, 300 }, { 0, 0 } };
static const note_t sfx_badge[] = { { C5, 150 }, { C5, 150 }, { C5, 150 }, { G5, 450 }, { E5, 150 }, { G5, 150 }, { C6, 600 }, { 0, 0 } };
static const note_t sfx_level[] = { { E5, 90 }, { G5, 90 }, { C6, 90 }, { E6, 240 }, { 0, 0 } };
static const note_t sfx_evolve[] = { { C5, 120 }, { D5, 120 }, { E5, 120 }, { G5, 120 }, { C6, 120 }, { E6, 120 }, { G5, 120 }, { C6, 500 }, { 0, 0 } };
static const note_t sfx_catch[] = { { G4, 100 }, { C5, 100 }, { E5, 100 }, { G5, 200 }, { E5, 100 }, { G5, 400 }, { 0, 0 } };
static const note_t sfx_faint[] = { { A4, 120 }, { F4, 120 }, { D4, 120 }, { A4 / 2, 300 }, { 0, 0 } };
static const note_t sfx_bump[] = { { 110, 40 }, { 0, 0 } };
static const note_t sfx_hit[] = { { 180, 40 }, { 120, 60 }, { 0, 0 } };
static const note_t sfx_super[] = { { 300, 40 }, { 150, 40 }, { 400, 40 }, { 100, 80 }, { 0, 0 } };
static const note_t sfx_weak[] = { { 140, 60 }, { 0, 0 } };
static const note_t sfx_door[] = { { 330, 60 }, { 262, 90 }, { 0, 0 } };
static const note_t sfx_shake[] = { { 200, 50 }, { 0, 50 }, { 200, 50 }, { 0, 0 } };
static const note_t sfx_run[] = { { 400, 60 }, { 500, 60 }, { 600, 60 }, { 0, 0 } };

static const note_t *const sfxs[] = {
    sfx_heal, sfx_item, sfx_badge, sfx_level, sfx_evolve, sfx_catch, sfx_faint,
    sfx_bump, sfx_hit, sfx_super, sfx_weak, sfx_door, sfx_shake, sfx_run
};

static int cur_music = MUS_NONE;

void music_play(int m)
{
    if (m == cur_music)
        return;
    cur_music = m;
    if (m == MUS_NONE)
        buzzer_stop();
    else
        buzzer_play(musics[m]);
}

void music_tick(void)
{
    if (cur_music != MUS_NONE && !buzzer_playing())
        buzzer_play(musics[cur_music]);
}

void sfx(int s)
{
    buzzer_play(sfxs[s]);
}
