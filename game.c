/* Logica completa a jocului Exploding Kittens pentru 2 jucatori.
 * Independenta de retea si de ncurses. */
#include <stdarg.h>
#include <time.h>
#include "game.h"

/* Cate carti Defuse se pun in pachet dupa ce fiecare jucator a primit cate una.
 * Regula oficiala pentru 2-3 jucatori: 2. (Total Defuse in joc = 2 + DEFUSE_IN_DECK.) */
#define DEFUSE_IN_DECK 2
/* 1 = daca cel care ar putea juca Nope nu are nicio carte Nope, fereastra se inchide automat
 * (jocul curge mai repede). 0 = se intreaba mereu (nu scapa informatie despre mana). */
#define AUTO_PASS_NO_NOPE 1

#define VIS_ALL    3
#define VIS_ONLY(p) (1 << (p))
#define VIS_NOT(p)  (3 & ~(1 << (p)))

/* ------------------------------------------------------------------ carti */

static const char *card_name(CardType t) {
    switch (t) {
        case EXPLODING_KITTEN:  return "Exploding Kitten";
        case DEFUSE:            return "Defuse";
        case ATTACK:            return "Attack";
        case SKIP:              return "Skip";
        case FAVOR:             return "Favor";
        case SHUFFLE:           return "Shuffle";
        case SEE_THE_FUTURE:    return "See the Future";
        case NOPE:              return "Nope";
        case CAT_TACOCAT:       return "Tacocat";
        case CAT_CATTERMELLON:  return "Cattermellon";
        case CAT_POTATO:        return "Potato";
        case CAT_BEARD:         return "Beard";
        case CAT_RAINBOW:       return "Rainbow";
        default:                return "?";
    }
}

Card card_make(CardType t) {
    Card c;
    memset(&c, 0, sizeof c);
    c.type = t;
    snprintf(c.name, sizeof c.name, "%s", card_name(t));
    return c;
}

static int is_cat(CardType t) { return t >= CAT_TACOCAT && t <= CAT_RAINBOW; }

const char *game_strerror(int err) {
    switch (err) {
        case GERR_OK:         return "";
        case GERR_PHASE:      return "Nu poti face asta acum.";
        case GERR_NOT_YOURS:  return "Nu e randul tau.";
        case GERR_BAD_INDEX:  return "Carte invalida.";
        case GERR_CANT_PLAY:  return "Aceasta carte nu se joaca direct.";
        case GERR_NEED_PAIR:  return "Pisicile se joaca doar in pereche (2 identice).";
        case GERR_ONLY_NOPE:  return "Acum poti juca doar Nope (sau P = lasa sa treaca).";
        case GERR_NOPE_NOW:   return "Nope se joaca doar ca raspuns la cartea adversarului.";
        case GERR_BAD_POS:    return "Pozitie invalida.";
        case GERR_EMPTY_DECK: return "Pachetul e gol.";
        default:              return "Eroare.";
    }
}

/* ------------------------------------------------------------- utilitare */

static int rnd(Game *g, int n) { return (int)(rand_r(&g->seed) % (unsigned)n); }

static void shuffle_deck(Game *g) {
    for (int i = g->deck_size - 1; i > 0; i--) {
        int j = rnd(g, i + 1);
        Card t = g->deck[i];
        g->deck[i] = g->deck[j];
        g->deck[j] = t;
    }
}

static int cmp_cards(const void *a, const void *b) {
    return (int)((const Card *)a)->type - (int)((const Card *)b)->type;
}

static void hand_add(Player *p, Card c) {
    if (p->hand_size >= MAX_HAND) return;           /* imposibil in practica */
    p->hand[p->hand_size++] = c;
    qsort(p->hand, (size_t)p->hand_size, sizeof(Card), cmp_cards);   /* mana ordonata pe tip */
}

static Card hand_remove(Player *p, int idx) {
    Card c = p->hand[idx];
    memmove(&p->hand[idx], &p->hand[idx + 1], (size_t)(p->hand_size - idx - 1) * sizeof(Card));
    p->hand_size--;
    return c;
}

/* primul index de tip t, diferit de 'skip'; -1 daca nu exista */
static int hand_find(const Player *p, CardType t, int skip) {
    for (int i = 0; i < p->hand_size; i++)
        if (i != skip && p->hand[i].type == t) return i;
    return -1;
}

