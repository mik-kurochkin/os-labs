#include "game-logic.h"


#include <stdlib.h>
#include <string.h>
#include <errno.h>
#include <unistd.h>
#include <sys/socket.h>
#include <arpa/inet.h>

#define SIZE 10
#define LOGIN_SIZE 16
#define SERVER_IP "127.0.0.1"
#define SERVER_PORT 8080
#define BUFFER_SIZE 128

char own_board[SIZE][SIZE];
char enemy_board[SIZE][SIZE];

int socket_fd = -1;

int write_all(int fd, const void* buffer, size_t size) {
    const char* ptr = buffer;
    size_t written = 0;

    while (written < size) {
        ssize_t result = write(fd, ptr + written, size - written);

        if (result < 0) {
            if (errno == EINTR)
                continue;

            return -1;
        }

        if (result == 0)
            return -1;

        written += (size_t)result;
    }

    return 0;
}

int read_line(int fd, char* buffer, size_t capacity) {
    size_t length = 0;
    char c;

    if (capacity < 2)
        return -1;

    while (1) {
        ssize_t result = read(fd, &c, 1);

        if (result < 0) {
            if (errno == EINTR)
                continue;

            return -1;
        }

        if (result == 0)
            return length == 0 ? 0 : -1;

        if (c == '\n')
            break;

        if (length + 1 >= capacity)
            return -1;

        if (c != '\r')
            buffer[length++] = c;
    }

    buffer[length] = '\0';
    return 1;
}

int read_input(char* buffer, size_t capacity) {
    size_t length = 0;
    char c;

    if (capacity < 2)
        return -1;

    while (1) {
        ssize_t result = read(STDIN_FILENO, &c, 1);

        if (result < 0) {
            if (errno == EINTR)
                continue;

            return -1;
        }

        if (result == 0)
            return -1;

        if (c == '\n')
            break;

        if (c == '\r')
            continue;

        if (length + 1 < capacity)
            buffer[length++] = c;
    }

    buffer[length] = '\0';
    return 0;
}

void print_text(const char* text) {
    write_all(STDOUT_FILENO, text, strlen(text));
}

int parse_number(const char** ptr, unsigned int* value) {
    unsigned int number = 0;
    int found = 0;

    while (**ptr == ' ')
        (*ptr)++;

    while (**ptr >= '0' && **ptr <= '9') {
        number = number * 10 + (unsigned int)(**ptr - '0');
        (*ptr)++;
        found = 1;
    }

    if (!found)
        return -1;

    *value = number;
    return 0;
}

int parse_stats(const char* line, player_t* player) {
    const char* ptr = line + 5;

    if (strncmp(line, "STATS", 5) != 0)
        return -1;

    if (parse_number(&ptr, &player->stats.wins) < 0)
        return -1;

    if (parse_number(&ptr, &player->stats.losses) < 0)
        return -1;

    if (parse_number(&ptr, &player->stats.total_hits) < 0)
        return -1;

    if (parse_number(&ptr, &player->stats.total_misses) < 0)
        return -1;

    return 0;
}

void print_stats(const char* line) {
    player_t player = {0};

    if (parse_stats(line, &player) < 0) {
        print_text("statistics error\n");
        return;
    }

    show_stats(player);
}

int receive_board(char board[SIZE][SIZE]) {
    char line[BUFFER_SIZE];

    for (size_t i = 0; i < SIZE; i++) {
        int result = read_line(socket_fd, line, sizeof(line));

        if (result <= 0)
            return -1;

        if (strlen(line) != SIZE)
            return -1;

        memcpy(board[i], line, SIZE);
    }

    return 0;
}

void print_boards() {
    print_text("\nyour board:\n");
    render(SIZE, own_board);

    print_text("\nenemy board:\n");
    render(SIZE, enemy_board);
}

int parse_coordinate(const char* input, char* letter, unsigned int* number) {
    size_t length = strlen(input);

    if (length < 2 || length > 3)
        return -1;

    char row = input[0];

    if (row >= 'a' && row <= 'j')
        row = (char)(row - 'a' + 'A');

    if (row < 'A' || row > 'J')
        return -1;

    unsigned int value = 0;

    for (size_t i = 1; i < length; i++) {
        if (input[i] < '0' || input[i] > '9')
            return -1;

        value = value * 10 + (unsigned int)(input[i] - '0');
    }

    if (value < 1 || value > SIZE)
        return -1;

    *letter = row;
    *number = value;

    return 0;
}

int send_coordinate(char letter, unsigned int number) {
    char message[8];
    size_t length = 0;

    message[length++] = letter;

    if (number >= 10)
        message[length++] = '1';

    message[length++] = (char)('0' + number % 10);
    message[length++] = '\n';

    return write_all(socket_fd, message, length);
}

