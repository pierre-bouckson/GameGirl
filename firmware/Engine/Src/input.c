#include <stdlib.h>
#include "input.h"

static joy_mv_t last_selection = {0};

joy_mv_t get_joy()
{
    joy_mv_t joy = {joy_raw_x(), joy_raw_y()};
    return joy;
}

/* Direction brute du stick, sans filtre */
static joy_mv_t raw_direction(void)
{
    int value_x = joy_raw_x() - JOY_CENTER;
    int value_y = joy_raw_y() - JOY_CENTER;
    joy_mv_t commande = {0};

    if(abs(value_x) < JOY_DEADZONE && abs(value_y) < JOY_DEADZONE) return commande;

    if(abs(value_x) > abs(value_y) * 2)
        commande.x = value_x > 0 ? 1 : -1;
    else if(abs(value_y) > abs(value_x) * 2)
        commande.y = value_y > 0 ? 1 : -1;
    return commande;
}

/* Anti-rebond d'un axe : retient la dernière direction tenue et l'instant où
 * le stick l'a quittée, pour ignorer le dépassement du centre qui suit. */
typedef struct {
    volatile int held;  /* direction tenue (-1/1), 0 au centre */
    int left;           /* direction qu'on vient de quitter */
    uint32_t left_at;   /* HAL_GetTick() au retour au centre */
} axis_filter_t;

static int filter_axis(axis_filter_t *f, int d, uint32_t now)
{
    if (d == 0)
    {
        if (f->held != 0)
        {
            f->left = f->held;
            f->left_at = now;
            f->held = 0;
        }
        return 0;
    }
    if (f->held == 0 && d == -f->left && now - f->left_at < JOY_REBOUND_MS)
        return 0;   /* rebond du ressort : pas une vraie commande */
    f->held = d;
    f->left = 0;
    return d;
}

/* Suivi à chaque milliseconde (input_tick) : un jeu qui lit le stick peu
 * souvent ne rate pas le passage au centre, et donc pas le rebond qui suit */
static axis_filter_t filter_x, filter_y;

/* Filtres des lectures analogiques : seuil bas, axes indépendants */
static axis_filter_t analog_x, analog_y;
static volatile int rebound_x, rebound_y;

static int analog_dir(uint16_t raw)
{
    int v = (int)raw - JOY_CENTER;
    return v > JOY_REBOUND_THRESHOLD ? 1 : (v < -JOY_REBOUND_THRESHOLD ? -1 : 0);
}

/* Direction ignorée en ce moment (rebond), 0 sinon */
static int analog_rebound(axis_filter_t *f, int d, uint32_t now)
{
    return filter_axis(f, d, now) == 0 && d != 0 ? d : 0;
}

void input_tick(void)
{
    uint32_t now = HAL_GetTick();
    joy_mv_t d = raw_direction();
    filter_axis(&filter_x, d.x, now);
    filter_axis(&filter_y, d.y, now);
    rebound_x = analog_rebound(&analog_x, analog_dir(joy_raw_x()), now);
    rebound_y = analog_rebound(&analog_y, analog_dir(joy_raw_y()), now);
}

int joy_rebound_x(void) { return rebound_x; }
int joy_rebound_y(void) { return rebound_y; }

joy_mv_t selection_joy()
{
    joy_mv_t commande = {filter_x.held, filter_y.held};
    return commande;
}

bool new_selection()
{
    bool new_select = false;
    /* Compare la direction (-1/0/1) et non les valeurs brutes : le bruit de
     * l'ADC reste dans la zone morte et ne change pas la direction */
    joy_mv_t joy = selection_joy();
    if (last_selection.y != joy.y && joy.y != 0) new_select = true;
    if (last_selection.x != joy.x && joy.x != 0) new_select = true;
    last_selection = joy;
    return new_select;
}

uint16_t joy_expo(uint16_t raw)
{
    /* Demi-course de chaque côté du centre : 2048 en dessous, 2047 au-dessus */
    float half = (raw < JOY_CENTER) ? JOY_CENTER : (JOY_MAX - JOY_CENTER);
    float n = ((float)raw - JOY_CENTER) / half;   /* -1..1 */

    if (n > 1.0f)
        n = 1.0f;

    /* Mélange linéaire + cube : pente (1 - JOY_EXPO) au centre, 1 aux extrêmes */
    n = (1.0f - JOY_EXPO) * n + JOY_EXPO * n * n * n;

    return (uint16_t)(JOY_CENTER + n * half + 0.5f);
}
bool button_a(void)
{
    return HAL_GPIO_ReadPin(GPIOA, GPIO_PIN_0) == GPIO_PIN_SET;
}

bool button_b(void)
{
    static bool ready = false;
    if (!ready)
    {
        /* PE2 : bouton B du PCB, pull-down externe R24 ; celui de la puce en plus
         * pour la carte DISC1, où la broche est en l'air */
        __HAL_RCC_GPIOE_CLK_ENABLE();
        GPIO_InitTypeDef gpio = {0};
        gpio.Pin = GPIO_PIN_2;
        gpio.Mode = GPIO_MODE_INPUT;
        gpio.Pull = GPIO_PULLDOWN;
        HAL_GPIO_Init(GPIOE, &gpio);
        ready = true;
    }
    return HAL_GPIO_ReadPin(GPIOE, GPIO_PIN_2) == GPIO_PIN_SET;
}