static void discard_push(Game *g, Card c) {
    if (g->discard_size < MAX_CARDS) g->discard[g->discard_size++] = c;
}

static void log_add(Game *g, int vis, const char *fmt, ...) {
    if (g->log_n == LOG_KEEP) {
        memmove(&g->log[0], &g->log[1], (LOG_KEEP - 1) * sizeof(LogEntry));
        g->log_n--;
    }
    LogEntry *e = &g->log[g->log_n++];
    e->vis = vis;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(e->text, LOG_LEN, fmt, ap);
    va_end(ap);
}

static const char *pname(const Game *g, int pid) { return g->players[pid].name; }

static void clear_peek(Game *g) { g->peek_n = 0; g->peek_player = -1; }

static void back_to_turn(Game *g) {
    g->phase = PH_TURN;
    g->actor = g->current_turn;
}

/* Termina o tura a jucatorului curent (a tras / a sarit). Daca nu mai are ture -> urmatorul. */
static void end_one_turn(Game *g) {
    clear_peek(g);
    g->turns_left--;
    if (g->turns_left <= 0) {
        g->current_turn = 1 - g->current_turn;
        g->turns_left = 1;
    }
    back_to_turn(g);
}

/* ------------------------------------------------------------ initializare */

void game_init(Game *g, int game_id, const char *name0, const char *name1) {
    memset(g, 0, sizeof *g);
    g->game_id = game_id;
    g->seed = (unsigned)time(NULL) * 2654435761u ^ (unsigned)game_id * 40503u ^ (unsigned)(size_t)g;
    for (int i = 0; i < 2; i++) {
        g->players[i].socket_fd = -1;
        g->players[i].id = i;
        snprintf(g->players[i].name, MAX_NAME_LEN, "%s", i == 0 ? name0 : name1);
    }
    g->starter = -1;
    g->winner = -1;
    game_new_match(g);
}

void game_new_match(Game *g) {
    g->deck_size = 0;
    g->discard_size = 0;

    /* 1. cartile fara Defuse / Exploding Kitten */
    for (int i = 0; i < 4; i++) g->deck[g->deck_size++] = card_make(ATTACK);
    for (int i = 0; i < 4; i++) g->deck[g->deck_size++] = card_make(SKIP);
    for (int i = 0; i < 4; i++) g->deck[g->deck_size++] = card_make(FAVOR);
    for (int i = 0; i < 4; i++) g->deck[g->deck_size++] = card_make(SHUFFLE);
    for (int i = 0; i < 5; i++) g->deck[g->deck_size++] = card_make(SEE_THE_FUTURE);
    for (int i = 0; i < 5; i++) g->deck[g->deck_size++] = card_make(NOPE);
    for (CardType t = CAT_TACOCAT; t <= CAT_RAINBOW; t++)
        for (int i = 0; i < 4; i++) g->deck[g->deck_size++] = card_make(t);
    shuffle_deck(g);

    /* 2. fiecare jucator: 1 Defuse + 4 carti */
    for (int p = 0; p < 2; p++) {
        g->players[p].hand_size = 0;
        g->players[p].is_alive = 1;
        hand_add(&g->players[p], card_make(DEFUSE));
        for (int i = 0; i < 4; i++) hand_add(&g->players[p], g->deck[--g->deck_size]);
    }

    /* 3. abia acum se adauga Defuse-urile ramase si pisica explozica (1 = jucatori - 1) */
    for (int i = 0; i < DEFUSE_IN_DECK; i++) g->deck[g->deck_size++] = card_make(DEFUSE);
    g->deck[g->deck_size++] = card_make(EXPLODING_KITTEN);
    shuffle_deck(g);

    g->starter = (g->starter + 1) % 2;      /* alterneaza cine incepe (primul meci: jucatorul 0) */
    g->current_turn = g->starter;
    g->turns_left = 1;
    g->kitten_held = 0;
    g->nope_count = 0;
    g->winner = -1;
    g->game_running = 1;
    clear_peek(g);
    back_to_turn(g);

    log_add(g, VIS_ALL, "--- Meci nou: %s incepe. ---", pname(g, g->current_turn));
}

/* ------------------------------------------------------- rezolvare actiuni */

