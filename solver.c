#include "cube.h"

#include <stdlib.h>
#include <string.h>

static const int corners[8][3] = {
    {D+6, B+8, L+6}, {D+2, F+8, R+6}, {D+0, L+8, F+6}, {D+8, R+8, B+6},
    {U+2, B+0, R+2}, {U+6, F+0, L+2}, {U+0, L+0, B+2}, {U+8, R+0, F+2}
};

static const int edges[12][2] = {
    {D+7, B+7}, {D+1, F+7}, {D+3, L+7}, {D+5, R+7},
    {U+1, B+1}, {U+7, F+1}, {U+3, L+1}, {U+5, R+1},
    {B+5, L+3}, {B+3, R+5}, {F+3, L+5}, {F+5, R+3}
};

#define EDGE_MASKS (1 << 12)

static int slice_id[EDGE_MASKS];

static bool is_ud(char color) {
    return color == 'U' || color == 'D';
}

static int twist(Cube cube) {
    int code = 0;
    for (int i = 0; i < 7; i++) {
        char first = cube.sticker[corners[i][0]];
        char second = cube.sticker[corners[i][1]];

        int orientation;
        if (is_ud(first))
            orientation = 0;
        else if (is_ud(second))
            orientation = 1;
        else
            orientation = 2;

        code = code * 3 + orientation;
    }
    return code;
}

static int flip(Cube cube) {
    int code = 0;
    for (int i = 0; i < 11; i++) {
        char first = cube.sticker[edges[i][0]];
        char second = cube.sticker[edges[i][1]];

        bool flipped = is_ud(second) || first == 'R' || first == 'L';
        code = code * 2 + flipped;
    }
    return code;
}

static int slice_position(Cube cube) {
    int mask = 0;
    for (int i = 0; i < 12; i++) {
        char first = cube.sticker[edges[i][0]];
        char second = cube.sticker[edges[i][1]];
        if (!is_ud(first) && !is_ud(second))
            mask |= 1 << i;
    }
    return slice_id[mask];
}

static int permutation_number(const int pieces[], int count) {
    int number = 0;
    for (int i = 0; i < count; i++) {
        int smaller = 0;
        for (int j = i + 1; j < count; j++) {
            if (pieces[j] < pieces[i])
                smaller++;
        }
        number = number * (count - i) + smaller;
    }
    return number;
}

static int piece_id(Cube cube, const int position[]) {
    char first = cube.sticker[position[0]];
    char second = cube.sticker[position[1]];
    return 256 * first + second;
}

static int corner_order(Cube cube) {
    int ids[8];
    for (int i = 0; i < 8; i++)
        ids[i] = piece_id(cube, corners[i]);
    return permutation_number(ids, 8);
}

static int edge_order(Cube cube) {
    int ids[8];
    for (int i = 0; i < 8; i++)
        ids[i] = piece_id(cube, edges[i]);
    return permutation_number(ids, 8);
}

static int slice_order(Cube cube) {
    int ids[4];
    for (int i = 0; i < 4; i++)
        ids[i] = piece_id(cube, edges[i + 8]);
    return permutation_number(ids, 4);
}

enum { FIRST = 1, SECOND = 2 };
enum { TWIST, FLIP, SLICE_POSITION, CORNER_ORDER, EDGE_ORDER, SLICE_ORDER };

#define TWIST_COUNT 2187
#define FLIP_COUNT 2048
#define SLICE_POSITION_COUNT 495
#define ORDER_COUNT 40320
#define SLICE_ORDER_COUNT 24

static uint16_t twist_moves[TWIST_COUNT][MOVE_COUNT];
static uint16_t flip_moves[FLIP_COUNT][MOVE_COUNT];
static uint16_t slice_moves[SLICE_POSITION_COUNT][MOVE_COUNT];

static uint16_t corner_order_moves[ORDER_COUNT][MOVE_COUNT];
static uint16_t edge_order_moves[ORDER_COUNT][MOVE_COUNT];
static uint16_t slice_order_moves[SLICE_ORDER_COUNT][MOVE_COUNT];

