/* Test automat al logicii: joaca mii de meciuri cu mutari aleatorii si verifica invariantii. */
#include <assert.h>
#include <stdio.h>
#include "game.h"

#define NGAMES 20000
#define MAX_STEPS 5000

static int total_cards(const Game *g) {
    return g->players[0].hand_size + g->players[1].hand_size +
           g->deck_size + g->discard_size + (g->kitten_held ? 1 : 0);
}

static void check_invariants(const Game *g, int expected_total) {
    assert(total_cards(g) == expected_total);
    assert(g->players[0].hand_size <= MAX_HAND && g->players[1].hand_size <= MAX_HAND);
    assert(g->turns_left >= 1);
    assert(g->current_turn == 0 || g->current_turn == 1);
    if (g->phase != PH_OVER) {
        assert(g->actor == 0 || g->actor == 1);
        /* pisica explozica e in pachet sau in mana jucatorului (reinsert) */
        int k = 0;
        for (int i = 0; i < g->deck_size; i++) if (g->deck[i].type == EXPLODING_KITTEN) k++;
        assert(k + g->kitten_held == 1);
    } else {
        assert(g->winner == 0 || g->winner == 1);
    }
    if (g->phase == PH_NOPE) assert(g->actor != g->pending_actor || g->nope_count % 2 == 1);
}

/* O mutare aleatorie pentru jucatorul care trebuie sa actioneze. Intoarce codul de eroare. */
static int random_move(Game *g, int errs[16]) {
    int pid = g->actor;
    const Player *p = &g->players[pid];
    int r;
    switch (g->phase) {
        case PH_TURN:
            if (rand() % 3 == 0 || p->hand_size == 0) r = game_draw(g, pid);
            else r = game_play_card(g, pid, rand() % p->hand_size);
            break;
        case PH_NOPE:
            if (rand() % 2) r = game_pass(g, pid);
            else r = game_play_card(g, pid, rand() % p->hand_size);
            break;
        case PH_FAVOR:
            r = game_give_card(g, pid, rand() % p->hand_size);
            break;
        case PH_REINSERT:
            r = game_reinsert(g, pid, rand() % (g->deck_size + 1));
            break;
        default:
            return 0;
    }
    if (r < 0) errs[-r]++;
    return r;
}

