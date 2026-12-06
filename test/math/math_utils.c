#include "math_utils.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>

int add(int a, int b) {
    return a + b;
}

int multiply(int a, int b) {
    return a * b;
}

static int parse_int(const char *text, int *value)
{
    char *end;
    long parsed;

    errno = 0;
    parsed = strtol(text, &end, 10);
    if (errno != 0 || end == text || *end != '\0'
        || parsed < INT_MIN || parsed > INT_MAX) {
        return 0;
    }

    *value = (int)parsed;
    return 1;
}

void cmd_math(int argc, char *argv[])
{
    int a;
    int b;

    if (argc != 3) {
        printf("Usage: .MATH a b\n");
        return;
    }

    if (!parse_int(argv[1], &a) || !parse_int(argv[2], &b)) {
        printf("Invalid integer: both values must be in the range %d to %d\n",
               INT_MIN, INT_MAX);
        return;
    }

    if ((b > 0 && a > INT_MAX - b)
        || (b < 0 && a < INT_MIN - b)) {
        printf("Error: addition overflow\n");
        return;
    }

    if ((a > 0 && b > 0 && a > INT_MAX / b)
        || (a > 0 && b < 0 && b < INT_MIN / a)
        || (a < 0 && b > 0 && a < INT_MIN / b)
        || (a < 0 && b < 0
            && (a < INT_MAX / b))) {
        printf("Error: multiplication overflow\n");
        return;
    }

    printf("add(%d, %d) = %d\n",      a, b, add(a, b));
    printf("multiply(%d, %d) = %d\n", a, b, multiply(a, b));
}