static uint8_t twist_distance[TWIST_COUNT][SLICE_POSITION_COUNT];
static uint8_t flip_distance[FLIP_COUNT][SLICE_POSITION_COUNT];
static uint8_t corner_distance[ORDER_COUNT][SLICE_ORDER_COUNT];
static uint8_t edge_distance[ORDER_COUNT][SLICE_ORDER_COUNT];

static bool allowed(int phase, int move) {
    if (phase == FIRST)
        return true;

    char face = move_names[move][0];
    char suffix = move_names[move][1];
    return face == 'U' || face == 'D' || suffix == '2';
}

static int coordinate(Cube cube, int type) {
    switch (type) {
    case TWIST:          return twist(cube);
    case FLIP:           return flip(cube);
    case SLICE_POSITION: return slice_position(cube);
    case CORNER_ORDER:   return corner_order(cube);
    case EDGE_ORDER:     return edge_order(cube);
    case SLICE_ORDER:    return slice_order(cube);
    default:             abort();
    }
}

static void build_moves(int phase, int type, int count, uint16_t moves[][MOVE_COUNT]) {
    Cube *queue = malloc(count * sizeof(Cube));
    bool *seen = calloc(count, sizeof(bool));
    if (queue == NULL || seen == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    queue[0] = solved_cube;
    seen[0] = true;
    int head = 0;
    int tail = 1;

    while (head < tail) {
        Cube cube = queue[head];
        head++;
        int from = coordinate(cube, type);

        for (int move = 0; move < MOVE_COUNT; move++) {
            if (!allowed(phase, move))
                continue;

            Cube next = turn(cube, move);
            int to = coordinate(next, type);
            moves[from][move] = to;

            if (!seen[to]) {
                seen[to] = true;
                queue[tail] = next;
                tail++;
            }
        }
    }

    free(seen);
    free(queue);
}

typedef struct {
    int piece;
    int slice;
} Pair;

static void build_distances(int phase, int rows, int cols,
                            uint16_t piece_moves[][MOVE_COUNT],
                            uint16_t middle_moves[][MOVE_COUNT],
                            uint8_t distance[][cols]) {
    Pair *queue = malloc(rows * cols * sizeof(Pair));
    if (queue == NULL) {
        perror("malloc");
        exit(EXIT_FAILURE);
    }

    memset(distance, UINT8_MAX, rows * cols);
    distance[0][0] = 0;
    queue[0].piece = 0;
    queue[0].slice = 0;
    int head = 0;
    int tail = 1;

    while (head < tail) {
        int piece = queue[head].piece;
        int slice = queue[head].slice;
        head++;

        for (int move = 0; move < MOVE_COUNT; move++) {
            if (!allowed(phase, move))
                continue;

            int next_piece = piece_moves[piece][move];
            int next_slice = middle_moves[slice][move];
            if (distance[next_piece][next_slice] != UINT8_MAX)
                continue;

            distance[next_piece][next_slice] = distance[piece][slice] + 1;
            queue[tail].piece = next_piece;
            queue[tail].slice = next_slice;
            tail++;
        }
    }

    free(queue);
}

void init_solver(void) {
    int id = 0;
    for (int mask = EDGE_MASKS - 1; mask >= 0; mask--) {
        int selected = 0;
        for (int edge = 0; edge < 12; edge++) {
            if (mask & (1 << edge))
                selected++;
        }
        if (selected == 4) {
            slice_id[mask] = id;
            id++;
        }
    }

    build_moves(FIRST, TWIST, TWIST_COUNT, twist_moves);
    build_moves(FIRST, FLIP, FLIP_COUNT, flip_moves);
    build_moves(FIRST, SLICE_POSITION, SLICE_POSITION_COUNT, slice_moves);

    build_distances(FIRST, TWIST_COUNT, SLICE_POSITION_COUNT,
                    twist_moves, slice_moves, twist_distance);
    build_distances(FIRST, FLIP_COUNT, SLICE_POSITION_COUNT,
                    flip_moves, slice_moves, flip_distance);

    build_moves(SECOND, CORNER_ORDER, ORDER_COUNT, corner_order_moves);
    build_moves(SECOND, EDGE_ORDER, ORDER_COUNT, edge_order_moves);
    build_moves(SECOND, SLICE_ORDER, SLICE_ORDER_COUNT, slice_order_moves);

    build_distances(SECOND, ORDER_COUNT, SLICE_ORDER_COUNT,
                    corner_order_moves, slice_order_moves, corner_distance);
    build_distances(SECOND, ORDER_COUNT, SLICE_ORDER_COUNT,
                    edge_order_moves, slice_order_moves, edge_distance);
}

typedef struct {
    int corners;
    int edges;
    int slice;
} Position;

static Position after_move(int phase, Position current, int move) {
    Position next;
    if (phase == FIRST) {
        next.corners = twist_moves[current.corners][move];
        next.edges = flip_moves[current.edges][move];
        next.slice = slice_moves[current.slice][move];
    } else {
        next.corners = corner_order_moves[current.corners][move];
        next.edges = edge_order_moves[current.edges][move];
        next.slice = slice_order_moves[current.slice][move];
    }
    return next;
}

static int estimate_moves(int phase, Position pos) {
    int for_corners;
    int for_edges;

    if (phase == FIRST) {
        for_corners = twist_distance[pos.corners][pos.slice];
        for_edges = flip_distance[pos.edges][pos.slice];
    } else {
        for_corners = corner_distance[pos.corners][pos.slice];
        for_edges = edge_distance[pos.edges][pos.slice];
    }

    if (for_corners > for_edges)
        return for_corners;
    return for_edges;
}

static bool skip_face(char previous, char face) {
    if (previous == face)
        return true;
    if (previous == 'D' && face == 'U')
        return true;
    if (previous == 'L' && face == 'R')
        return true;
    if (previous == 'B' && face == 'F')
        return true;
    return false;
}

static bool search(int phase, Position pos, int path[], int depth, int limit) {
    if (depth == limit)
        return pos.corners == 0 && pos.edges == 0 && pos.slice == 0;

    int left = limit - depth;
    if (estimate_moves(phase, pos) > left)
        return false;

    char previous = 0;
    if (depth > 0)
        previous = move_names[path[depth - 1]][0];

    for (int move = 0; move < MOVE_COUNT; move++) {
        if (!allowed(phase, move))
            continue;

        char face = move_names[move][0];
        if (skip_face(previous, face))
            continue;

        path[depth] = move;
        Position next = after_move(phase, pos, move);
        if (search(phase, next, path, depth + 1, limit))
            return true;
    }
    return false;
}

static int solve_phase(int phase, Cube cube, int max_moves, int path[]) {
    Position start;
    if (phase == FIRST) {
        start.corners = twist(cube);
        start.edges = flip(cube);
        start.slice = slice_position(cube);
    } else {
        start.corners = corner_order(cube);
        start.edges = edge_order(cube);
        start.slice = slice_order(cube);
    }

    for (int limit = 0; limit <= max_moves; limit++) {
        if (search(phase, start, path, 0, limit))
            return limit;
    }
    return -1;
}

int solve(Cube cube, int moves[MAX_SOLUTION]) {
    int first_count = solve_phase(FIRST, cube, 12, moves);
    if (first_count < 0)
        return -1;

    for (int i = 0; i < first_count; i++)
        cube = turn(cube, moves[i]);

    int second_moves[18];
    int second_count = solve_phase(SECOND, cube, 18, second_moves);
    if (second_count < 0)
        return -1;

    int count = first_count;
    int start = 0;
    if (first_count > 0 && second_count > 0) {
        int last = moves[first_count - 1];
        int first = second_moves[0];
        if (move_names[last][0] == move_names[first][0]) {
            moves[first_count - 1] = inverse(last);
            start = 1;
        }
    }

    for (int i = start; i < second_count; i++) {
        moves[count] = second_moves[i];
        count++;
    }
    return count;
}