int main(void) {
    srand(12345);
    long steps_total = 0, wins[2] = {0, 0}, rematch_ok = 0;
    long cnt[16] = {0};
    int errs[16] = {0};
    long played[16] = {0};
    int max_steps_seen = 0;

    for (int gi = 0; gi < NGAMES; gi++) {
        Game g;
        game_init(&g, gi, "A", "B");
        int expected = total_cards(&g);
        assert(expected == 46 + 2 + 2 + 1);            /* 46 + 2 in mana + 2 in pachet + pisica */
        assert(g.players[0].hand_size == 5 && g.players[1].hand_size == 5);
        assert(g.deck_size == expected - 10);

        for (int match = 0; match < 3; match++) {
            if (match > 0) {
                game_new_match(&g);
                assert(total_cards(&g) == expected);
                assert(g.phase == PH_TURN && g.winner == -1);
                rematch_ok++;
            }
            int steps = 0;
            while (g.phase != PH_OVER) {
                CardType before_pending = g.pending.type;
                (void)before_pending;
                random_move(&g, errs);
                check_invariants(&g, expected);
                steps++;
                assert(steps < MAX_STEPS);
            }
            steps_total += steps;
            if (steps > max_steps_seen) max_steps_seen = steps;
            wins[g.winner]++;
            /* dupa terminare nicio actiune nu mai e permisa */
            assert(game_draw(&g, g.winner) == GERR_PHASE);
            assert(game_play_card(&g, g.winner, 0) == GERR_PHASE);
            for (int d = 0; d < g.discard_size; d++) played[g.discard[d].type]++;
        }
        assert(g.wins[0] + g.wins[1] == 3 && g.matches == 3);
        (void)cnt;
    }

    /* teste directe ale unor reguli */
    {
        Game g;
        game_init(&g, 1, "A", "B");
        /* mana inceputului: Defuse + 4 carti, pachetul contine exact 1 pisica */
        int d = 0;
        for (int i = 0; i < g.players[0].hand_size; i++) d += g.players[0].hand[i].type == DEFUSE;
        assert(d >= 1);

        /* Attack: adversarul joaca 2 ture */
        g.players[0].hand[0] = card_make(ATTACK);
        g.players[1].hand_size = g.players[1].hand_size;       /* P1 are/nu are Nope */
        for (int i = 0; i < g.players[1].hand_size; i++)
            if (g.players[1].hand[i].type == NOPE) g.players[1].hand[i] = card_make(SKIP);
        int cur = g.current_turn;
        g.players[cur].hand[0] = card_make(ATTACK);
        assert(game_play_card(&g, cur, 0) == GERR_OK);
        assert(g.current_turn == 1 - cur && g.turns_left == 2 && g.phase == PH_TURN);
        /* nu e tura celuilalt */
        assert(game_draw(&g, cur) == GERR_NOT_YOURS);
        /* o carte trasa scade turele, nu schimba jucatorul */
        g.deck[g.deck_size - 1] = card_make(SKIP);
        assert(game_draw(&g, 1 - cur) == GERR_OK);
        assert(g.current_turn == 1 - cur && g.turns_left == 1);
        g.deck[g.deck_size - 1] = card_make(SKIP);
        assert(game_draw(&g, 1 - cur) == GERR_OK);
        assert(g.current_turn == cur && g.turns_left == 1);

        /* Defuse: pisica trasa, Defuse folosit, pisica reinserata la fund */
        g.players[cur].hand_size = 0;
        g.players[cur].hand[g.players[cur].hand_size++] = card_make(DEFUSE);
        int deck_before = g.deck_size;
        g.deck[g.deck_size - 1] = card_make(EXPLODING_KITTEN);
        /* pisica reala era deja in pachet: scoatem-o ca sa pastram invariantul */
        for (int i = 0; i < g.deck_size - 1; i++)
            if (g.deck[i].type == EXPLODING_KITTEN) g.deck[i] = card_make(SKIP);
        assert(game_draw(&g, cur) == GERR_OK);
        assert(g.phase == PH_REINSERT && g.actor == cur && g.deck_size == deck_before - 1);
        assert(game_reinsert(&g, cur, g.deck_size + 1) == GERR_BAD_POS);
        assert(game_reinsert(&g, cur, g.deck_size) == GERR_OK);
        assert(g.deck[0].type == EXPLODING_KITTEN && g.deck_size == deck_before);
        assert(g.current_turn == 1 - cur);

        /* fara Defuse: explodezi */
        int me = g.current_turn;
        g.players[me].hand_size = 0;
        g.players[me].hand[g.players[me].hand_size++] = card_make(SKIP);
        g.deck[g.deck_size - 1] = card_make(EXPLODING_KITTEN);
        assert(game_draw(&g, me) == GERR_OK);
        assert(g.phase == PH_OVER && g.winner == 1 - me && g.wins[1 - me] == 1);
        game_new_match(&g);
        assert(g.phase == PH_TURN && g.wins[1 - me] == 1);
    }
    {
        /* Nope anuleaza o actiune; Nope pe Nope o restaureaza */
        Game g;
        game_init(&g, 2, "A", "B");
        int a = g.current_turn, b = 1 - a;
        g.players[a].hand_size = 0;
        g.players[a].hand[g.players[a].hand_size++] = card_make(SHUFFLE);
        g.players[a].hand[g.players[a].hand_size++] = card_make(NOPE);
        g.players[b].hand_size = 0;
        g.players[b].hand[g.players[b].hand_size++] = card_make(NOPE);
        g.players[b].hand[g.players[b].hand_size++] = card_make(CAT_POTATO);
        Card top = g.deck[g.deck_size - 1];
        assert(game_play_card(&g, a, 0) == GERR_OK);       /* A: Shuffle (sortata: Shuffle e prima) */
        assert(g.phase == PH_NOPE && g.actor == b);
        assert(game_play_card(&g, b, 1) == GERR_ONLY_NOPE); /* pisica nu e Nope */
        assert(game_play_card(&g, b, 0) == GERR_OK);        /* B: Nope */
        assert(g.phase == PH_NOPE && g.actor == a && g.nope_count == 1);
        assert(game_pass(&g, a) == GERR_OK);                /* A renunta: Shuffle anulat */
        assert(g.phase == PH_TURN && g.actor == a);
        assert(g.deck[g.deck_size - 1].type == top.type);   /* pachetul neatins (de regula) */

        /* A joaca o pereche de pisici fara pereche -> eroare */
        g.players[a].hand_size = 0;
        g.players[a].hand[g.players[a].hand_size++] = card_make(CAT_BEARD);
        assert(game_play_card(&g, a, 0) == GERR_NEED_PAIR);
        assert(g.players[a].hand_size == 1);                /* starea nu s-a schimbat */

        /* pereche + Nope pe Nope -> se fura carte */
        g.players[a].hand_size = 0;
        g.players[a].hand[g.players[a].hand_size++] = card_make(CAT_BEARD);
        g.players[a].hand[g.players[a].hand_size++] = card_make(CAT_BEARD);
        g.players[a].hand[g.players[a].hand_size++] = card_make(NOPE);
        g.players[b].hand_size = 0;
        g.players[b].hand[g.players[b].hand_size++] = card_make(NOPE);
        g.players[b].hand[g.players[b].hand_size++] = card_make(SKIP);
        assert(game_play_card(&g, a, 0) == GERR_OK);        /* pereche Beard */
        assert(g.phase == PH_NOPE && g.actor == b);
        assert(game_play_card(&g, b, 0) == GERR_OK);        /* B Nope */
        assert(g.actor == a);
        assert(game_play_card(&g, a, 0) == GERR_OK);        /* A Nope pe Nope */
        /* B nu mai are Nope -> se inchide automat si actiunea se executa */
        assert(g.phase == PH_TURN);
        assert(g.players[a].hand_size == 1);                /* a ramas cu cartea furata (Skip) */
        assert(g.players[a].hand[0].type == SKIP);
        assert(g.players[b].hand_size == 0);
    }
    {
        /* Favor: tinta alege; See the Future ii arata doar jucatorului care l-a jucat */
        Game g;
        game_init(&g, 3, "A", "B");
        int a = g.current_turn, b = 1 - a;
        g.players[a].hand_size = 0;
        g.players[a].hand[g.players[a].hand_size++] = card_make(FAVOR);
        g.players[a].hand[g.players[a].hand_size++] = card_make(SEE_THE_FUTURE);
        g.players[b].hand_size = 0;
        g.players[b].hand[g.players[b].hand_size++] = card_make(SKIP);
        g.players[b].hand[g.players[b].hand_size++] = card_make(CAT_RAINBOW);
        assert(game_play_card(&g, a, 0) == GERR_OK);        /* Favor, B nu are Nope -> direct */
        assert(g.phase == PH_FAVOR && g.actor == b);
        assert(game_give_card(&g, a, 0) == GERR_NOT_YOURS);
        assert(game_give_card(&g, b, 5) == GERR_BAD_INDEX);
        assert(game_give_card(&g, b, 1) == GERR_OK);
        assert(g.players[a].hand_size == 2 && g.players[b].hand_size == 1);
        assert(g.phase == PH_TURN && g.actor == a);
        int sf = 0;
        for (int i = 0; i < g.players[a].hand_size; i++) if (g.players[a].hand[i].type == SEE_THE_FUTURE) sf = i;
        assert(game_play_card(&g, a, sf) == GERR_OK);
        GameView va, vb;
        game_view(&g, a, &va);
        game_view(&g, b, &vb);
        assert(va.future_n == 3 && vb.future_n == 0);
        assert(va.future[0].type == g.deck[g.deck_size - 1].type);
        assert(va.opp_hand_size == 1 && vb.opp_hand_size == va.hand_size);
        /* adversarul nu vede 'Ai tras' al meu */
        g.deck[g.deck_size - 1] = card_make(NOPE);
        game_draw(&g, a);
        game_view(&g, a, &va);
        game_view(&g, b, &vb);
        int mine = 0, theirs = 0;
        for (int i = 0; i < LOG_LINES; i++) {
            if (strstr(va.log[i], "Ai tras")) mine++;
            if (strstr(vb.log[i], "Ai tras")) theirs++;
        }
        assert(mine == 1 && theirs == 0);
    }

    printf("OK: %d x 3 meciuri, %ld pasi in medie %.1f, maxim %d, castiguri P0=%ld P1=%ld, revanse=%ld\n",
           NGAMES, steps_total, (double)steps_total / (NGAMES * 3.0), max_steps_seen, wins[0], wins[1], rematch_ok);
    printf("Erori intoarse (mutari invalide aleatorii, normal): ");
    for (int i = 1; i < 10; i++) printf("[%d]=%d ", -i, errs[i]);
    printf("\n");
    (void)played;
    return 0;
}
