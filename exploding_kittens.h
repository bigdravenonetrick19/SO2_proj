#ifndef EXPLODING_KITTENS_H
#define EXPLODING_KITTENS_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <pthread.h>
/* ncurses NU se include aici: doar clientul (gui.c) il foloseste */

#define PORT 8080
#define MAX_NAME_LEN 32
#define MAX_CARDS 56   /* pachetul oficial are 56 de carti */
#define MAX_HAND  56   /* mana nu poate depasi pachetul */

#define LOG_LINES 8    /* cate evenimente vede clientul */
#define LOG_LEN   80
#define LOG_KEEP  64   /* cate evenimente pastreaza serverul */

typedef enum {
    EXPLODING_KITTEN, DEFUSE, ATTACK, SKIP, FAVOR, SHUFFLE, SEE_THE_FUTURE, NOPE,
    CAT_TACOCAT, CAT_CATTERMELLON, CAT_POTATO, CAT_BEARD, CAT_RAINBOW, UNKNOWN_CARD
} CardType;

typedef struct {
    CardType type;
    char name[30];
} Card;

typedef struct {
    int socket_fd;
    char name[MAX_NAME_LEN];
    int id;
    Card hand[MAX_HAND];
    int hand_size;
    int is_alive;
} Player;

/* Faza in care se afla jocul = ce trebuie sa se intample acum */
typedef enum {
    PH_TURN,      /* jucatorul curent joaca o carte sau trage */
    PH_NOPE,      /* o carte a fost jucata: cineva poate raspunde cu Nope */
    PH_FAVOR,     /* Favor: tinta alege ce carte da */
    PH_REINSERT,  /* Defuse folosit: se alege pozitia pisicii in pachet */
    PH_OVER       /* meci terminat */
} Phase;

typedef struct {
    char text[LOG_LEN];
    int  vis;          /* bit0 = vazut de jucatorul 0, bit1 = de jucatorul 1 */
} LogEntry;

typedef struct {
    int game_id;
    Player players[2];
    Card deck[MAX_CARDS];      /* varful pachetului = deck[deck_size-1] */
    int deck_size;
    Card discard[MAX_CARDS];
    int discard_size;
    int current_turn;          /* jucatorul a carui tura e */
    int game_running;
    int turns_left;            /* ture de jucat de current_turn (1 = normal, 2+ dupa Attack) */

    Phase phase;
    int actor;                 /* cine trebuie sa actioneze acum (depinde de faza) */

    /* actiune in asteptare (fereastra de Nope) */
    Card pending;
    int  pending_actor;
    int  pending_pair;         /* 1 daca e o pereche de pisici */
    int  nope_count;
    int  favor_taker;          /* cine primeste cartea la Favor */
    int  kitten_held;          /* 1 cat timp pisica e in mana, inainte de reinsert */

    /* See the Future: vazut doar de peek_player */
    int  peek_player;
    Card peek[3];
    int  peek_n;

    int winner;                /* -1 cat timp meciul continua */
    int wins[2];
    int matches;               /* meciuri terminate cu aceiasi jucatori */
    int starter;               /* cine a inceput ultimul meci */

    unsigned int seed;         /* rand_r: fiecare joc are generatorul lui (thread-safe) */
    LogEntry log[LOG_KEEP];
    int log_n;
} Game;

typedef enum {
    CMD_JOIN, CMD_WAITING, CMD_START_GAME, CMD_PLAY_CARD, CMD_DRAW_CARD,
    CMD_UPDATE_STATE, CMD_GAME_OVER, CMD_ERROR
} CommandType;

#endif
