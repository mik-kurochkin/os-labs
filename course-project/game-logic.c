#include "game-logic.h"

const size_t TOTAL_SHIP_DECKS = 1*4 + 2*3 + 3*2 + 4*1;

void init_board(size_t size, char board[size][size]) {
    for (size_t i = 0; i < size; i++) {
        for (size_t j = 0; j < size; j++) {
            board[i][j] = '~';
        }
    }
}

void render(size_t size, char board[size][size]) {
    size_t line_size = 3 + size * 4 + 2;
    char line[line_size];
    for (size_t i = 0; i < size; i++) {
        for (size_t k = 0; k < line_size - 1; k++) {
            if (k == 0 || k == 1 || k == 2) {
                line[k] = ' ';
            } else if ((k - 3) % 4 == 0) {
                line[k] = '+';
            } else {
                line[k] = '-';
            }
        }
        line[line_size - 1] = '\n';
        written = write(STDOUT_FILENO, line, line_size);
        if (written != line_size) {
            error_msg(EO);
        }
        
        for (size_t j = 1; j < line_size - 1; j++) {
            if (j == 1 && i + 1 < 10) {
                line[j - 1] = ' ';
                line[j] = '1' + i;
            } else if (j == 1 && i + 1 >= 10) {
                line[j - 1] = '0' + (i + 1) / 10;
                line[j] = '0' + (i + 1) % 10;
            } else if (j % 2 == 0) {
                line[j] = ' ';
            } else if ((j - 3) % 4 == 0) {
                line[j] = '|';
            }
            else {
                line[j] = board[i][(j - 5) / 4];
            }
        }
        written = write(STDOUT_FILENO, line, line_size);
        if (written != line_size) {
            error_msg(EO);
        }
    }

    for (size_t k = 0; k < line_size - 1; k++) {
            if (k == 0 || k == 1 || k == 2) {
                line[k] = ' ';
            } else if ((k - 3) % 4 == 0) {
                line[k] = '+';
            } else {
                line[k] = '-';
            }
        }
    written = write(STDOUT_FILENO, line, line_size);
    if (written != line_size) {
        error_msg(EO);
    }

    for (size_t pos = 0; pos < line_size - 1; pos++) {
         if ((pos - 5) % 4 == 0 && pos >= 3) {
            line[pos] = 'A' + (pos - 5) / 4;
         } else {
            line[pos] = ' ';
         }
    }
    written = write(STDOUT_FILENO, line, line_size);
    if (written != line_size) {
        error_msg(EO);
    }
}

bool placement(size_t size, char board[size][size], char letter, int number, int ship_len, pl_t type) {
    int x = letter - 'A';
    int y = --number;
    if (x < 0 || y < 0 || x > size - 1 || y > size - 1) {
        return false;
    }

    if (type == V) {
        if (y + ship_len > size) {
            return false;
        }
        for (int i = y; i < y + ship_len; i++) {
            for (int dx = -1; dx < 2; dx++) {
                for (int dy = -1; dy < 2; dy++) {
                    if (x + dx >= 0 && i + dy >= 0 && x + dx < size && i + dy < size) {
                        if (board[i + dy][x + dx] != '~') {
                            return false;
                        }
                    }
                }
            }
        }
        for (int i = y; i < y + ship_len; i++) {
            board[i][x] = 'S';
        }
    } else if (type == H) {
        if (x + ship_len > size) {
            return false;
        }
        for (int i = x; i < x + ship_len; i++) {
            for (int dx = -1; dx < 2; dx++) {
                for (int dy = -1; dy < 2; dy++) {
                    if (i + dx >= 0 && y + dy >= 0 && i + dx < size && y + dy < size) {
                        if (board[y + dy][i + dx] != '~') {
                            return false;
                        }
                    }
                }
            }
        }
        for (int i = x; i < x + ship_len; i++) {
            board[y][i] = 'S';
        }
    }

    return true;
}

void place_ships_random(size_t size, char board[size][size]) {
    int fleet[] = {4, 3, 3, 2, 2, 2, 1, 1, 1, 1};
    int fleet_size = sizeof(fleet) / sizeof(fleet[0]);

    for (int i = 0; i < fleet_size; i++) {
        int ship_len = fleet[i];
        bool placed = false;

        while (!placed) {
            char letter = 'A' + (rand() % size);
            int number = 1 + (rand() % size);
            pl_t type = (rand() % 2 == 0) ? V : H;

            if (placement(size, board, letter, number, ship_len, type)) {
                placed = true;
            }
        }
    }
}


