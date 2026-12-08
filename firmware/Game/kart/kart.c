#include <math.h>
#include <stdio.h>
#include <string.h>
#include <stdbool.h>
#include "kart.h"
#include "main.h"
#include "display.h"
#include "font8x8.h"
#include "input.h"
#include "buzzer.h"
#include "easy.h"
#include "storage.h"

/* Course de karts en pseudo-3D (sol plaqué en perspective, façon « mode 7 »).
 *
 * Le circuit est une grille de cases en flash (kart_track.c) ; chaque pixel du
 * sol est recalculé à chaque image à partir de sa position dans le monde, sans
 * aucune texture en mémoire. Pour économiser la RAM, rien n'est précalculé :
 * le seul tampon est une ligne d'écran (480 octets), envoyée d'un bloc par
 * display_draw_row(). Le sol est calculé 1 pixel sur 2 en largeur.
 *
 * Monde : x vers la droite, y vers le bas, en unités (1 case = KART_TILE).
 * Angle 0 = vers +x, croissant dans le sens horaire (y vers le bas).
 * Les calculs du sol sont en virgule fixe 16.16. */

extern volatile uint8_t button_pressed;   /* main.c, EXTI0 (PA0) */

/* ---- Écran ------------------------------------------------------------------ */

#define HUD_H        16                       /* bandeau du haut : tour et temps */
#define HORIZON      112                      /* première ligne du sol */
#define GROUND_END   304                      /* bandeau du bas : vitesse et place */
#define GROUND_ROWS  (GROUND_END - HORIZON)
#define SAMPLE_W     2                        /* 1 calcul pour 2 pixels de large */
#define NB_SAMPLES   (LCD_W / SAMPLE_W)

#define MM_X  (LCD_W - 68)                    /* mini-carte, 1 pixel par case */
#define MM_Y  (HUD_H + 4)

/* ---- Caméra ----------------------------------------------------------------- */

#define FOCAL      120.0f    /* distance focale en pixels (~90° de champ) */
#define CAM_H      18.0f     /* hauteur de la caméra */
#define CAM_DIST   16.0f     /* recul derrière le kart du joueur */
#define FAR_DEPTH  1800.0f   /* plus loin, les karts ne sont pas dessinés */

/* ---- Karts ------------------------------------------------------------------ */

#define NB_RACERS  4         /* [0] = joueur */
#define KART_SIZE  8.0f      /* largeur en unités, pour le dessin et les chocs */
#define SPR_W      16
#define SPR_H      12

#define V_MAX      220.0f    /* unités/s sur la route */
#define V_GRASS    80.0f     /* dans l'herbe */
#define V_BOOST    330.0f    /* sur un accélérateur */
#define V_REVERSE  -50.0f    /* marche arrière */
#define ACCEL      150.0f
#define BRAKE      320.0f
#define DRAG       90.0f     /* ralentissement sans gaz */
#define TURN_RATE  2.5f      /* rad/s à partir de TURN_FULL_V */
#define TURN_FULL_V 60.0f
#define BOOST_S    1.2f
#define NB_LAPS    3

#define AI_LOOKAHEAD 3       /* l'IA vise 3 points (≈ 200 unités) devant elle */
#define AI_RUBBER    8.0f    /* écart (en points) au-delà duquel l'IA s'adapte */

/* Mode facile : herbe presque sans effet, IA plus lente, course plus courte */
#define KART_EASY_V_GRASS 170.0f
#define KART_EASY_AI      0.78f
#define KART_EASY_LAPS    2

#define DEBOUNCE_MS  50
#define COUNTDOWN_MS 1000
#define GO_MS        800

/* ---- Couleurs --------------------------------------------------------------- */

#define C_GRASS_A  RGB565(60, 170, 60)
#define C_GRASS_B  RGB565(50, 150, 50)
#define C_TREE     RGB565(20, 90, 30)
#define C_TREE_HI  RGB565(40, 120, 40)
#define C_ROAD_A   RGB565(110, 110, 120)
#define C_ROAD_B   RGB565(100, 100, 110)
#define C_CURB_R   RGB565(220, 40, 40)
#define C_CURB_W   RGB565(240, 240, 240)
#define C_BOOST_A  RGB565(255, 200, 40)
#define C_BOOST_B  RGB565(255, 120, 20)
#define C_MOUNT    RGB565(90, 90, 160)
#define C_HILL     RGB565(40, 120, 60)
#define C_MM_ROAD  RGB565(170, 170, 180)
#define C_PANEL    RGB565(20, 20, 50)

