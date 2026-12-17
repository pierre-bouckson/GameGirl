#include <string.h>
#include "main.h"
#include "display.h"
#include "font8x8.h"
#include "input.h"
#include "buzzer.h"
#include "storage.h"
#include "secret.h"

extern volatile uint8_t button_pressed;

#define PIN_LEN      4
#define FRAME_MS     30
#define DEBOUNCE_MS  50
#define RESULT_MS    1500

#define DIGIT_W      3      /* boîte d'un chiffre, en cases */
#define DIGIT_STEP   5      /* écart entre deux boîtes */
#define DIGIT_COL    6      /* 4 boîtes centrées sur les 30 colonnes */
#define DIGIT_ROW    17

#define COLOR_TITLE  RGB565(210, 80, 215)
#define COLOR_LABEL  RGB565(150, 150, 170)
#define COLOR_BOX    RGB565(50, 50, 65)
#define COLOR_OK     RGB565(80, 220, 100)

_Static_assert(sizeof(SECRET_PIN) == PIN_LEN + 1, "SECRET_PIN doit avoir 4 chiffres");

bool filou_unlocked(void)
{
    return storage_get(STORAGE_FILOU_UNLOCK) == 1;   /* jamais écrit = caché */
}

static void draw_centered(uint8_t row, const char *text, uint16_t fg)
{
    uint16_t col = (LCD_W / FONT_W - strlen(text)) / 2;
    display_draw_string(col * FONT_W, row * FONT_H, text, fg, COLOR_BLACK);
}

static void consume_button(void)
{
    while (HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET)
        HAL_Delay(1);
    HAL_Delay(DEBOUNCE_MS);
    button_pressed = 0;
}

static void draw_screen(const char *pin, uint8_t pos)
{
    display_clear(COLOR_BLACK);
    draw_centered(2, "CODE PIN", COLOR_TITLE);
    draw_centered(3, "--------", COLOR_TITLE);

    for (uint8_t i = 0; i < PIN_LEN; i++)
    {
        uint16_t col = DIGIT_COL + i * DIGIT_STEP;
        uint16_t fg = (i == pos) ? COLOR_BLACK : COLOR_WHITE;
        uint16_t bg = (i == pos) ? COLOR_TITLE : COLOR_BOX;
        char mid[DIGIT_W + 1] = {' ', pin[i], ' ', '\0'};

        display_draw_string(col * FONT_W, (DIGIT_ROW - 1) * FONT_H, "   ", fg, bg);
        display_draw_string(col * FONT_W, DIGIT_ROW * FONT_H, mid, fg, bg);
        display_draw_string(col * FONT_W, (DIGIT_ROW + 1) * FONT_H, "   ", fg, bg);
    }

    draw_centered(34, "HAUT/BAS : CHIFFRE", COLOR_LABEL);
    draw_centered(36, "GAUCHE/DROITE : POSITION", COLOR_LABEL);
    draw_centered(38, "BOUTON : VALIDER", COLOR_LABEL);
    display_swap();
}

static void show_result(const char *text, uint16_t color, const note_t *sound)
{
    display_clear(COLOR_BLACK);
    draw_centered(19, text, color);
    display_swap();
    buzzer_play(sound);
    HAL_Delay(RESULT_MS);
    button_pressed = 0;   /* un appui pendant le message ne quitte pas les réglages */
}

void menu_secret(void)
{
    char pin[PIN_LEN + 1] = "0000";
    uint8_t pos = 0;

    button_pressed = 0;
    draw_screen(pin, pos);

    while (!button_pressed)
    {
        if (new_selection())
        {
            joy_mv_t mv = selection_joy();

            if (mv.x != 0)   /* X = 1 = haut = chiffre suivant, en boucle */
                pin[pos] = '0' + (pin[pos] - '0' + (mv.x == 1 ? 1 : 9)) % 10;
            else if (mv.y == 1 && pos < PIN_LEN - 1)
                pos++;
            else if (mv.y == -1 && pos > 0)
                pos--;
            buzzer_play(SND_MOVE);
            draw_screen(pin, pos);
        }
        HAL_Delay(FRAME_MS);
    }
    consume_button();

    if (strcmp(pin, SECRET_PIN) != 0)
    {
        show_result("CODE FAUX", COLOR_RED, SND_LOSE);
        return;
    }

    bool unlock = !filou_unlocked();
    storage_set(STORAGE_FILOU_UNLOCK, unlock ? 1 : 0);
    if (unlock)
        show_result("FILOU EST DEBLOQUE !", COLOR_OK, SND_WIN);
    else
        show_result("FILOU EST CACHE", COLOR_LABEL, SND_BACK);
}
