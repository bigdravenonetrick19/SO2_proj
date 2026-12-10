/* Server Exploding Kittens.
 *
 * Logica jocului (pachet, ture, Attack/Skip/Favor/Shuffle/See the Future/Nope, pisici,
 * Exploding Kitten + Defuse, revansa) e implementata in game.c. Serverul doar:
 *   1. accepta conexiuni, citeste numele jucatorului si imperecheaza cate doi (un Game per pereche);
 *   2. pentru fiecare mesaj primit de la un client apeleaza game_apply(&game, pid, actiune, arg);
 *   3. dupa fiecare actiune trimite fiecarui jucator game_view(&game, pid, &view)
 *      (GameView are dimensiune fixa, deci se trimite direct cu send()).
 *
 * Revansa: dupa PH_OVER, cand ambii jucatori cer revansa, apelezi game_new_match(&game).
 *
 * TODO (partea de retea): socket/bind/listen/accept, un thread per joc, trimiterea view-urilor.
 */
#include "exploding_kittens.h"
#include "game.h"

int main(void) {
    printf("Serverul de retea nu e implementat inca; logica jocului e in game.c.\n"
           "Poti juca local cu ./local_game sau rula testele cu ./test_game.\n");
    return 0;
}
