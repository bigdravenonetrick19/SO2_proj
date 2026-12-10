#include <string.h>
#include <locale.h>
#include <ncurses.h>
#include "gui.h"

enum { C_DEFAULT = 1, C_BOMB, C_DEFUSE, C_ACTION, C_NOPE, C_CAT, C_TITLE, C_OK };

#define CARD_W 14
#define CARD_H 5

static short card_color(CardType t) {
    switch (t) {
        case EXPLODING_KITTEN: return C_BOMB;
        case DEFUSE:           return C_DEFUSE;
        case NOPE:             return C_NOPE;
        case ATTACK: case SKIP: case FAVOR:
        case SHUFFLE: case SEE_THE_FUTURE: return C_ACTION;
        default:               return C_CAT;
    }
}

static const char *card_help(CardType t) {
    switch (t) {
        case EXPLODING_KITTEN: return "Explodezi daca nu ai Defuse!";
        case DEFUSE:           return "Te salveaza cand tragi Exploding Kitten (automat).";
        case ATTACK:           return "Nu tragi; adversarul joaca 2 ture la rand.";
        case SKIP:             return "Termini tura fara sa tragi o carte.";
        case FAVOR:            return "Adversarul alege si iti da o carte.";
        case SHUFFLE:          return "Amesteca pachetul.";
        case SEE_THE_FUTURE:   return "Vezi primele 3 carti din pachet.";
        case NOPE:             return "Anuleaza actiunea adversarului (oricand).";
        case CAT_TACOCAT: case CAT_CATTERMELLON: case CAT_POTATO:
        case CAT_BEARD: case CAT_RAINBOW:
                               return "2 identice: furi o carte la intamplare.";
        default:               return "";
    }
}

void gui_init(void) {
    setlocale(LC_ALL, "");
    initscr();
    cbreak();
    noecho();
    keypad(stdscr, TRUE);
    curs_set(0);
    if (has_colors()) {
        start_color();
        use_default_colors();
        init_pair(C_DEFAULT, -1, -1);
        init_pair(C_BOMB,   COLOR_WHITE,  COLOR_RED);
        init_pair(C_DEFUSE, COLOR_BLACK,  COLOR_GREEN);
        init_pair(C_ACTION, COLOR_BLACK,  COLOR_CYAN);
        init_pair(C_NOPE,   COLOR_WHITE,  COLOR_MAGENTA);
        init_pair(C_CAT,    COLOR_BLACK,  COLOR_YELLOW);
        init_pair(C_TITLE,  COLOR_YELLOW, -1);
        init_pair(C_OK,     COLOR_GREEN,  -1);
    }
}

void gui_end(void) { endwin(); }

/* Deseneaza o carte (latime 14, inaltime 5) la (y,x).
 * compact = cartile se suprapun: numele se aliniaza la stanga ca sa ramana vizibil. */
static void draw_card(int y, int x, const Card *c, int selected, int compact) {
    short col = card_color(c->type);
    attron(COLOR_PAIR(col));
    if (selected) attron(A_REVERSE | A_BOLD);
    for (int r = 0; r < CARD_H; r++) mvhline(y + r, x, ' ', CARD_W);
    mvaddch(y, x, ACS_ULCORNER);     mvhline(y, x + 1, ACS_HLINE, 12);   mvaddch(y, x + 13, ACS_URCORNER);
    mvaddch(y + 4, x, ACS_LLCORNER); mvhline(y + 4, x + 1, ACS_HLINE, 12); mvaddch(y + 4, x + 13, ACS_LRCORNER);
    for (int r = 1; r < 4; r++) { mvaddch(y + r, x, ACS_VLINE); mvaddch(y + r, x + 13, ACS_VLINE); }

    /* Imparte numele pe maxim 3 randuri de cate 12 caractere (word wrap) */
    char lines[3][13];
    int n = 0, cur = 0;
    lines[0][0] = '\0';
    const char *p = c->name;
    while (*p && n < 3) {
        while (*p == ' ') p++;
        if (!*p) break;
        const char *w = p;
        while (*p && *p != ' ') p++;
        int wl = (int)(p - w);
        if (wl > 12) wl = 12;
        if (cur > 0 && cur + 1 + wl > 12) {       /* nu mai incape: rand nou */
            n++;
            cur = 0;
            if (n >= 3) break;
        }
        if (cur == 0) lines[n][0] = '\0';
        else lines[n][cur++] = ' ';
        memcpy(lines[n] + cur, w, (size_t)wl);
        cur += wl;
        lines[n][cur] = '\0';
    }
    int total = (n < 3 && cur > 0) ? n + 1 : n;
    if (total > 3) total = 3;
    int start = y + 1 + (3 - total + 1) / 2;
    for (int i = 0; i < total; i++) {
        int len = (int)strlen(lines[i]);
        int off = compact ? 1 : (12 - len) / 2;
        mvprintw(start + i, x + 1 + off, "%s", lines[i]);
    }
    if (selected) attroff(A_REVERSE | A_BOLD);
    attroff(COLOR_PAIR(col));
}

