#ifndef ERRORS_H
#define ERRORS_H
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>

#define EO "failed to write to stdout"

extern ssize_t written;

void error_msg(const char msg[]);

#endif