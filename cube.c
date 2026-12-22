#include "cube.h"

#include <string.h>

const Cube solved_cube = {{
    'U', 'U', 'U', 'U', 'U', 'U', 'U', 'U', 'U',
    'R', 'R', 'R', 'R', 'R', 'R', 'R', 'R', 'R',
    'F', 'F', 'F', 'F', 'F', 'F', 'F', 'F', 'F',
    'D', 'D', 'D', 'D', 'D', 'D', 'D', 'D', 'D',
    'L', 'L', 'L', 'L', 'L', 'L', 'L', 'L', 'L',
    'B', 'B', 'B', 'B', 'B', 'B', 'B', 'B', 'B'
}};

const char move_names[MOVE_COUNT][3] = {
    "U", "U2", "Ui",
    "R", "R2", "Ri",
    "F", "F2", "Fi",
    "D", "D2", "Di",
    "L", "L2", "Li",
    "B", "B2", "Bi"
};

static void cycle(char stickers[], int a, int b, int c, int d) {
    char last = stickers[d];
    stickers[d] = stickers[c];
    stickers[c] = stickers[b];
    stickers[b] = stickers[a];
    stickers[a] = last;
}

static void rotate_face(char face[]) {
    cycle(face, 0, 2, 8, 6);
    cycle(face, 1, 5, 7, 3);
}

static void turn_clockwise(char stickers[], char face) {
    switch (face) {
    case 'U':
        rotate_face(stickers + U);
        cycle(stickers, F+0, L+0, B+0, R+0);
        cycle(stickers, F+1, L+1, B+1, R+1);
        cycle(stickers, F+2, L+2, B+2, R+2);
        break;

    case 'R':
        rotate_face(stickers + R);
        cycle(stickers, F+2, U+2, B+6, D+2);
        cycle(stickers, F+5, U+5, B+3, D+5);
        cycle(stickers, F+8, U+8, B+0, D+8);
        break;


    case 'F':
        rotate_face(stickers + F);
        cycle(stickers, U+6, R+0, D+2, L+8);
        cycle(stickers, U+7, R+3, D+1, L+5);
        cycle(stickers, U+8, R+6, D+0, L+2);
        break;

    case 'D':
        rotate_face(stickers + D);
        cycle(stickers, F+6, R+6, B+6, L+6);
        cycle(stickers, F+7, R+7, B+7, L+7);
        cycle(stickers, F+8, R+8, B+8, L+8);
        break;

    case 'L':
        rotate_face(stickers + L);
        cycle(stickers, F+0, D+0, B+8, U+0);
        cycle(stickers, F+3, D+3, B+5, U+3);
        cycle(stickers, F+6, D+6, B+2, U+6);
        break;

    case 'B':
        rotate_face(stickers + B);
        cycle(stickers, U+0, L+6, D+8, R+2);
        cycle(stickers, U+1, L+3, D+7, R+5);
        cycle(stickers, U+2, L+0, D+6, R+8);
        break;
    }
}

Cube turn(Cube cube, int move) {
    char face = move_names[move][0];
    char suffix = move_names[move][1];

    int turns = 1;
    if (suffix == '2')
        turns = 2;
    if (suffix == 'i')
        turns = 3;

    for (int i = 0; i < turns; i++)
        turn_clockwise(cube.sticker, face);

    return cube;
}

bool is_solved(Cube cube) {
    return memcmp(cube.sticker, solved_cube.sticker, 54) == 0;
}

int inverse(int move) {
    char suffix = move_names[move][1];
    if (suffix == '2')
        return move;
    if (suffix == 'i')
        return move - 2;
    return move + 2;
}

void scramble(uint32_t seed, int moves[SCRAMBLE_LEN]) {
    int count = 0;
    char previous_face = 0;

    while (count < SCRAMBLE_LEN) {
        seed = 1664525u * seed + 1013904223u;
        uint64_t scaled = (uint64_t)seed * MOVE_COUNT;
        int move = scaled >> 32;
        char face = move_names[move][0];
        if (face == previous_face)
            continue;

        moves[count] = move;
        count++;
        previous_face = face;
    }
}
