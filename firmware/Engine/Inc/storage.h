#ifndef __STORAGE_H
#define __STORAGE_H

#include <stdint.h>

/* Sauvegardes persistantes (réglages et records), toutes dans le secteur 11
 * de la flash (0x080E0000, 128 Ko). Ce secteur existe sur le STM32F429ZIT6
 * (2 Mo) comme sur le ZGT6 (1 Mo) : le même binaire marche sur les deux.
 * Le linker limite le programme aux secteurs 0 à 10 (896 Ko).
 *
 * Le secteur est un journal : chaque storage_set() ajoute un enregistrement
 * (clé, valeur) à la suite, sans effacer. Il n'est effacé (et compacté) que
 * quand il est plein, soit environ 16 000 écritures : seule cette écriture-là
 * bloque ~1 à 2 s.
 *
 * storage_get() renvoie STORAGE_EMPTY pour une clé jamais écrite, comme une
 * flash effacée. */

#define STORAGE_EMPTY 0xFFFFFFFFUL

typedef enum {
    STORAGE_EASY = 0,       /* mode facile : 1 = actif */
    STORAGE_MUTE,           /* ancien son coupé (1 = muet), lu seulement si STORAGE_VOLUME est vide */
    STORAGE_BACKLIGHT,      /* luminosité 1..10 */
    STORAGE_BEST_FLAPPY,
    STORAGE_BEST_TETRIS,
    STORAGE_BEST_SNAKE,
    STORAGE_BEST_2048,
    STORAGE_BEST_KART,      /* obsolète (premier Kart) : ne plus utiliser */
    STORAGE_BEST_KART_T1,   /* obsolète (Turbo Kart, Vallée Verte) : ne plus utiliser */
    STORAGE_BEST_KART_T2,   /* obsolète (Turbo Kart, Dunes Dorées) : ne plus utiliser */
    STORAGE_BEST_FILOU,     /* Filou, meilleur score */
    STORAGE_FILOU_LEVEL,    /* obsolète (Filou à 6 niveaux), repris par STORAGE_FILOU_PROGRESS */
    STORAGE_FILOU_PROGRESS, /* obsolète (Filou à 8 mondes), repris par STORAGE_FILOU_PROGRESS2 */
    STORAGE_FILOU_STARS1,   /* Filou, 1re étoile de chaque niveau : bit n = niveau n, inversé */
    STORAGE_FILOU_STARS2,   /* (inversé pour qu'un mot plein ne se confonde pas avec STORAGE_EMPTY) */
    STORAGE_FILOU_STARS3,
    STORAGE_FILOU_STARS4,   /* Filou à 11 mondes : étoiles des niveaux numérotés 32..63 */
    STORAGE_FILOU_STARS5,
    STORAGE_FILOU_STARS6,
    STORAGE_FILOU_PROGRESS2, /* Filou à 11 mondes, dernier niveau débloqué sur 44 ; remplace PROGRESS */
    STORAGE_FILOU_GEMS,     /* Filou, diamants en banque (monnaie de la boutique) */
    STORAGE_FILOU_START,    /* Filou, achats pour la prochaine partie : bits 0-3 vies en plus, 4-5 forme */
    STORAGE_FILOU_SKINS,    /* Filou, bits 0-7 costumes possédés, bits 8-11 costume porté */
    STORAGE_FILOU_WBONUS,   /* Filou, bit n = bonus des étoiles du monde n déjà donné */
    /* Numéro fixe, le même sur toutes les branches : les clés ajoutées
     * ailleurs se placent avant lui sans le décaler (elles doivent rester < 24) */
    STORAGE_VOLUME = 24,    /* volume du buzzer 0..3 (0 = muet), remplace STORAGE_MUTE */
    STORAGE_FILOU_UNLOCK = 25, /* 1 = Filou visible dans le menu (code PIN des réglages) ; numéro fixe aussi */
    STORAGE_BEST_ROCKET = 26,  /* Rocket Space, meilleur score */
    STORAGE_BEST_BRIQUES = 27, /* casse-brique, meilleur score */
    STORAGE_BRIQUES_LEVEL = 28, /* casse-brique, dernier niveau atteint (0 = le premier) */
    STORAGE_BEST_PACMAN = 29,  /* Pacman, meilleur score */
    STORAGE_NB_KEYS
} storage_key_t;

uint32_t storage_get(storage_key_t key);
void storage_set(storage_key_t key, uint32_t value);   /* ne fait rien si inchangé */

#endif /* __STORAGE_H */
