#ifndef __GFX_H
#define __GFX_H

#include <stdint.h>
#include "display.h"

/* Moteur de rendu logiciel pour les jeux qui redessinent tout l'écran à
 * chaque image (Turbo Kart) :
 *
 *  - on dessine dans gfx_fb, une image de 240 x 320 en SRAM interne (accès
 *    sans attente, lecture-modification-écriture possible pour les ombres et
 *    la transparence), dans le sens normal (x à droite, y vers le bas) ;
 *  - gfx_present() la copie d'un bloc dans le back buffer en SDRAM (avec la
 *    rotation de 180° de l'écran) puis appelle display_swap().
 *
 * Les autres jeux continuent d'utiliser directement display_draw_*.
 *
 * Coût : 150 Ko de SRAM, réservés en permanence. */

/* Gros tableaux de travail en CCM-RAM (voir .ccmbss dans le script de link) :
 * non initialisés au démarrage, à remplir avant usage */
#ifdef __arm__
#define CCM_BSS __attribute__((section(".ccmbss")))
#else
#define CCM_BSS
#endif

#define GFX_W LCD_W
#define GFX_H LCD_H

extern uint16_t gfx_fb[GFX_H][GFX_W];

/* Mélange RGB565 : alpha sur 0..32 (32 = a seul, 0 = b seul) */
static inline uint16_t gfx_blend(uint16_t a, uint16_t b, uint32_t alpha)
{
    uint32_t xa = (a | ((uint32_t)a << 16)) & 0x07E0F81FUL;
    uint32_t xb = (b | ((uint32_t)b << 16)) & 0x07E0F81FUL;
    uint32_t x = ((xa * alpha + xb * (32 - alpha)) >> 5) & 0x07E0F81FUL;
    return (uint16_t)(x | (x >> 16));
}

/* Copie gfx_fb à l'écran et échange les buffers (voir display_swap) */
void gfx_present(void);

void gfx_clear(uint16_t color);
void gfx_fill(int x, int y, int w, int h, uint16_t color);
void gfx_fill_blend(int x, int y, int w, int h, uint16_t color, uint32_t alpha);
void gfx_vgradient(int x, int y, int w, int h, uint16_t top, uint16_t bottom);
void gfx_frame(int x, int y, int w, int h, uint16_t color);   /* contour d'un pixel */

/* Ellipse assombrie (ombre portée), alpha 0..32 = opacité de l'ombre */
void gfx_shadow(int cx, int cy, int rx, int ry, uint32_t alpha);
/* Disque plein */
void gfx_disc(int cx, int cy, int r, uint16_t color);

/* Sprite 8 bits par pixel (0 = transparent) agrandi ou réduit à dw x dh,
 * coin haut-gauche en (x, y), retourné horizontalement si flip. Si fog > 0,
 * chaque pixel est mélangé à fog_color (fog sur 0..32). */
void gfx_sprite(const uint8_t *pix, int w, int h, int x, int y, int dw, int dh,
                int flip, const uint16_t *pal, uint16_t fog_color, uint32_t fog);

/* Texte avec la police 8 x 8, lissée par scale2x aux échelles 2 et plus,
 * espacement proportionnel. Dégradé vertical de top à bottom, contour
 * (outline = GFX_NONE pour aucun) et ombre portée d'un pixel. Renvoie la
 * largeur en pixels. */
#define GFX_NONE 0xFFFFFFFFUL
int gfx_text(int x, int y, const char *s, int scale, uint16_t top, uint16_t bottom, uint32_t outline);
int gfx_text_width(const char *s, int scale);
/* Centré horizontalement sur cx */
void gfx_text_center(int cx, int y, const char *s, int scale, uint16_t top, uint16_t bottom, uint32_t outline);

#endif /* __GFX_H */