/* Kart vu de dos : H casque, V visière, S siège, B carrosserie, L feu,
 * K pneu, G pare-chocs, '.' transparent. H/S/B prennent la couleur du pilote. */
static const char kart_sprite[SPR_H][SPR_W + 1] = {
    "......HHHH......",
    ".....HHHHHH.....",
    ".....HVVVVH.....",
    "......HHHH......",
    "....SSSSSSSS....",
    "..BBBBBBBBBBBB..",
    "KKBBBBBBBBBBBBKK",
    "KKBLBBBBBBBBLBKK",
    "KKBBBBBBBBBBBBKK",
    "KKGGGGGGGGGGGGKK",
    "KK..GG....GG..KK",
    "KK............KK",
};

/* Carrosserie, siège, casque de chaque pilote */
static const uint16_t palettes[NB_RACERS][3] = {
    {RGB565(230, 40, 40),  RGB565(140, 20, 20),  RGB565(245, 245, 245)},   /* joueur */
    {RGB565(50, 110, 240), RGB565(25, 55, 140),  RGB565(255, 215, 60)},
    {RGB565(60, 200, 80),  RGB565(30, 110, 40),  RGB565(245, 245, 245)},
    {RGB565(250, 210, 40), RGB565(160, 120, 20), RGB565(230, 60, 60)},
};

typedef struct
{
    float x, y;        /* position, unités monde */
    float a;           /* cap, radians */
    float v;           /* vitesse le long du cap, unités/s */
    float steer;       /* braquage -1..1, pour pencher le sprite */
    float boost;       /* secondes d'accélérateur restantes */
    float skill;       /* IA : part de V_MAX visée */
    float lane;        /* IA : décalage latéral par rapport à la ligne idéale */
    int16_t wp;        /* point de la ligne idéale le plus proche */
    int8_t lap;        /* tours bouclés (0 avant la première ligne) */
    bool finished;
} racer_t;

static racer_t racers[NB_RACERS];
static uint16_t line[LCD_W];        /* seul tampon d'écran : une ligne */

static bool easy;
static int laps;
static float v_grass;
static uint32_t best;               /* meilleur temps en ms, 0 = aucun */
static uint32_t finish_ms;
static int finish_place;
static uint32_t last_bump;          /* pour ne pas répéter le son de choc */

/* ---- Outils ----------------------------------------------------------------- */

static void consume_button(void)
{
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET)
        HAL_Delay(1);
    HAL_Delay(DEBOUNCE_MS);
    button_pressed = 0;
}

static float wrap_angle(float a)
{
    while (a > (float)M_PI)  a -= 2.0f * (float)M_PI;
    while (a < -(float)M_PI) a += 2.0f * (float)M_PI;
    return a;
}

static float clampf(float v, float lo, float hi)
{
    return (v < lo) ? lo : (v > hi) ? hi : v;
}

static void fmt_time(char *buf, size_t size, uint32_t ms)
{
    snprintf(buf, size, "%lu:%02lu.%lu", (unsigned long)(ms / 60000),
             (unsigned long)((ms / 1000) % 60), (unsigned long)((ms / 100) % 10));
}

static void fill_rect(int x, int y, int w, int h, uint16_t color)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++)
            display_draw_pixel(i, j, color);
}

/* Texte agrandi (police 8x8 x scale), fond transparent, avec ombre */
static void draw_big(int x, int y, const char *s, int scale, uint16_t color)
{
    for (int pass = 0; pass < 2; pass++)
    {
        int off = pass ? 0 : (scale + 1) / 2;
        uint16_t c = pass ? color : COLOR_BLACK;
        int cx = x;

        for (const char *p = s; *p; p++, cx += FONT_W * scale)
        {
            const uint8_t *glyph = font8x8[(uint8_t)*p - FONT_FIRST_CHAR];
            for (int r = 0; r < FONT_H; r++)
                for (int col = 0; col < FONT_W; col++)
                    if (glyph[r] & (1 << col))
                        fill_rect(cx + col * scale + off, y + r * scale + off, scale, scale, c);
        }
    }
}

