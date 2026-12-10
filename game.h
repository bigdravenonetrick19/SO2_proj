#ifndef GAME_H
#define GAME_H

/* Logica jocului Exploding Kittens (2 jucatori). Nu stie nimic despre retea sau ncurses:
 * serverul apeleaza aceste functii, clientul doar afiseaza GameView. */

#include "exploding_kittens.h"
#include "gui.h"

/* Coduri de eroare (0 = ok) */
enum {
    GERR_OK = 0,
    GERR_PHASE = -1,       /* actiunea nu e permisa in faza curenta */
    GERR_NOT_YOURS = -2,   /* nu e randul tau sa actionezi */
    GERR_BAD_INDEX = -3,   /* index de carte invalid */
    GERR_CANT_PLAY = -4,   /* Defuse / Exploding Kitten nu se joaca */
    GERR_NEED_PAIR = -5,   /* pisica singura: ai nevoie de o pereche */
    GERR_ONLY_NOPE = -6,   /* acum poti juca doar Nope (sau pass) */
    GERR_NOPE_NOW = -7,    /* Nope se joaca doar ca raspuns la o carte */
    GERR_BAD_POS = -8,     /* pozitie invalida in pachet */
    GERR_EMPTY_DECK = -9
};

typedef enum { ACT_PLAY, ACT_DRAW, ACT_PASS, ACT_GIVE, ACT_REINSERT } GameAction;

Card        card_make(CardType t);
const char *game_strerror(int err);

/* Jocul nou intre doi jucatori (initializeaza si primul meci). */
void game_init(Game *g, int game_id, const char *name0, const char *name1);
/* Meci nou cu aceiasi jucatori (revansa); alterneaza cine incepe. */
void game_new_match(Game *g);

/* Actiuni; pid = 0 sau 1. Intorc GERR_OK sau un cod de eroare (starea nu se schimba la eroare). */
int game_play_card(Game *g, int pid, int hand_idx);  /* tura: joaca; faza Nope: joaca Nope */
int game_draw(Game *g, int pid);                     /* trage carte si termina o tura */
int game_pass(Game *g, int pid);                     /* faza Nope: nu joc Nope */
int game_give_card(Game *g, int pid, int hand_idx);  /* faza Favor: dau cartea */
int game_reinsert(Game *g, int pid, int pos);        /* dupa Defuse: pos 0 = varf ... deck_size = fund */
/* Variantele de mai sus intr-un singur punct de intrare (comoda pentru server). */
int game_apply(Game *g, int pid, GameAction act, int arg);

/* Ce are voie sa vada jucatorul pid. */
void game_view(const Game *g, int pid, GameView *v);

#endif