static void resolve_pending(Game *g) {
    int a = g->pending_actor, o = 1 - a;
    Player *pa = &g->players[a], *po = &g->players[o];

    switch (g->pending.type) {
        case ATTACK: {
            /* adversarul joaca turele ramase ale atacatorului (fara cea curenta) + 2 */
            int next = g->turns_left - 1 + 2;
            clear_peek(g);
            g->current_turn = o;
            g->turns_left = next;
            log_add(g, VIS_ALL, "%s ataca! %s joaca %d ture.", pname(g, a), pname(g, o), next);
            back_to_turn(g);
            break;
        }
        case SKIP:
            log_add(g, VIS_ALL, "%s sare peste tura (nu trage).", pname(g, a));
            end_one_turn(g);
            break;
        case FAVOR:
            if (po->hand_size == 0) {
                log_add(g, VIS_ALL, "%s nu are nicio carte de dat.", pname(g, o));
                back_to_turn(g);
            } else {
                g->favor_taker = a;
                g->phase = PH_FAVOR;
                g->actor = o;
                log_add(g, VIS_ALL, "%s trebuie sa-i dea o carte lui %s.", pname(g, o), pname(g, a));
            }
            break;
        case SHUFFLE:
            shuffle_deck(g);
            clear_peek(g);
            log_add(g, VIS_ALL, "%s a amestecat pachetul.", pname(g, a));
            back_to_turn(g);
            break;
        case SEE_THE_FUTURE: {
            int n = g->deck_size < 3 ? g->deck_size : 3;
            g->peek_n = n;
            g->peek_player = a;
            for (int i = 0; i < n; i++) g->peek[i] = g->deck[g->deck_size - 1 - i];
            log_add(g, VIS_NOT(a), "%s se uita la primele carti din pachet.", pname(g, a));
            char buf[LOG_LEN];
            int len = snprintf(buf, sizeof buf, "Pachet (varf primul):");
            for (int i = 0; i < n && len < (int)sizeof buf; i++)
                len += snprintf(buf + len, sizeof buf - (size_t)len, "%s %s", i ? "," : "", g->peek[i].name);
            log_add(g, VIS_ONLY(a), "%s", buf);
            back_to_turn(g);
            break;
        }
        default:
            if (is_cat(g->pending.type)) {
                if (po->hand_size == 0) {
                    log_add(g, VIS_ALL, "%s nu are carti de furat.", pname(g, o));
                } else {
                    Card c = hand_remove(po, rnd(g, po->hand_size));
                    hand_add(pa, c);
                    log_add(g, VIS_ALL, "%s a furat '%s' de la %s.", pname(g, a), c.name, pname(g, o));
                }
            }
            back_to_turn(g);
            break;
    }
}

/* Fereastra de Nope se inchide: daca au fost un numar impar de Nope, actiunea e anulata. */
static void finish_nope(Game *g) {
    if (g->nope_count % 2 == 1) {
        log_add(g, VIS_ALL, "Actiunea a fost anulata de Nope.");
        back_to_turn(g);
    } else {
        if (g->nope_count > 0) log_add(g, VIS_ALL, "Nope-urile s-au anulat: actiunea se executa.");
        resolve_pending(g);
    }
}

/* 'who' poate raspunde cu Nope */
static void offer_nope(Game *g, int who) {
    if (AUTO_PASS_NO_NOPE && hand_find(&g->players[who], NOPE, -1) < 0) {
        finish_nope(g);
        return;
    }
    g->phase = PH_NOPE;
    g->actor = who;
}

/* ----------------------------------------------------------------- actiuni */

int game_play_card(Game *g, int pid, int idx) {
    if (g->phase == PH_OVER || (g->phase != PH_TURN && g->phase != PH_NOPE)) return GERR_PHASE;
    if (pid != g->actor) return GERR_NOT_YOURS;
    Player *p = &g->players[pid];
    if (idx < 0 || idx >= p->hand_size) return GERR_BAD_INDEX;
    Card c = p->hand[idx];

    if (g->phase == PH_NOPE) {
        if (c.type != NOPE) return GERR_ONLY_NOPE;
        discard_push(g, hand_remove(p, idx));
        g->nope_count++;
        log_add(g, VIS_ALL, "%s a jucat Nope!", pname(g, pid));
        offer_nope(g, 1 - pid);
        return GERR_OK;
    }

    /* PH_TURN */
    switch (c.type) {
        case EXPLODING_KITTEN:
        case DEFUSE:
            return GERR_CANT_PLAY;
        case NOPE:
            return GERR_NOPE_NOW;
        default:
            break;
    }

    if (is_cat(c.type)) {
        int j = hand_find(p, c.type, idx);
        if (j < 0) return GERR_NEED_PAIR;
        int hi = idx > j ? idx : j, lo = idx > j ? j : idx;
        discard_push(g, hand_remove(p, hi));
        discard_push(g, hand_remove(p, lo));
        g->pending_pair = 1;
        log_add(g, VIS_ALL, "%s joaca o pereche de %s.", pname(g, pid), c.name);
    } else {
        discard_push(g, hand_remove(p, idx));
        g->pending_pair = 0;
        log_add(g, VIS_ALL, "%s joaca %s.", pname(g, pid), c.name);
    }
    g->pending = c;
    g->pending_actor = pid;
    g->nope_count = 0;
    offer_nope(g, 1 - pid);
    return GERR_OK;
}