static void draw_big_centered(int y, const char *s, int scale, uint16_t color)
{
    draw_big((LCD_W - (int)strlen(s) * FONT_W * scale) / 2, y, s, scale, color);
}

static void draw_centered(int y, const char *s, uint16_t fg, uint16_t bg)
{
    display_draw_string((LCD_W - strlen(s) * FONT_W) / 2, y, s, fg, bg);
}

/* ---- Circuit ---------------------------------------------------------------- */

/* Hors de la grille : forêt */
static inline char tile(int tx, int ty)
{
    if ((unsigned)tx >= KART_MAP_N || (unsigned)ty >= KART_MAP_N)
        return 'T';
    return kart_map[ty][tx];
}

static inline bool is_road(char c)
{
    return c == '#' || c == '=' || c == '*';
}

static char tile_at(float x, float y)
{
    return tile((int)floorf(x / KART_TILE), (int)floorf(y / KART_TILE));
}

static bool solid(float x, float y)
{
    return tile_at(x, y) == 'T';
}

/* Couleur du sol au point (wx, wy) en 16.16. Une case fait 32 unités, donc
 * 2^21 en 16.16 : >> 21 donne la case, (>> 16) & 31 la position dedans. */
static inline uint16_t ground_color(int32_t wx, int32_t wy)
{
    int tx = wx >> 21, ty = wy >> 21;
    int u = (wx >> 16) & 31, v = (wy >> 16) & 31;

    switch (tile(tx, ty))
    {
        case '#':
            /* Vibreur rouge et blanc sur 3 unités le long de l'herbe */
            if ((u < 3 && !is_road(tile(tx - 1, ty))) || (u > 28 && !is_road(tile(tx + 1, ty))) ||
                (v < 3 && !is_road(tile(tx, ty - 1))) || (v > 28 && !is_road(tile(tx, ty + 1))))
                return (((wx + wy) >> 19) & 1) ? C_CURB_R : C_CURB_W;
            return (((wx >> 20) ^ (wy >> 20)) & 1) ? C_ROAD_A : C_ROAD_B;

        case '=':   /* damier de 8 unités */
            return (((wx >> 19) ^ (wy >> 19)) & 1) ? COLOR_WHITE : COLOR_BLACK;

        case '*':
            return (((wx + wy) >> 19) & 1) ? C_BOOST_A : C_BOOST_B;

        case 'T':   /* arbre vu de dessus : disque sombre, cœur plus clair */
        {
            int du = u - 16, dv = v - 16, d = du * du + dv * dv;
            if (d < 64)  return C_TREE_HI;
            if (d < 200) return C_TREE;
        }
        /* fall through : herbe autour de l'arbre */
        default:    /* herbe en damier de 64 unités */
            return (((wx >> 22) ^ (wy >> 22)) & 1) ? C_GRASS_A : C_GRASS_B;
    }
}

/* ---- Rendu ------------------------------------------------------------------ */

static void draw_black_rows(int y0, int y1)
{
    memset(line, 0, sizeof line);
    for (int y = y0; y < y1; y++)
        display_draw_row(y, line);
}

/* Ciel en dégradé, montagnes et collines qui défilent avec le cap. Les
 * multiplicateurs de l'angle sont entiers : le décor fait le tour complet. */
static void render_sky(float ca)
{
    uint8_t mount[NB_SAMPLES], hill[NB_SAMPLES];

    for (int i = 0; i < NB_SAMPLES; i++)
    {
        float ang = ca + atanf(((i + 0.5f) * SAMPLE_W - LCD_W / 2) / FOCAL);
        float m = 20.0f + 9.0f * sinf(ang * 3.0f) + 6.0f * sinf(ang * 7.0f + 1.0f)
                + 3.0f * sinf(ang * 13.0f + 2.0f);
        float h = 7.0f + 4.0f * sinf(ang * 5.0f + 3.0f) + 2.0f * sinf(ang * 11.0f);
        mount[i] = (uint8_t)m;
        hill[i]  = (uint8_t)h;
    }

    for (int y = HUD_H; y < HORIZON; y++)
    {
        int t = (y - HUD_H) * 255 / (HORIZON - HUD_H);
        uint16_t sky = RGB565(40 + t / 2, 80 + t / 2, 200 + t / 5);
        int alt = HORIZON - y;   /* hauteur au-dessus de l'horizon */

        for (int i = 0; i < NB_SAMPLES; i++)
        {
            uint16_t c = (alt <= hill[i]) ? C_HILL : (alt <= mount[i]) ? C_MOUNT : sky;
            line[2 * i] = line[2 * i + 1] = c;
        }
        display_draw_row(y, line);
    }
}

