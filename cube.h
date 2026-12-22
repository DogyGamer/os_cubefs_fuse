#ifndef CUBE_H
#define CUBE_H

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>

enum { U = 0, R = 9, F = 18, D = 27, L = 36, B = 45 };
enum { MOVE_COUNT = 18, SCRAMBLE_LEN = 25, MAX_SOLUTION = 30 };

typedef struct {
    char sticker[54];
} Cube;

extern const Cube solved_cube;
extern const char move_names[MOVE_COUNT][3];

Cube turn(Cube cube, int move);
bool is_solved(Cube cube);
int inverse(int move);
void scramble(uint32_t seed, int moves[SCRAMBLE_LEN]);

void init_solver(void);
int solve(Cube cube, int moves[MAX_SOLUTION]);

void print_net(FILE *out, Cube cube, bool color);

#endif