/* Spatele unei carti (14x5) */
static void draw_back(int y, int x) {
    for (int r = 0; r < CARD_H; r++)
        mvaddstr(y + r, x, r == 0 || r == 4 ? "+------------+" : "|////////////|");
}

/* Spatele mic (8x3) pentru mana adversarului */
static void draw_back_small(int y, int x) {
    mvaddstr(y,     x, "+------+");
    mvaddstr(y + 1, x, "|//////|");
    mvaddstr(y + 2, x, "+------+");
}

void gui_draw(const GameView *v, int selected) {
    int H, W;
    getmaxyx(stdscr, H, W);
    erase();

    if (H < 24 || W < 80) {
        mvprintw(0, 0, "Terminal prea mic (minim 80x24, acum %dx%d).", W, H);
        refresh();
        return;
    }

    const char *title = "=== PISICILE EXPLOZIVE ===";
    attron(COLOR_PAIR(C_TITLE) | A_BOLD);
    mvaddstr(0, (W - (int)strlen(title)) / 2, title);
    attroff(COLOR_PAIR(C_TITLE) | A_BOLD);

    /* ---- adversar (randurile 1..4) ---- */
    mvprintw(1, 2, "Adversar: %.20s (%d carti)", v->opp_name, v->opp_hand_size);
    mvprintw(1, W - 22, "Scor: %d - %d", v->my_wins, v->opp_wins);
    int per = (W - 4) / 9;
    int shown = v->opp_hand_size < per ? v->opp_hand_size : per;
    for (int i = 0; i < shown; i++) draw_back_small(2, 2 + i * 9);

    /* ---- centru: pachet + discard (randurile 6..11) ---- */
    int cy = 6;
    int dx = W / 2 - 17;           /* pachetul */
    int px = W / 2 + 3;            /* discard */
    draw_back(cy, dx);
    mvprintw(cy + 5, dx, "Pachet: %d", v->deck_size);
    if (v->has_discard) draw_card(cy, px, &v->discard_top, 0, 0);
    else mvaddstr(cy + 2, px, "(discard gol)");
    mvaddstr(cy + 5, px, "Discard");

    /* stanga: a cui e tura */
    if (v->turn_is_mine) {
        attron(COLOR_PAIR(C_OK) | A_BOLD);
        mvaddstr(cy + 1, 2, "TURA TA");
        attroff(COLOR_PAIR(C_OK) | A_BOLD);
    } else {
        mvprintw(cy + 1, 2, "Tura lui %.11s", v->opp_name);
    }
    mvprintw(cy + 2, 2, "Ture: %d", v->turns_left);
    if (v->phase == PH_NOPE) {
        mvaddstr(cy + 3, 2, "Pe masa:");
        mvprintw(cy + 4, 2, "%.16s", v->pending_card.name);
        mvprintw(cy + 5, 2, "Nope x%d", v->nope_count);
    }

    /* dreapta: See the Future */
    if (v->future_n > 0) {
        int fx = W / 2 + 19;
        attron(A_BOLD);
        mvaddstr(cy, fx, "Urmatoarele carti:");
        attroff(A_BOLD);
        for (int i = 0; i < v->future_n && i < 3; i++) {
            short col = card_color(v->future[i].type);
            attron(COLOR_PAIR(col));
            mvprintw(cy + 1 + i, fx, " %d. %-16s", i + 1, v->future[i].name);
            attroff(COLOR_PAIR(col));
        }
        mvaddstr(cy + 4, fx, "(1 = varful)");
    }

    /* ---- prompt + notificare (randurile 12, 13) ---- */
    char pbuf[200];
    snprintf(pbuf, sizeof pbuf, "%s", v->prompt);
    if (v->phase == PH_REINSERT && v->my_turn)
        snprintf(pbuf + strlen(pbuf), sizeof pbuf - strlen(pbuf), "  [pozitia: %d]", selected);
    if (v->my_turn || v->game_over) attron(COLOR_PAIR(C_TITLE) | A_BOLD);
    mvprintw(12, 2, "%.*s", W - 4, pbuf);
    if (v->my_turn || v->game_over) attroff(COLOR_PAIR(C_TITLE) | A_BOLD);
    if (v->notice[0]) {
        attron(COLOR_PAIR(C_BOMB) | A_BOLD);
        mvprintw(13, 2, " %.*s ", W - 8, v->notice);
        attroff(COLOR_PAIR(C_BOMB) | A_BOLD);
    }

    /* ---- mana mea ---- */
    int hy = H - 6;                              /* cartile: hy .. hy+4 */
    int ly0 = 14, ly1 = hy - 2;                  /* log: ly0 .. ly1 */
    int rows = ly1 - ly0 + 1;
    int cnt = 0;
    while (cnt < LOG_LINES && v->log[cnt][0]) cnt++;
    int from = cnt > rows ? cnt - rows : 0;
    for (int i = from; i < cnt; i++) mvprintw(ly0 + (i - from), 2, "> %.*s", W - 6, v->log[i]);

    int n = v->hand_size;
    if (selected >= n) selected = n - 1;
    if (selected < 0) selected = 0;
    if (v->phase == PH_REINSERT) selected = -1;  /* nu se alege nicio carte */

    mvprintw(hy - 1, 2, "Mana ta (%.12s):", v->my_name);
    if (n > 0 && selected >= 0) {
        /* numele complet al cartii alese + ce face (cartile suprapuse isi arata doar inceputul) */
        int cx = 2 + 9 + (int)strnlen(v->my_name, 12) + 3;
        attron(A_BOLD);
        mvprintw(hy - 1, cx, "%s", v->hand[selected].name);
        attroff(A_BOLD);
        cx += (int)strlen(v->hand[selected].name) + 3;
        if (cx < W - 4) mvprintw(hy - 1, cx, "- %.*s", W - cx - 4, card_help(v->hand[selected].type));
    }

    int avail = W - 4, step = CARD_W + 1, compact = 0;
    if (n > 1 && n * step - 1 > avail) {
        step = (avail - CARD_W) / (n - 1);
        if (step < 3) step = 3;
        compact = 1;
    }
    /* de la stanga la dreapta: o carte o acopera partial pe precedenta (fara sa ascunda numele) */
    for (int i = 0; i < n; i++)
        draw_card(hy, 2 + i * step, &v->hand[i], i == selected, compact);

    /* ---- bara de ajutor ---- */
    const char *help;
    if (v->game_over)                         help = " R revansa | Q iesire ";
    else if (!v->my_turn)                     help = " <- -> vezi cartile | Q iesire ";
    else if (v->phase == PH_TURN)             help = " <- -> alege | ENTER joaca | D trage | Q iesire ";
    else if (v->phase == PH_NOPE)             help = " <- -> alege | ENTER joaca Nope | P lasa sa treaca | Q iesire ";
    else if (v->phase == PH_FAVOR)            help = " <- -> alege | ENTER da cartea | Q iesire ";
    else                                      help = " <- -> pozitie | T varf | B fund | ENTER pune | Q iesire ";
    attron(A_REVERSE);
    mvhline(H - 1, 0, ' ', W);
    mvaddstr(H - 1, 0, help);
    attroff(A_REVERSE);
    refresh();
}