int game_pass(Game *g, int pid) {
    if (g->phase != PH_NOPE) return GERR_PHASE;
    if (pid != g->actor) return GERR_NOT_YOURS;
    finish_nope(g);
    return GERR_OK;
}

int game_draw(Game *g, int pid) {
    if (g->phase != PH_TURN) return GERR_PHASE;
    if (pid != g->actor) return GERR_NOT_YOURS;
    if (g->deck_size <= 0) return GERR_EMPTY_DECK;

    clear_peek(g);
    Player *p = &g->players[pid];
    Card c = g->deck[--g->deck_size];       /* varful pachetului */

    if (c.type == EXPLODING_KITTEN) {
        int d = hand_find(p, DEFUSE, -1);
        if (d >= 0) {
            discard_push(g, hand_remove(p, d));
            g->kitten_held = 1;
            g->phase = PH_REINSERT;
            g->actor = pid;
            log_add(g, VIS_ALL, "%s a tras Exploding Kitten si a folosit Defuse!", pname(g, pid));
        } else {
            discard_push(g, c);
            p->is_alive = 0;
            g->winner = 1 - pid;
            g->wins[g->winner]++;
            g->matches++;
            g->phase = PH_OVER;
            g->game_running = 0;
            log_add(g, VIS_ALL, "%s a tras Exploding Kitten si a EXPLODAT!", pname(g, pid));
            log_add(g, VIS_ALL, "%s castiga meciul!", pname(g, g->winner));
        }
        return GERR_OK;
    }

    hand_add(p, c);
    log_add(g, VIS_NOT(pid), "%s a tras o carte.", pname(g, pid));
    log_add(g, VIS_ONLY(pid), "Ai tras: %s.", c.name);
    end_one_turn(g);
    return GERR_OK;
}

int game_give_card(Game *g, int pid, int idx) {
    if (g->phase != PH_FAVOR) return GERR_PHASE;
    if (pid != g->actor) return GERR_NOT_YOURS;
    Player *giver = &g->players[pid];
    if (idx < 0 || idx >= giver->hand_size) return GERR_BAD_INDEX;
    Card c = hand_remove(giver, idx);
    hand_add(&g->players[g->favor_taker], c);
    log_add(g, VIS_ALL, "%s i-a dat lui %s: %s.", pname(g, pid), pname(g, g->favor_taker), c.name);
    back_to_turn(g);
    return GERR_OK;
}

int game_reinsert(Game *g, int pid, int pos) {
    if (g->phase != PH_REINSERT) return GERR_PHASE;
    if (pid != g->actor) return GERR_NOT_YOURS;
    if (pos < 0 || pos > g->deck_size) return GERR_BAD_POS;
    int ix = g->deck_size - pos;            /* pos 0 = varf = capatul tabloului */
    memmove(&g->deck[ix + 1], &g->deck[ix], (size_t)(g->deck_size - ix) * sizeof(Card));
    g->deck[ix] = card_make(EXPLODING_KITTEN);
    g->deck_size++;
    g->kitten_held = 0;
    log_add(g, VIS_ALL, "%s a pus pisica inapoi in pachet (secret).", pname(g, pid));
    end_one_turn(g);
    return GERR_OK;
}

int game_apply(Game *g, int pid, GameAction act, int arg) {
    if (pid != 0 && pid != 1) return GERR_NOT_YOURS;
    switch (act) {
        case ACT_PLAY:     return game_play_card(g, pid, arg);
        case ACT_DRAW:     return game_draw(g, pid);
        case ACT_PASS:     return game_pass(g, pid);
        case ACT_GIVE:     return game_give_card(g, pid, arg);
        case ACT_REINSERT: return game_reinsert(g, pid, arg);
    }
    return GERR_PHASE;
}