/* Sol en perspective : la ligne r de l'écran voit le sol à la profondeur
 * CAM_H * FOCAL / (r + 0.5). On part du bord gauche de cette ligne dans le
 * monde et on avance d'un pas constant vers la droite de la caméra. */
static void render_ground(float camx, float camy, float ca)
{
    float c = cosf(ca), s = sinf(ca);

    for (int r = 0; r < GROUND_ROWS; r++)
    {
        float z = CAM_H * FOCAL / (r + 0.5f);
        float step = z * SAMPLE_W / FOCAL;
        float sx = -s * step, sy = c * step;          /* vecteur droite de la caméra */
        float x0 = camx + c * z - sx * (NB_SAMPLES / 2 - 0.5f);
        float y0 = camy + s * z - sy * (NB_SAMPLES / 2 - 0.5f);

        int32_t wx = (int32_t)(x0 * 65536.0f), wy = (int32_t)(y0 * 65536.0f);
        int32_t dx = (int32_t)(sx * 65536.0f), dy = (int32_t)(sy * 65536.0f);

        for (int i = 0; i < NB_SAMPLES; i++)
        {
            uint16_t col = ground_color(wx, wy);
            line[2 * i] = line[2 * i + 1] = col;
            wx += dx;
            wy += dy;
        }
        display_draw_row(HORIZON + r, line);
    }
}

/* Sprite de kart de w pixels de large, centré en cx, posé sur la ligne bottom.
 * lean décale le pilote d'un pixel du sprite dans le sens du virage. */
static void draw_kart(int cx, int bottom, int w, const uint16_t *pal, int lean)
{
    int h = w * SPR_H / SPR_W;
    if (h < 1)
        h = 1;

    for (int j = 0; j < h; j++)
    {
        int y = bottom - h + 1 + j;
        if (y < HUD_H || y >= GROUND_END)
            continue;

        int sr = j * SPR_H / h;
        int shift = (sr < 5) ? lean : 0;

        for (int i = 0; i < w; i++)
        {
            int x = cx - w / 2 + i;
            int sc = i * SPR_W / w - shift;
            if (x < 0 || x >= LCD_W || sc < 0 || sc >= SPR_W)
                continue;

            uint16_t col;
            switch (kart_sprite[sr][sc])
            {
                case 'B': col = pal[0]; break;
                case 'S': col = pal[1]; break;
                case 'H': col = pal[2]; break;
                case 'V': col = RGB565(20, 30, 60); break;
                case 'L': col = RGB565(255, 60, 40); break;
                case 'K': col = RGB565(25, 25, 25); break;
                case 'G': col = RGB565(150, 150, 160); break;
                default:  continue;   /* transparent */
            }
            display_draw_pixel(x, y, col);
        }
    }
}

/* Projette chaque kart dans la vue et les dessine du plus loin au plus proche */
static void draw_racers(float camx, float camy, float ca)
{
    float c = cosf(ca), s = sinf(ca);
    float depth[NB_RACERS], lat[NB_RACERS];
    int order[NB_RACERS], n = 0;

    for (int i = 0; i < NB_RACERS; i++)
    {
        float rx = racers[i].x - camx, ry = racers[i].y - camy;
        depth[i] = rx * c + ry * s;
        lat[i]   = -rx * s + ry * c;
        if (depth[i] < 4.0f || depth[i] > FAR_DEPTH)
            continue;

        /* tri par insertion, le plus loin d'abord */
        int k = n++;
        while (k > 0 && depth[order[k - 1]] < depth[i])
        {
            order[k] = order[k - 1];
            k--;
        }
        order[k] = i;
    }

    for (int k = 0; k < n; k++)
    {
        int i = order[k];
        float scale = FOCAL / depth[i];
        int w = (int)(KART_SIZE * scale * 1.1f);   /* le sprite déborde un peu de la boîte de choc */
        if (w < 2)
            continue;

        int sx = LCD_W / 2 + (int)(lat[i] * scale);
        int sy = HORIZON + (int)(CAM_H * scale - 0.5f);
        int lean = (racers[i].steer > 0.3f) ? 1 : (racers[i].steer < -0.3f) ? -1 : 0;
        draw_kart(sx, sy, w, palettes[i], lean);
    }
}

