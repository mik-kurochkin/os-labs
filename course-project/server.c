#include "server.h"

bool running = true;

int server_fd = -1;
client_t clients[MAX_CONNECTIONS];
player_t profiles[MAX_USERS];
size_t players_count = 0;
pthread_mutex_t game_mutex = PTHREAD_MUTEX_INITIALIZER;

int write_all(int fd, const void* data, size_t length) {
    const char* ptr = data;
    size_t total = 0;

    while (total < length) {
        ssize_t n = write(fd, ptr + total, length - total);

        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }

        if (n == 0)
            return -1;

        total += (size_t)n;
    }

    return 0;
}

int read_all(int fd, void* data, size_t length) {
    char* ptr = data;
    size_t total = 0;

    while (total < length) {
        ssize_t n = read(fd, ptr + total, length - total);

        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }

        if (n == 0)
            return -1;

        total += (size_t)n;
    }

    return 0;
}

int read_line(int fd, char* buffer, size_t size) {
    size_t pos = 0;

    if (size < 2)
        return -1;

    while (pos < size - 1) {
        char c;
        ssize_t n = read(fd, &c, 1);

        if (n < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }

        if (n == 0)
            return -1;

        if (c == '\n')
            break;

        if (c != '\r')
            buffer[pos++] = c;
    }

    buffer[pos] = '\0';
    return (int)pos;
}

int send_line(int fd, const char* message) {
    if (write_all(fd, message, strlen(message)) < 0)
        return -1;

    return write_all(fd, "\n", 1);
}

void send_stats(int fd, player_t* player) {
    char message[128];

    pthread_mutex_lock(&game_mutex);

    int length = snprintf(
        message,
        sizeof(message),
        "STATS %u %u %u %u\n",
        player->stats.wins,
        player->stats.losses,
        player->stats.total_hits,
        player->stats.total_misses
    );

    pthread_mutex_unlock(&game_mutex);

    if (length > 0 && (size_t)length < sizeof(message))
        write_all(fd, message, (size_t)length);
}

int send_board(int fd, const char* name, char board[MAX_BOARD_SIZE][MAX_BOARD_SIZE]) {
    if (send_line(fd, name) < 0)
        return -1;

    for (int i = 0; i < 10; i++) {
        if (write_all(fd, board[i], 10) < 0)
            return -1;

        if (write_all(fd, "\n", 1) < 0)
            return -1;
    }

    return 0;
}

void init_player_boards(player_t* player) {
    char board[10][10];

    memset(player->own_board, '~', sizeof(player->own_board));
    memset(player->enemy_board, '~', sizeof(player->enemy_board));

    init_board(10, board);
    place_ships_random(10, board);

    for (int i = 0; i < 10; i++)
        memcpy(player->own_board[i], board[i], 10);

    player->hits = 0;
}

void send_result(int fd, const char* result, player_t* player) {
    send_line(fd, result);
    send_stats(fd, player);
    send_line(fd, "END");
}

void signal_handler(int number) {
    (void)number;
    running = false;

    if (server_fd != -1)
        close(server_fd);
}

int parse_coordinate(const char* input, char* letter, int* number) {
    if (input[0] == '\0')
        return 0;

    char c = (char)toupper((unsigned char)input[0]);

    if (c < 'A' || c > 'J')
        return 0;

    if (input[1] < '0' || input[1] > '9')
        return 0;

    int value = 0;
    int i = 1;

    while (input[i] >= '0' && input[i] <= '9') {
        value = value * 10 + input[i] - '0';
        i++;
    }

    if (input[i] != '\0' || value < 1 || value > 10)
        return 0;

    *letter = c;
    *number = value;

    return 1;
}

void finish_game(player_t* winner, player_t* loser, int winner_fd, int loser_fd) {
    pthread_mutex_lock(&game_mutex);
    record_win(winner, loser);
    pthread_mutex_unlock(&game_mutex);

    send_result(winner_fd, "WIN", winner);
    send_result(loser_fd, "LOSE", loser);
}