/* -------------------------------------------------------------------- view */

void game_view(const Game *g, int pid, GameView *v) {
    memset(v, 0, sizeof *v);
    int o = 1 - pid;
    const Player *me = &g->players[pid], *op = &g->players[o];

    snprintf(v->my_name, MAX_NAME_LEN, "%s", me->name);
    snprintf(v->opp_name, MAX_NAME_LEN, "%s", op->name);
    for (int i = 0; i < me->hand_size; i++) v->hand[i] = me->hand[i];
    v->hand_size = me->hand_size;
    v->opp_hand_size = op->hand_size;
    v->deck_size = g->deck_size;

    v->phase = g->phase;
    v->my_turn = (g->phase != PH_OVER && g->actor == pid);
    v->turn_is_mine = (g->current_turn == pid);
    v->turns_left = g->turns_left;

    if (g->discard_size > 0) {
        v->has_discard = 1;
        v->discard_top = g->discard[g->discard_size - 1];
    }
    if (g->phase == PH_NOPE) {
        v->pending_card = g->pending;
        v->nope_count = g->nope_count;
    }
    if (g->peek_n > 0 && g->peek_player == pid) {
        v->future_n = g->peek_n;
        for (int i = 0; i < g->peek_n; i++) v->future[i] = g->peek[i];
    }
    v->my_wins = g->wins[pid];
    v->opp_wins = g->wins[o];
    v->game_over = (g->phase == PH_OVER);
    v->i_won = (g->winner == pid);

    /* text care spune ce trebuie facut acum */
    switch (g->phase) {
        case PH_TURN:
            if (v->my_turn) {
                if (g->turns_left > 1)
                    snprintf(v->prompt, sizeof v->prompt, "Tura ta (mai ai %d ture): joaca o carte sau trage (D).", g->turns_left);
                else
                    snprintf(v->prompt, sizeof v->prompt, "Tura ta: joaca o carte (ENTER) sau trage din pachet (D).");
            } else {
                snprintf(v->prompt, sizeof v->prompt, "Asteapta: %s e la mutare...", op->name);
            }
            break;
        case PH_NOPE:
            if (v->my_turn) {
                if (g->nope_count == 0)
                    snprintf(v->prompt, sizeof v->prompt, "%s a jucat %s. Joci NOPE? (ENTER pe Nope / P = nu)",
                             g->players[g->pending_actor].name, g->pending.name);
                else
                    snprintf(v->prompt, sizeof v->prompt, "Actiunea (%s) e acum %s. Mai joci un NOPE? (ENTER / P = nu)",
                             g->pending.name, g->nope_count % 2 ? "ANULATA" : "ACTIVA");
            } else {
                snprintf(v->prompt, sizeof v->prompt, "Asteapta: %s decide daca joaca Nope...", op->name);
            }
            break;
        case PH_FAVOR:
            if (v->my_turn)
                snprintf(v->prompt, sizeof v->prompt, "FAVOR: alege cartea pe care i-o dai lui %s (ENTER).", op->name);
            else
                snprintf(v->prompt, sizeof v->prompt, "Asteapta: %s alege ce carte sa-ti dea...", op->name);
            break;
        case PH_REINSERT:
            if (v->my_turn)
                snprintf(v->prompt, sizeof v->prompt, "Defuse! Alege unde pui pisica in pachet (0 = varf, %d = fund).", g->deck_size);
            else
                snprintf(v->prompt, sizeof v->prompt, "Asteapta: %s pune pisica inapoi in pachet...", op->name);
            break;
        case PH_OVER:
            if (g->winner == pid)
                snprintf(v->prompt, sizeof v->prompt, "AI CASTIGAT! R = revansa, Q = iesire.");
            else
                snprintf(v->prompt, sizeof v->prompt, "Ai explodat... ai pierdut. R = revansa, Q = iesire.");
            break;
    }

    /* ultimele evenimente vizibile pentru acest jucator, in ordine cronologica */
    int picked[LOG_LINES], np = 0;
    for (int i = g->log_n - 1; i >= 0 && np < LOG_LINES; i--)
        if ((g->log[i].vis >> pid) & 1) picked[np++] = i;
    for (int k = 0; k < np; k++)
        snprintf(v->log[k], LOG_LEN, "%s", g->log[picked[np - 1 - k]].text);
}
