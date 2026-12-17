#ifndef __SECRET_H
#define __SECRET_H

#include <stdbool.h>

/* Code à 4 chiffres qui fait apparaître Filou dans le menu (le retaper le
 * cache de nouveau). Pour le changer : modifier cette ligne et recompiler. */
#define SECRET_PIN "2165"

/* Filou est-il visible dans le menu ? État gardé en flash (storage). */
bool filou_unlocked(void);

/* Écran de saisie du code, ouvert depuis les réglages (bloquant). */
void menu_secret(void);

#endif /* __SECRET_H */
