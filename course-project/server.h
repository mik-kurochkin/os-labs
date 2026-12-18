#ifndef SERVER_H
#define SERVER_H

#include "game-logic.h"
#include "errors.h"
#include <stdbool.h>
#include <signal.h>
#include <netdb.h>
#include <unistd.h>
#include <string.h>
#include <arpa/inet.h>
#include <pthread.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <time.h>

#define MAX_CONNECTIONS 16
#define MAX_USERS 100

typedef struct {
    player_t* profile;
    int fd;
    bool is_active;
} client_t;

typedef struct {
    client_t* first_client;
    client_t* second_client;
} game_t;

static void signal_handler(int number);
int write_all(int fd, const void* data, size_t length);
int read_all(int fd, void* data, size_t length);
int read_line(int fd, char* buffer, size_t size);
int send_line(int fd, const char* message);
void send_stats(int fd, player_t* player);
int send_board(int fd, const char* name, char board[MAX_BOARD_SIZE][MAX_BOARD_SIZE]);
void init_player_boards(player_t* player);
void send_result(int fd, const char* result, player_t* player);
int parse_coordinate(const char* input, char* letter, int* number);
void finish_game(player_t* winner, player_t* loser, int winner_fd, int loser_fd);
void* game_thread(void* arg);
player_t* create_player(const char* login);

#endif