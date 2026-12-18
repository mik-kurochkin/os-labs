#ifndef GAME_LOGIC_H
#define GAME_LOGIC_H

#include "errors.h"
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <stdio.h>
#include <stdbool.h>
#include <time.h>

extern const size_t TOTAL_SHIP_DECKS;
#define MAX_BOARD_SIZE 100

typedef struct {
    unsigned int wins;
    unsigned int losses;
    unsigned int total_hits;
    unsigned int total_misses;
} statistics_t;

typedef struct {
    char login[16];
    bool is_active;
    char own_board[MAX_BOARD_SIZE][MAX_BOARD_SIZE];
    char enemy_board[MAX_BOARD_SIZE][MAX_BOARD_SIZE];
    unsigned int hits;
    statistics_t stats;
} player_t;

typedef enum {
    V = 0,
    H = 1
} pl_t;

void init_board(size_t size, char board[size][size]);
void render(size_t size, char board[size][size]);
bool placement(size_t size, char board[size][size], char letter, int number, int ship_len, pl_t type);
void place_ships_random(size_t size, char board[size][size]);
int shoot(size_t size, player_t* shooter, player_t* target, char letter, int number);
bool is_win(player_t player);
void record_win(player_t* winner, player_t* loser);
void show_stats(player_t player);


#endif