static void draw_minimap(void)
{
    for (int ty = 0; ty < KART_MAP_N; ty++)
        for (int tx = 0; tx < KART_MAP_N; tx++)
        {
            char c = kart_map[ty][tx];
            if (is_road(c))
                display_draw_pixel(MM_X + tx, MM_Y + ty, (c == '=') ? COLOR_WHITE : C_MM_ROAD);
        }

    /* Le joueur en dernier, par-dessus les autres */
    for (int i = NB_RACERS - 1; i >= 0; i--)
    {
        int px = MM_X + (int)(racers[i].x / KART_TILE);
        int py = MM_Y + (int)(racers[i].y / KART_TILE);
        if (i == 0)
            fill_rect(px - 2, py - 2, 5, 5, COLOR_WHITE);
        fill_rect(px - 1, py - 1, 3, 3, palettes[i][0]);
    }
}

/* Avancement dans la course, en points de la ligne idéale */
static float progress(const racer_t *k)
{
    int n = (k->wp + 1) % KART_NB_WPS;
    float ax = kart_wps[k->wp][0], ay = kart_wps[k->wp][1];
    float dx = kart_wps[n][0] - ax, dy = kart_wps[n][1] - ay;
    float t = ((k->x - ax) * dx + (k->y - ay) * dy) / (dx * dx + dy * dy);
    return k->lap * KART_NB_WPS + k->wp + clampf(t, 0.0f, 1.0f);
}

static int place_of(int idx)
{
    float p = progress(&racers[idx]);
    int place = 1;
    for (int i = 0; i < NB_RACERS; i++)
        if (i != idx && progress(&racers[i]) > p)
            place++;
    return place;
}

static void place_text(char *buf, size_t size, int place)
{
    if (place == 1)
        snprintf(buf, size, "1er");
    else
        snprintf(buf, size, "%de", place);
}

static void draw_hud(uint32_t race_ms)
{
    char text[24];
    racer_t *p = &racers[0];

    draw_black_rows(0, HUD_H);
    draw_black_rows(GROUND_END, LCD_H);

    int lap = p->lap < 1 ? 1 : (p->lap > laps ? laps : p->lap);
    snprintf(text, sizeof text, "TOUR %d/%d", lap, laps);
    display_draw_string(4, 4, text, COLOR_WHITE, COLOR_BLACK);

    fmt_time(text, sizeof text, race_ms);
    display_draw_string(LCD_W - 4 - strlen(text) * FONT_W, 4, text, COLOR_YELLOW, COLOR_BLACK);

    /* Jauge de vitesse, orange pendant un accélérateur */
    int w = (int)(clampf(p->v, 0.0f, V_BOOST) * 140.0f / V_BOOST);
    fill_rect(4, GROUND_END + 4, 142, 8, COLOR_DARKGRAY);
    fill_rect(5, GROUND_END + 5, w, 6, p->boost > 0 ? C_BOOST_B : COLOR_GREEN);

    place_text(text, sizeof text, place_of(0));
    draw_big(LCD_W - 4 - (int)strlen(text) * 16, GROUND_END, text, 2, COLOR_WHITE);
}

/* Vue derrière le joueur, avec ou sans bandeaux et mini-carte */
static void render_scene(bool hud, uint32_t race_ms)
{
    racer_t *p = &racers[0];
    float camx = p->x - cosf(p->a) * CAM_DIST;
    float camy = p->y - sinf(p->a) * CAM_DIST;

    render_sky(p->a);
    render_ground(camx, camy, p->a);
    draw_racers(camx, camy, p->a);

    if (hud)
    {
        draw_minimap();
        draw_hud(race_ms);
    }
    else
    {
        draw_black_rows(0, HUD_H);
        draw_black_rows(GROUND_END, LCD_H);
    }
}

/* ---- Course ----------------------------------------------------------------- */