void* game_thread(void* arg) {
    game_t* game = arg;

    client_t* client_1 = game->first_client;
    client_t* client_2 = game->second_client;

    int fd_1 = client_1->fd;
    int fd_2 = client_2->fd;

    player_t* player_1 = client_1->profile;
    player_t* player_2 = client_2->profile;

    init_player_boards(player_1);
    init_player_boards(player_2);

    send_line(fd_1, "START");
    send_line(fd_2, "START");

    int current_fd = fd_1;
    int other_fd = fd_2;

    player_t* attacker = player_1;
    player_t* target = player_2;

    bool game_running = true;

    while (game_running) {
        if (send_board(fd_1, "OWN", player_1->own_board) < 0 ||
            send_board(fd_1, "ENEMY", player_1->enemy_board) < 0 ||
            send_board(fd_2, "OWN", player_2->own_board) < 0 ||
            send_board(fd_2, "ENEMY", player_2->enemy_board) < 0) {
            break;
        }

        if (send_line(current_fd, "TURN") < 0 ||
            send_line(other_fd, "WAIT") < 0) {
            break;
        }

        char input[32];

        if (read_line(current_fd, input, sizeof(input)) <= 0) {
            send_line(other_fd, "OPPONENT_DISCONNECTED");

            pthread_mutex_lock(&game_mutex);
            record_win(target, attacker);
            pthread_mutex_unlock(&game_mutex);

            send_result(other_fd, "WIN", target);
            game_running = false;
            break;
        }

        char letter;
        int number;

        if (!parse_coordinate(input, &letter, &number)) {
            send_line(current_fd, "BAD");
            continue;
        }

        int result = shoot(10, attacker, target, letter, number);

        if (result == -1) {
            send_line(current_fd, "REPEAT");
            continue;
        }

        if (result == -2) {
            send_line(current_fd, "BAD");
            continue;
        }

        char message[64];

        if (result == 1) {
            send_line(current_fd, "HIT");

            snprintf(
                message,
                sizeof(message),
                "OPPONENT_SHOT %c%d HIT",
                letter,
                number
            );

            send_line(other_fd, message);
        }
        else if (result == 0) {
            send_line(current_fd, "MISS");

            snprintf(
                message,
                sizeof(message),
                "OPPONENT_SHOT %c%d MISS",
                letter,
                number
            );

            send_line(other_fd, message);
        }
        else {
            send_line(current_fd, "BAD");
            continue;
        }

        if (is_win(*attacker)) {
            finish_game(attacker, target, current_fd, other_fd);
            game_running = false;
            break;
        }

        if (result == 0) {
            int temp_fd = current_fd;
            current_fd = other_fd;
            other_fd = temp_fd;

            player_t* temp_player = attacker;
            attacker = target;
            target = temp_player;
        }
    }

    close(fd_1);
    close(fd_2);

    pthread_mutex_lock(&game_mutex);

    player_1->is_active = false;
    player_2->is_active = false;

    client_1->is_active = false;
    client_2->is_active = false;

    pthread_mutex_unlock(&game_mutex);

    free(game);
    return NULL;
}

player_t* create_player(const char* login) {
    for (size_t i = 0; i < players_count; i++) {
        if (strcmp(profiles[i].login, login) == 0)
            return &profiles[i];
    }

    if (players_count >= MAX_USERS)
        return NULL;

    player_t* player = &profiles[players_count++];

    memset(player, 0, sizeof(*player));
    strncpy(player->login, login, sizeof(player->login) - 1);

    return player;
}