int shoot(size_t size, player_t* shooter, player_t* target, char letter, int number) {
    int x = letter - 'A';
    int y = --number;
    char report[64];
    if (x < 0 || x >= size || y < 0 || y >= size) {
        return -2;
    }

    switch(target->own_board[y][x]) {
        case 'S':
            target->own_board[y][x] = 'X';
            shooter->enemy_board[y][x] = 'X';
            shooter->hits++;
            shooter->stats.total_hits++;

            return 1;
        case '~':
            target->own_board[y][x] = '*';
            shooter->enemy_board[y][x] = '*';
            shooter->stats.total_misses++;

            return 0;
        case '*':
            return -1;
        default:
            error_msg("unexpected character on board");
    }
}

bool is_win(player_t player) {
    if (player.hits == TOTAL_SHIP_DECKS) {
        return true;
    } else {
        return false;
    }
}

void record_win(player_t* winner, player_t* loser) {
    winner->stats.wins++;
    winner->hits = 0;
    loser->stats.losses++;
    loser->hits = 0;
}

void show_stats(player_t player) {
    size_t field_len = 10;
    size_t field_count = 4;
    size_t line_size = field_len * field_count + field_count + 1;
    char line[line_size + 1];
    line[line_size] = '\n';

    const char *headers[] = {"WINS", "LOSSES", "WINRATE", "ACCURACY"};

    char wins[11];
    char losses[11];
    char accuracy[11];
    char winrate_str[11];

    snprintf(wins, sizeof(wins), "%d", player.stats.wins);
    snprintf(losses, sizeof(losses), "%d", player.stats.losses);

    size_t total_shots = player.stats.total_hits + player.stats.total_misses;
    double acc = total_shots > 0
        ? (double)player.stats.total_hits / total_shots * 100
        : 0.0;

    snprintf(accuracy, sizeof(accuracy), "%.2f%%", acc);

    size_t total_games = player.stats.wins + player.stats.losses;
    double winrate = total_games > 0
        ? (double)player.stats.wins / total_games * 100
        : 0.0;

    snprintf(winrate_str, sizeof(winrate_str), "%.2f%%", winrate);
    const char *values[] = {wins, losses, winrate_str, accuracy};

    for (size_t i = 0; i < line_size; i++) {
        if (i % (field_len + 1) == 0) {
            line[i] = '+';
        } else {
            line[i] = '-';
        }
    }
    written = write(STDOUT_FILENO, line, line_size + 1);
    if (written != line_size + 1) {
        error_msg(EO);
    }

    for (size_t i = 0; i < line_size; i++) {
        if (i % (field_len + 1) == 0) {
            line[i] = '|';
        } else {
            line[i] = ' ';
        }
    }
    written = write(STDOUT_FILENO, line, line_size + 1);
    if (written != line_size + 1) {
        error_msg(EO);
    }

    for (size_t i = 0; i < line_size; i++) {
        if (i % (field_len + 1) == 0) {
            line[i] = '|';
        } else {
            line[i] = ' ';
        }
    }

    for (size_t i = 0; i < field_count; i++) {
        size_t len = strlen(headers[i]);
        size_t padding = (field_len - len) / 2;
        size_t start = i * (field_len + 1) + 1;

        memcpy(line + start + padding, headers[i], len);
    }
    written = write(STDOUT_FILENO, line, line_size + 1);
    if (written != line_size + 1) {
        error_msg(EO);
    }
    
    for (size_t i = 0; i < line_size; i++) {
        if (i % (field_len + 1) == 0) {
            line[i] = '|';
        } else {
            line[i] = ' ';
        }
    }
    written = write(STDOUT_FILENO, line, line_size + 1);
    if (written != line_size + 1) {
        error_msg(EO);
    }

    for (size_t i = 0; i < line_size; i++) {
        if (i % (field_len + 1) == 0) {
            line[i] = '+';
        } else {
            line[i] = '-';
        }
    }
    written = write(STDOUT_FILENO, line, line_size + 1);
    if (written != line_size + 1) {
        error_msg(EO);
    }

    for (size_t i = 0; i < line_size; i++) {
        if (i % (field_len + 1) == 0) {
            line[i] = '|';
        } else {
            line[i] = ' ';
        }
    }

    for (size_t i = 0; i < field_count; i++) {
        size_t len = strlen(values[i]);
        if (len > field_len) {
            len = field_len;
        }

        size_t padding = (field_len - len) / 2;
        size_t start = i * (field_len + 1) + 1;

        memcpy(line + start + padding, values[i], len);
    }
    written = write(STDOUT_FILENO, line, line_size + 1);
    if (written != line_size + 1) {
        error_msg(EO);
    }

    for (size_t i = 0; i < line_size; i++) {
        if (i % (field_len + 1) == 0) {
            line[i] = '+';
        } else {
            line[i] = '-';
        }
    }
    written = write(STDOUT_FILENO, line, line_size + 1);
    if (written != line_size + 1) {
        error_msg(EO);
    }
}