static int nearest_wp(float x, float y)
{
    int best_i = 0;
    float best_d = 1e30f;
    for (int i = 0; i < KART_NB_WPS; i++)
    {
        float dx = kart_wps[i][0] - x, dy = kart_wps[i][1] - y;
        float d = dx * dx + dy * dy;
        if (d < best_d)
        {
            best_d = d;
            best_i = i;
        }
    }
    return best_i;
}

static void race_init(void)
{
    /* Grille juste avant la ligne d'arrivée (x = 512..544), le joueur derrière */
    static const float grid[NB_RACERS][2] = {{420, 280}, {470, 232}, {470, 280}, {420, 232}};
    static const float skill[NB_RACERS] = {1.0f, 0.97f, 0.92f, 0.88f};
    static const float lane[NB_RACERS] = {0.0f, -26.0f, 26.0f, 0.0f};

    for (int i = 0; i < NB_RACERS; i++)
    {
        racer_t *k = &racers[i];
        memset(k, 0, sizeof *k);
        k->x = grid[i][0];
        k->y = grid[i][1];
        k->skill = skill[i] * (easy ? KART_EASY_AI : 1.0f);
        k->lane = lane[i];
        k->wp = nearest_wp(k->x, k->y);   /* fin de la boucle : tour 0 */
    }
}

static float dist2_wp(const racer_t *k, int i)
{
    float dx = kart_wps[i][0] - k->x, dy = kart_wps[i][1] - k->y;
    return dx * dx + dy * dy;
}

/* Suit le point le plus proche de la ligne idéale ; passer du dernier au
 * premier boucle un tour (et le défait en marche arrière) */
static void update_progress(racer_t *k, uint32_t race_ms)
{
    int next = (k->wp + 1) % KART_NB_WPS;
    int prev = (k->wp + KART_NB_WPS - 1) % KART_NB_WPS;
    float d = dist2_wp(k, k->wp);

    if (dist2_wp(k, next) < d)
    {
        k->wp = next;
        if (next == 0)
        {
            k->lap++;
            if (k == &racers[0] && k->lap >= 2 && k->lap <= laps)
                buzzer_play(SND_SELECT);   /* nouveau tour */
        }
    }
    else if (dist2_wp(k, prev) < d)
    {
        if (k->wp == 0)
            k->lap--;
        k->wp = prev;
    }

    if (!k->finished && k->lap > laps)
    {
        k->finished = true;
        if (k == &racers[0])
        {
            finish_ms = race_ms;
            finish_place = 1;
            for (int i = 1; i < NB_RACERS; i++)
                if (racers[i].finished)
                    finish_place++;
        }
    }
}

/* Vitesse, virage et déplacement d'un kart, avec les arbres comme murs.
 * vcap = vitesse maximale sur la route (IA : selon son niveau). */
static void kart_physics(racer_t *k, bool gas, bool brake, float steer, float vcap, float dt)
{
    char c = tile_at(k->x, k->y);
    float vsurf = is_road(c) ? vcap : v_grass;

    if (c == '*')
    {
        if (k->boost <= 0 && k == &racers[0])
            buzzer_play(SND_POINT);
        k->boost = BOOST_S;
    }

    if (k->boost > 0)
    {
        k->boost -= dt;
        k->v += ACCEL * 3.0f * dt;
        if (k->v > V_BOOST)
            k->v = V_BOOST;
    }
    else if (brake)
    {
        k->v -= BRAKE * dt;
        if (k->v < V_REVERSE)
            k->v = V_REVERSE;
    }
    else if (gas)
    {
        if (k->v < vsurf)
            k->v = (k->v + ACCEL * dt > vsurf) ? vsurf : k->v + ACCEL * dt;
    }
    else
    {
        float drop = DRAG * dt;
        k->v = (fabsf(k->v) <= drop) ? 0.0f : k->v - copysignf(drop, k->v);
    }

    /* Herbe ou fin d'accélérateur : retour progressif à la vitesse permise */
    if (k->boost <= 0 && k->v > vsurf)
    {
        k->v -= BRAKE * dt;
        if (k->v < vsurf)
            k->v = vsurf;
    }

    /* On ne tourne pas à l'arrêt, et le volant s'inverse en marche arrière */
    float grip = clampf(fabsf(k->v) / TURN_FULL_V, 0.0f, 1.0f);
    k->a = wrap_angle(k->a + steer * TURN_RATE * grip * dt * (k->v < 0 ? -1.0f : 1.0f));
    k->steer = steer;

    float nx = k->x + cosf(k->a) * k->v * dt;
    float ny = k->y + sinf(k->a) * k->v * dt;

    if (!solid(nx, ny))
    {
        k->x = nx;
        k->y = ny;
    }
    else if (!solid(nx, k->y))   /* glisse le long de l'arbre */
    {
        k->x = nx;
        k->v *= 0.7f;
    }
    else if (!solid(k->x, ny))
    {
        k->y = ny;
        k->v *= 0.7f;
    }
    else
    {
        k->v = -0.3f * k->v;   /* rebond */
        if (k == &racers[0])
            buzzer_play(SND_HIT);
    }
}