int main(int argc, char* argv[]) {
    if (argc != 2) {
        error_msg("Usage: ./server PORT\n");
    }

    srand((unsigned int)time(NULL));

    signal(SIGINT, signal_handler);
    signal(SIGPIPE, SIG_IGN);

    struct addrinfo hints;
    memset(&hints, 0, sizeof(hints));

    hints.ai_family = AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = AI_PASSIVE;

    struct addrinfo* infos = NULL;

    if (getaddrinfo(NULL, argv[1], &hints, &infos) != 0) {
        error_msg("getaddrinfo error\n");
    }

    for (struct addrinfo* it = infos; it != NULL; it = it->ai_next) {
        server_fd = socket(it->ai_family, it->ai_socktype, 0);

        if (server_fd < 0)
            continue;

        int opt = 1;

        setsockopt(server_fd, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));

        if (bind(server_fd, it->ai_addr, it->ai_addrlen) == 0 &&
            listen(server_fd, MAX_CONNECTIONS) == 0) {
            break;
        }

        close(server_fd);
        server_fd = -1;
    }

    freeaddrinfo(infos);

    if (server_fd < 0) {
        error_msg("server creation error\n");
    }

    write_all(STDOUT_FILENO, "Server started\n", 15);

    int waiting_queue[2];
    int waiting_count = 0;

    while (running) {
        int client_fd = accept(server_fd, NULL, NULL);

        if (client_fd < 0) {
            if (!running || errno == EBADF || errno == EINVAL)
                break;

            if (errno == EINTR)
                continue;

            continue;
        }

        char login[17] = {0};

        if (read_all(client_fd, login, 16) < 0) {
            close(client_fd);
            continue;
        }

        login[16] = '\0';

        int slot = -1;

        pthread_mutex_lock(&game_mutex);

        for (int i = 0; i < MAX_CONNECTIONS; i++) {
            if (!clients[i].is_active) {
                slot = i;
                break;
            }
        }

        if (slot == -1) {
            pthread_mutex_unlock(&game_mutex);
            send_line(client_fd, "SERVER_FULL");
            close(client_fd);
            continue;
        }

        player_t* profile = create_player(login);

        if (profile == NULL || profile->is_active) {
            pthread_mutex_unlock(&game_mutex);

            send_line(client_fd, "LOGIN_ERROR");
            close(client_fd);
            continue;
        }

        profile->is_active = true;

        clients[slot].fd = client_fd;
        clients[slot].profile = profile;
        clients[slot].is_active = true;

        pthread_mutex_unlock(&game_mutex);

        send_stats(client_fd, profile);
        send_line(client_fd, "WAITING_FOR_PLAYER");

        waiting_queue[waiting_count++] = slot;

        if (waiting_count == 2) {
            int first = waiting_queue[0];
            int second = waiting_queue[1];

            waiting_count = 0;

            game_t* game = malloc(sizeof(*game));

            if (game == NULL) {
                send_line(clients[first].fd, "SERVER_ERROR");
                send_line(clients[second].fd, "SERVER_ERROR");

                close(clients[first].fd);
                close(clients[second].fd);

                pthread_mutex_lock(&game_mutex);

                clients[first].is_active = false;
                clients[second].is_active = false;

                clients[first].profile->is_active = false;
                clients[second].profile->is_active = false;

                pthread_mutex_unlock(&game_mutex);
                continue;
            }

            game->first_client = &clients[first];
            game->second_client = &clients[second];

            pthread_t thread;

            if (pthread_create(&thread, NULL, game_thread, game) != 0) {
                close(clients[first].fd);
                close(clients[second].fd);

                pthread_mutex_lock(&game_mutex);

                clients[first].is_active = false;
                clients[second].is_active = false;

                clients[first].profile->is_active = false;
                clients[second].profile->is_active = false;

                pthread_mutex_unlock(&game_mutex);

                free(game);
            }
            else {
                pthread_detach(thread);
            }
        }
    }

    if (server_fd >= 0) {
        close(server_fd);
        server_fd = -1;
    }

    if (waiting_count > 0) {
        int slot = waiting_queue[0];

        send_line(clients[slot].fd, "SERVER_SHUTDOWN");
        close(clients[slot].fd);

        pthread_mutex_lock(&game_mutex);

        clients[slot].is_active = false;
        clients[slot].profile->is_active = false;

        pthread_mutex_unlock(&game_mutex);
    }

    return 0;
}