int ask_coordinate() {
    char input[BUFFER_SIZE];
    char letter;
    unsigned int number;

    while (1) {
        print_text("your turn. enter coordinate (A1-J10): ");

        if (read_input(input, sizeof(input)) < 0)
            return -1;

        if (parse_coordinate(input, &letter, &number) < 0) {
            print_text("invalid coordinate\n");
            continue;
        }

        return send_coordinate(letter, number);
    }
}

void print_opponent_shot(const char* line) {
    const char* ptr = line + strlen("OPPONENT_SHOT");

    while (*ptr == ' ')
        ptr++;

    if (strlen(ptr) < 2) {
        print_text("opponent made a move\n");
        return;
    }

    if (strstr(ptr, "HIT") != NULL)
        print_text("opponent hit your ship!\n");
    else if (strstr(ptr, "MISS") != NULL)
        print_text("opponent missed!\n");
}

int connect_to_server() {
    struct sockaddr_in address;

    socket_fd = socket(AF_INET, SOCK_STREAM, 0);

    if (socket_fd < 0) {
        print_text("socket error\n");
        return -1;
    }

    memset(&address, 0, sizeof(address));

    address.sin_family = AF_INET;
    address.sin_port = htons(SERVER_PORT);

    if (inet_pton(AF_INET, SERVER_IP, &address.sin_addr) != 1) {
        print_text("invalid server address\n");
        close(socket_fd);
        socket_fd = -1;
        return -1;
    }

    if (connect(socket_fd, (struct sockaddr*)&address, sizeof(address)) < 0) {
        print_text("connection error\n");
        close(socket_fd);
        socket_fd = -1;
        return -1;
    }

    return 0;
}

int main() {
    char login[LOGIN_SIZE] = {0};
    char line[BUFFER_SIZE];

    if (connect_to_server() < 0)
        return EXIT_FAILURE;

    print_text("login (max 15 characters): ");

    if (read_input(login, LOGIN_SIZE) < 0) {
        close(socket_fd);
        return EXIT_FAILURE;
    }

    if (write_all(socket_fd, login, LOGIN_SIZE) < 0) {
        print_text("server disconnected\n");
        close(socket_fd);
        return EXIT_FAILURE;
    }

    while (1) {
        int result = read_line(socket_fd, line, sizeof(line));

        if (result <= 0) {
            print_text("server disconnected\n");
            break;
        }

        if (strncmp(line, "STATS", 5) == 0) {
            print_stats(line);
        }
        else if (strcmp(line, "WAITING_FOR_PLAYER") == 0) {
            print_text("waiting for another player...\n");
        }
        else if (strcmp(line, "START") == 0) {
            print_text("game started!\n");
        }
        else if (strcmp(line, "OWN") == 0) {
            if (receive_board(own_board) < 0) {
                print_text("failed to receive your board\n");
                break;
            }
        }
        else if (strcmp(line, "ENEMY") == 0) {
            if (receive_board(enemy_board) < 0) {
                print_text("failed to receive enemy board\n");
                break;
            }

            print_boards();
        }
        else if (strcmp(line, "TURN") == 0) {
            if (ask_coordinate() < 0) {
                print_text("failed to send coordinate\n");
                break;
            }
        }
        else if (strcmp(line, "WAIT") == 0) {
            print_text("waiting for opponent's move...\n");
        }
        else if (strcmp(line, "HIT") == 0) {
            print_text("you hit!\n");
        }
        else if (strcmp(line, "MISS") == 0) {
            print_text("you missed!\n");
        }
        else if (strcmp(line, "REPEAT") == 0) {
            print_text("you have already shot at this coordinate!\n");
        }
        else if (strcmp(line, "BAD") == 0) {
            print_text("invalid coordinate\n");
        }
        else if (strncmp(line, "OPPONENT_SHOT", 13) == 0) {
            print_opponent_shot(line);
        }
        else if (strcmp(line, "WIN") == 0) {
            print_text("you win!\n");
        }
        else if (strcmp(line, "LOSE") == 0) {
            print_text("you lose!\n");
        }
        else if (strcmp(line, "OPPONENT_DISCONNECTED") == 0) {
            print_text("opponent disconnected\n");
        }
        else if (strcmp(line, "END") == 0) {
            print_text("game finished\n");
            break;
        }
        else if (strcmp(line, "SERVER_FULL") == 0) {
            print_text("server is full\n");
            break;
        }
        else if (strcmp(line, "LOGIN_ERROR") == 0) {
            print_text("this login is already online or unavailable\n");
            break;
        }
        else if (strcmp(line, "SERVER_ERROR") == 0 ||
                 strcmp(line, "SERVER_SHUTDOWN") == 0) {
            print_text("server error or shutdown\n");
            break;
        }
    }

    close(socket_fd);
    return 0;
}