static void player_control(float dt)
{
    uint16_t jx = joy_raw_x();
    bool gas = HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET ||
               jx > JOY_CENTER + JOY_DEADZONE;                    /* A ou stick en haut */
    bool brake = jx < JOY_CENTER - JOY_DEADZONE;                  /* stick en bas */

    /* Volant analogique : axe Y (1 = droite), courbe expo pour la précision */
    float steer = ((float)joy_expo(joy_raw_y()) - JOY_CENTER) / (JOY_MAX - JOY_CENTER);
    steer = clampf(steer, -1.0f, 1.0f);
    if (fabsf(steer) < 0.08f)
        steer = 0.0f;

    kart_physics(&racers[0], gas, brake, steer, V_MAX, dt);
}

/* L'IA vise un point de la ligne idéale un peu devant elle, décalé sur sa
 * voie, et ralentit dans les virages serrés. Elle s'adapte à l'écart avec le
 * joueur pour que la course reste disputée. */
static void ai_control(racer_t *k, float player_prog, float dt)
{
    int t = (k->wp + AI_LOOKAHEAD) % KART_NB_WPS;
    int t2 = (t + 1) % KART_NB_WPS;
    float dx = kart_wps[t2][0] - kart_wps[t][0], dy = kart_wps[t2][1] - kart_wps[t][1];
    float len = sqrtf(dx * dx + dy * dy);
    float tx = kart_wps[t][0] - dy / len * k->lane;
    float ty = kart_wps[t][1] + dx / len * k->lane;

    float diff = wrap_angle(atan2f(ty - k->y, tx - k->x) - k->a);
    float steer = clampf(diff * 3.0f, -1.0f, 1.0f);

    float cap = V_MAX * k->skill;
    float gap = progress(k) - player_prog;
    if (gap > AI_RUBBER)
        cap *= 0.88f;
    else if (gap < -AI_RUBBER)
        cap *= 1.08f;
    if (fabsf(diff) > 0.5f)
        cap *= 0.8f;

    kart_physics(k, true, false, steer, cap, dt);
}

/* Chocs entre karts : on les écarte et ils perdent un peu de vitesse */
static void collide_karts(void)
{
    for (int i = 0; i < NB_RACERS; i++)
        for (int j = i + 1; j < NB_RACERS; j++)
        {
            racer_t *a = &racers[i], *b = &racers[j];
            float dx = b->x - a->x, dy = b->y - a->y;
            float d2 = dx * dx + dy * dy;
            if (d2 >= KART_SIZE * KART_SIZE || d2 < 0.01f)
                continue;

            float d = sqrtf(d2);
            float push = (KART_SIZE - d) / 2.0f;
            float nx = dx / d * push, ny = dy / d * push;

            if (!solid(a->x - nx, a->y - ny))
            {
                a->x -= nx;
                a->y -= ny;
            }
            if (!solid(b->x + nx, b->y + ny))
            {
                b->x += nx;
                b->y += ny;
            }
            a->v *= 0.92f;
            b->v *= 0.92f;

            if (i == 0 && HAL_GetTick() - last_bump > 300)
            {
                last_bump = HAL_GetTick();
                buzzer_play(SND_HIT);
            }
        }
}

static void countdown(void)
{
    static const char *const steps[] = {"3", "2", "1"};

    for (int n = 0; n < 3; n++)
    {
        uint32_t t0 = HAL_GetTick();
        buzzer_tone(440, 150);
        while (HAL_GetTick() - t0 < COUNTDOWN_MS)
        {
            render_scene(true, 0);
            draw_big_centered(140, steps[n], 6, COLOR_YELLOW);
            display_swap();
        }
    }
    buzzer_tone(880, 400);
}