int gui_handle_key(const GameView *v, int *selected) {
    int maxsel = (v->phase == PH_REINSERT && v->my_turn) ? v->deck_size : v->hand_size - 1;
    if (maxsel < 0) maxsel = 0;
    if (*selected > maxsel) *selected = maxsel;
    if (*selected < 0) *selected = 0;

    int ch = getch();
    switch (ch) {
        case KEY_LEFT:  if (*selected > 0) (*selected)--; return -1;
        case KEY_RIGHT: if (*selected < maxsel) (*selected)++; return -1;
        case 't': case 'T':
            if (v->phase == PH_REINSERT && v->my_turn) *selected = 0;
            return -1;
        case 'b': case 'B':
            if (v->phase == PH_REINSERT && v->my_turn) *selected = v->deck_size;
            return -1;
        case '\n': case '\r': case KEY_ENTER:
            if (!v->my_turn || v->game_over) return -1;
            if (v->phase == PH_REINSERT) return *selected;
            return v->hand_size > 0 ? *selected : -1;
        case 'd': case 'D':
            return (v->my_turn && v->phase == PH_TURN) ? -2 : -1;
        case 'p': case 'P': case ' ':
            return (v->my_turn && v->phase == PH_NOPE) ? -4 : -1;
        case 'r': case 'R':
            return v->game_over ? -5 : -1;
        case 'q': case 'Q': return -3;
        default: return -1;
    }
}

#ifdef GUI_DEMO
/* Demo cu date false: vezi doar interfata (nu e joc) */
int main(void) {
    GameView v;
    memset(&v, 0, sizeof v);
    strcpy(v.my_name, "Ana");
    strcpy(v.opp_name, "Bogdan");
    Card c[] = {
        {DEFUSE, "Defuse"}, {ATTACK, "Attack"}, {SKIP, "Skip"}, {NOPE, "Nope"},
        {CAT_TACOCAT, "Tacocat"}, {SEE_THE_FUTURE, "See the Future"}, {CAT_CATTERMELLON, "Cattermellon"}
    };
    for (int i = 0; i < 7; i++) v.hand[v.hand_size++] = c[i];
    v.opp_hand_size = 5;
    v.deck_size = 33;
    v.my_turn = 1;
    v.turn_is_mine = 1;
    v.turns_left = 1;
    v.phase = PH_TURN;
    v.has_discard = 1;
    v.discard_top = (Card){SHUFFLE, "Shuffle"};
    strcpy(v.prompt, "Tura ta: joaca o carte (ENTER) sau trage din pachet (D).");
    strcpy(v.log[0], "Bogdan joaca Shuffle.");
    strcpy(v.log[1], "Ai tras: Tacocat.");

    gui_init();
    int sel = 0, r;
    do {
        gui_draw(&v, sel);
        r = gui_handle_key(&v, &sel);
        if (r >= 0) snprintf(v.log[2], LOG_LEN, "Ai ales: %s", v.hand[r].name);
    } while (r != -3);
    gui_end();
    return 0;
}
#endif
