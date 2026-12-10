#ifndef GUI_H
#define GUI_H

#include "exploding_kittens.h"

/* Ce vede clientul: NU contine mana adversarului, nici pachetul.
 * Serverul trimite doar aceasta structura (cu campuri de dimensiune fixa). */
typedef struct {
    char my_name[MAX_NAME_LEN];
    char opp_name[MAX_NAME_LEN];
    Card hand[MAX_HAND];
    int  hand_size;
    int  opp_hand_size;
    int  deck_size;

    int  my_turn;                 /* 1 daca EU trebuie sa actionez acum */
    int  phase;                   /* Phase */
    int  turn_is_mine;            /* 1 daca tura curenta e a mea */
    int  turns_left;              /* ture ramase jucatorului curent */

    int  has_discard;             /* 1 daca exista carte in discard */
    Card discard_top;

    Card pending_card;            /* cartea care asteapta Nope (phase == PH_NOPE) */
    int  nope_count;

    Card future[3];               /* See the Future (doar pentru cine l-a jucat) */
    int  future_n;

    int  my_wins, opp_wins;
    int  game_over, i_won;

    char prompt[128];             /* ce trebuie sa faci acum */
    char notice[LOG_LEN];         /* mesaj de eroare local (completat de client) */
    char log[LOG_LINES][LOG_LEN]; /* ultimele evenimente, cele vechi primele */
} GameView;

void gui_init(void);
void gui_end(void);
void gui_draw(const GameView *v, int selected);
/* Citeste o tasta si intoarce:
 *   >= 0 : indexul cartii alese (in PH_REINSERT: pozitia in pachet, 0 = varf)
 *   -1 nimic | -2 trage carte | -3 iesire | -4 pass (nu joc Nope) | -5 revansa */
int  gui_handle_key(const GameView *v, int *selected);

#endif
