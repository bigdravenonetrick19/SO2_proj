/* Joc local: tu (jucatorul 0) contra unui bot (jucatorul 1), cu interfata ncurses.
 * Foloseste exact aceeasi logica (game.c) pe care o va folosi serverul, deci
 * e un mod bun de a verifica ca regulile si interfata functioneaza.
 *
 *   ./local_game [numele_tau]
 */
#include <time.h>
#include <ncurses.h>
#include "game.h"

#define ME 0
#define BOT 1

/* ---- botul: decide doar pe baza mainii lui si a informatiilor publice ---- */

static int bot_find(const Game *g, CardType t) {
    const Player *p = &g->players[BOT];
    for (int i = 0; i < p->hand_size; i++) if (p->hand[i].type == t) return i;
    return -1;
}

static int bot_pair(const Game *g) {
    const Player *p = &g->players[BOT];
    for (int i = 0; i + 1 < p->hand_size; i++)
        if (p->hand[i].type >= CAT_TACOCAT && p->hand[i].type == p->hand[i + 1].type) return i;
    return -1;
}

static void bot_step(Game *g) {
    Player *p = &g->players[BOT];
    switch (g->phase) {
        case PH_TURN: {
            int i;
            if ((i = bot_pair(g)) >= 0 && rand() % 2) { game_play_card(g, BOT, i); return; }
            if ((i = bot_find(g, SEE_THE_FUTURE)) >= 0 && rand() % 3 == 0) { game_play_card(g, BOT, i); return; }
            if ((i = bot_find(g, SHUFFLE)) >= 0 && rand() % 4 == 0) { game_play_card(g, BOT, i); return; }
            if ((i = bot_find(g, FAVOR)) >= 0 && rand() % 3 == 0) { game_play_card(g, BOT, i); return; }
            if (g->deck_size <= 8) {      /* pachet mic: pisica e aproape */
                if ((i = bot_find(g, ATTACK)) >= 0) { game_play_card(g, BOT, i); return; }
                if ((i = bot_find(g, SKIP)) >= 0)   { game_play_card(g, BOT, i); return; }
            }
            if ((i = bot_find(g, SKIP)) >= 0 && rand() % 5 == 0) { game_play_card(g, BOT, i); return; }
            if ((i = bot_find(g, ATTACK)) >= 0 && rand() % 5 == 0) { game_play_card(g, BOT, i); return; }
            game_draw(g, BOT);
            return;
        }
        case PH_NOPE: {
            int i = bot_find(g, NOPE);
            int hostile = g->pending_actor == ME &&
                          (g->pending.type == ATTACK || g->pending.type == FAVOR ||
                           g->pending.type >= CAT_TACOCAT);
            if (i >= 0 && ((hostile && rand() % 2) || rand() % 6 == 0)) game_play_card(g, BOT, i);
            else game_pass(g, BOT);
            return;
        }
        case PH_FAVOR: {
            /* da cea mai putin valoroasa carte: o pisica daca are, altfel prima care nu e Defuse */
            int pick = 0;
            for (int i = 0; i < p->hand_size; i++)
                if (p->hand[i].type >= CAT_TACOCAT) { pick = i; break; }
            if (p->hand[pick].type == DEFUSE && p->hand_size > 1) pick = p->hand_size - 1;
            game_give_card(g, BOT, pick);
            return;
        }
        case PH_REINSERT:
            game_reinsert(g, BOT, rand() % (g->deck_size + 1));
            return;
        default:
            return;
    }
}

int main(int argc, char **argv) {
    srand((unsigned)time(NULL));
    Game g;
    game_init(&g, 1, argc > 1 ? argv[1] : "Tu", "Bot");

    gui_init();
    int sel = 0, last_phase = -1, last_actor = -1;
    char notice[LOG_LEN] = "";
    GameView v;

    for (;;) {
        game_view(&g, ME, &v);
        snprintf(v.notice, LOG_LEN, "%s", notice);

        if ((int)g.phase != last_phase || g.actor != last_actor) {
            if (g.phase == PH_REINSERT) sel = 0;
            last_phase = (int)g.phase;
            last_actor = g.actor;
        }
        gui_draw(&v, sel);

        if (g.phase != PH_OVER && g.actor == BOT) {
            napms(900);                 /* sa apuci sa vezi ce face botul */
            bot_step(&g);
            notice[0] = '\0';
            continue;
        }

        int r = gui_handle_key(&v, &sel);
        if (r == -3) break;
        if (r == -1) continue;
        if (r == -5) {
            game_new_match(&g);
            sel = 0;
            notice[0] = '\0';
            continue;
        }

        int err = 0;
        switch (g.phase) {
            case PH_TURN:
                if (r == -2) err = game_draw(&g, ME);
                else if (r >= 0) err = game_play_card(&g, ME, r);
                break;
            case PH_NOPE:
                if (r == -4) err = game_pass(&g, ME);
                else if (r >= 0) err = game_play_card(&g, ME, r);
                break;
            case PH_FAVOR:
                if (r >= 0) err = game_give_card(&g, ME, r);
                break;
            case PH_REINSERT:
                if (r >= 0) err = game_reinsert(&g, ME, r);
                break;
            default:
                break;
        }
        snprintf(notice, LOG_LEN, "%s", err < 0 ? game_strerror(err) : "");
        if (err == 0 && sel >= g.players[ME].hand_size) sel = g.players[ME].hand_size - 1;
        if (sel < 0) sel = 0;
    }

    gui_end();
    return 0;
}