static void race(void)
{
    race_init();
    countdown();

    uint32_t start = HAL_GetTick(), last = start;

    while (!racers[0].finished)
    {
        uint32_t now = HAL_GetTick();
        uint32_t race_ms = now - start;
        float dt = (now - last) / 1000.0f;
        last = now;
        if (dt > 0.05f)
            dt = 0.05f;   /* après un message de batterie, pas de saut */

        button_pressed = 0;   /* A sert d'accélérateur, lu directement sur PA0 */

        float player_prog = progress(&racers[0]);
        player_control(dt);
        for (int i = 1; i < NB_RACERS; i++)
            ai_control(&racers[i], player_prog, dt);
        collide_karts();
        for (int i = 0; i < NB_RACERS; i++)
            update_progress(&racers[i], race_ms);

        render_scene(true, race_ms);
        if (race_ms < GO_MS)
            draw_big_centered(140, "GO!", 6, COLOR_GREEN);
        display_swap();
    }
}

static void results(void)
{
    char text[24], t[12];
    bool record = !easy && (best == 0 || finish_ms < best);   /* pas de record en mode facile */

    if (record)
    {
        best = finish_ms;
        storage_set(STORAGE_BEST_KART, best);
    }

    render_scene(true, finish_ms);
    fill_rect(20, 100, LCD_W - 40, 136, C_PANEL);
    draw_big_centered(110, "ARRIVEE", 3, COLOR_YELLOW);

    place_text(t, sizeof t, finish_place);
    snprintf(text, sizeof text, "%s / %d", t, NB_RACERS);
    draw_big_centered(146, text, 2, finish_place == 1 ? COLOR_YELLOW : COLOR_WHITE);

    fmt_time(t, sizeof t, finish_ms);
    snprintf(text, sizeof text, "TEMPS %s", t);
    draw_centered(176, text, COLOR_WHITE, C_PANEL);

    if (easy)
        draw_centered(192, "FACILE", EASY_COLOR, C_PANEL);
    else if (record)
        draw_centered(192, "NOUVEAU RECORD !", COLOR_GREEN, C_PANEL);
    else
    {
        fmt_time(t, sizeof t, best);
        snprintf(text, sizeof text, "RECORD %s", t);
        draw_centered(192, text, COLOR_LIGHTGRAY, C_PANEL);
    }
    draw_centered(216, "A : CONTINUER", COLOR_CYAN, C_PANEL);
    display_swap();

    buzzer_play(finish_place == 1 ? SND_WIN : (finish_place == NB_RACERS ? SND_LOSE : SND_POINT));

    consume_button();   /* A était sans doute tenu pour accélérer */
    while (!button_pressed)
        HAL_Delay(1);   /* HAL_Delay : START reste actif */
    consume_button();
}

static void title(void)
{
    char text[24], t[12];

    race_init();
    render_scene(false, 0);
    draw_big_centered(36, "KART", 6, C_BOOST_A);

    fill_rect(20, 180, LCD_W - 40, 92, C_PANEL);
    draw_centered(190, "A / HAUT : ACCELERER", COLOR_WHITE, C_PANEL);
    draw_centered(204, "BAS : FREINER", COLOR_WHITE, C_PANEL);
    draw_centered(218, "GAUCHE/DROITE : TOURNER", COLOR_WHITE, C_PANEL);

    if (easy)
        draw_centered(240, "FACILE", EASY_COLOR, C_PANEL);
    else if (best)
    {
        fmt_time(t, sizeof t, best);
        snprintf(text, sizeof text, "RECORD %s", t);
        draw_centered(240, text, COLOR_YELLOW, C_PANEL);
    }
    draw_centered(256, "A : JOUER", COLOR_CYAN, C_PANEL);
    display_swap();

    consume_button();
    while (!button_pressed)
        HAL_Delay(1);
    buzzer_play(SND_SELECT);
    consume_button();
}

void menu_kart(void)
{
    easy = easy_mode();
    laps = easy ? KART_EASY_LAPS : NB_LAPS;
    v_grass = easy ? KART_EASY_V_GRASS : V_GRASS;

    uint32_t v = storage_get(STORAGE_BEST_KART);
    best = (v == STORAGE_EMPTY) ? 0 : v;

    while (1)
    {
        title();
        race();
        results();
    }
}
