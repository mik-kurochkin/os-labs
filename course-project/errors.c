#include "errors.h"

ssize_t written = 0;

void error_msg(const char msg[]) {
    char buffer[256];
    int len = snprintf(buffer, sizeof(buffer), "Error: %s\n", msg);
    write(STDERR_FILENO, buffer, len);
    exit(EXIT_FAILURE);
}