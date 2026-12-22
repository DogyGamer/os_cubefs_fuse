#define _XOPEN_SOURCE 700
#define FUSE_USE_VERSION 31

#include "cube.h"

#include <errno.h>
#include <fuse.h>
#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define MAX_DEPTH 256
#define LINK_LIMIT 40

static time_t mounted_at;

static const char *files[] = {
    "net.ansi",
    "net.txt",
    "state.txt",
    "history.txt",
    "scramble.txt",
    "solution.path",
    "undo.path",
    "solved",
    NULL
};

typedef struct {
    int scramble[SCRAMBLE_LEN];
    int scramble_count;
    int history[MAX_DEPTH];
    int depth;
    const char *filename;
} CubePath;

static int find_move(const char *name) {
    for (int i = 0; i < MOVE_COUNT; i++) {
        if (strcmp(name, move_names[i]) == 0)
            return i;
    }
    return -1;
}

static int read_seed(const char *digits, CubePath *path) {
    if (digits[0] < '0' || digits[0] > '9')
        return -ENOENT;

    char *end;
    errno = 0;
    unsigned long seed = strtoul(digits, &end, 10);
    if (errno != 0 || *end != '\0' || seed > UINT32_MAX)
        return -ENOENT;

    scramble(seed, path->scramble);
    path->scramble_count = SCRAMBLE_LEN;
    return 0;
}

static int parse_path(const char *path, CubePath *result) {
    char copy[PATH_MAX];
    if (strlen(path) >= sizeof(copy))
        return -ENAMETOOLONG;
    strcpy(copy, path);

    result->scramble_count = 0;
    result->depth = 0;
    result->filename = NULL;

    char *rest;
    char *part = strtok_r(copy, "/", &rest);

    if (part != NULL && strncmp(part, "s-", 2) == 0) {
        int error = read_seed(part + 2, result);
        if (error != 0)
            return error;
        part = strtok_r(NULL, "/", &rest);
    }

    while (part != NULL && part[0] == '.') {
        int move = find_move(part + 1);
        if (move == -1)
            return -ENOENT;
        if (result->depth == MAX_DEPTH)
            return -ENAMETOOLONG;

        result->history[result->depth] = move;
        result->depth++;
        part = strtok_r(NULL, "/", &rest);
    }

    if (part == NULL)
        return S_IFDIR;

    if (strtok_r(NULL, "/", &rest) != NULL)
        return -ENOENT;

    if (result->depth < MAX_DEPTH && find_move(part) != -1)
        return S_IFLNK;

    for (int i = 0; files[i] != NULL; i++) {
        if (strcmp(part, files[i]) == 0) {
            result->filename = files[i];
            return S_IFREG;
        }
    }
    return -ENOENT;
}

static Cube cube_from_path(const CubePath *path) {
    Cube cube = solved_cube;

    for (int i = 0; i < path->scramble_count; i++)
        cube = turn(cube, path->scramble[i]);

    for (int i = 0; i < path->depth; i++)
        cube = turn(cube, path->history[i]);

    return cube;
}

static void print_moves(FILE *out, const int moves[], int count) {
    for (int i = 0; i < count; i++) {
        if (i > 0)
            fputc(' ', out);
        fputs(move_names[moves[i]], out);
    }
    fputc('\n', out);
}

static void print_path(FILE *out, const int moves[], int count, int depth) {
    if (count == 0)
        fputc('.', out);

    for (int i = 0; i < count; i++) {
        if (i > 0)
            fputc('/', out);
        if (depth + i >= LINK_LIMIT)
            fputc('.', out);
        fputs(move_names[moves[i]], out);
    }
    fputc('\n', out);
}

static void print_undo(FILE *out, const CubePath *path) {
    int depth = path->depth;
    int moves_to_undo = depth + path->scramble_count;
    while (depth + moves_to_undo > MAX_DEPTH) {
        fputs("../", out);
        depth--;
        moves_to_undo--;
    }

    int undo[MAX_DEPTH];
    int count = 0;
    for (int i = depth - 1; i >= 0; i--) {
        undo[count] = inverse(path->history[i]);
        count++;
    }

    for (int i = path->scramble_count - 1; i >= 0; i--) {
        undo[count] = inverse(path->scramble[i]);
        count++;
    }

    print_path(out, undo, count, depth);
}

static int print_solution(FILE *out, const CubePath *path, Cube cube) {
    int depth = path->depth;
    while (depth + MAX_SOLUTION > MAX_DEPTH && !is_solved(cube)) {
        fputs("../", out);
        depth--;
        int last_move = path->history[depth];
        cube = turn(cube, inverse(last_move));
    }

    int solution[MAX_SOLUTION];
    int count = solve(cube, solution);
    if (count < 0)
        return -EIO;

    print_path(out, solution, count, depth);
    return 0;
}

static int write_contents(FILE *out, const CubePath *path) {
    const char *name = path->filename;

    if (strcmp(name, "history.txt") == 0) {
        print_moves(out, path->history, path->depth);
        return 0;
    }
    if (strcmp(name, "scramble.txt") == 0) {
        print_moves(out, path->scramble, path->scramble_count);
        return 0;
    }
    if (strcmp(name, "undo.path") == 0) {
        print_undo(out, path);
        return 0;
    }

    Cube cube = cube_from_path(path);

    if (strcmp(name, "net.ansi") == 0) {
        print_net(out, cube, true);
    } else if (strcmp(name, "net.txt") == 0) {
        print_net(out, cube, false);
    } else if (strcmp(name, "state.txt") == 0) {
        fwrite(cube.sticker, 1, 54, out);
        fputc('\n', out);
    } else if (strcmp(name, "solved") == 0) {
        fprintf(out, "%d\n", is_solved(cube));
    } else if (strcmp(name, "solution.path") == 0) {
        return print_solution(out, path, cube);
    } else {
        return -ENOENT;
    }
    return 0;
}

static int make_file(const CubePath *path, char **data) {
    size_t size;
    FILE *out = open_memstream(data, &size);
    if (out == NULL)
        return -errno;

    int error = write_contents(out, path);
    if (fclose(out) != 0)
        error = -EIO;

    if (error != 0) {
        free(*data);
        return error;
    }
    return (int)size;
}

static int cube_getattr(const char *path, struct stat *st, struct fuse_file_info *fi) {
    CubePath parsed;
    int type = parse_path(path, &parsed);
    if (type < 0)
        return type;

    memset(st, 0, sizeof(*st));
    st->st_uid = getuid();
    st->st_gid = getgid();
    st->st_atime = mounted_at;
    st->st_mtime = mounted_at;
    st->st_ctime = mounted_at;
    st->st_nlink = 1;

    if (type == S_IFDIR) {
        st->st_mode = S_IFDIR | 0555;
        st->st_nlink = 2;
    } else if (type == S_IFLNK) {
        const char *move = strrchr(path, '/') + 1;
        st->st_mode = S_IFLNK | 0777;
        st->st_size = strlen(move) + 1;
    } else {
        char *data = NULL;
        int size = make_file(&parsed, &data);
        if (size < 0)
            return size;

        st->st_mode = S_IFREG | 0444;
        st->st_size = size;
        free(data);
    }
    return 0;
}

static int cube_readlink(const char *path, char *buf, size_t size) {
    const char *move = strrchr(path, '/') + 1;
    snprintf(buf, size, ".%s", move);
    return 0;
}

static int cube_readdir(const char *path, void *buf, fuse_fill_dir_t fill, off_t offset,
                        struct fuse_file_info *fi, enum fuse_readdir_flags flags) {
    CubePath parsed;
    int type = parse_path(path, &parsed);
    if (type < 0)
        return type;
    if (type != S_IFDIR)
        return -ENOTDIR;

    fill(buf, ".", NULL, 0, 0);
    fill(buf, "..", NULL, 0, 0);

    struct stat st = {0};
    st.st_mode = S_IFREG;
    for (int i = 0; files[i] != NULL; i++) {
        if (fill(buf, files[i], &st, 0, 0) != 0)
            return 0;
    }

    if (parsed.depth == MAX_DEPTH)
        return 0;

    st.st_mode = S_IFLNK;
    for (int i = 0; i < MOVE_COUNT; i++) {
        if (fill(buf, move_names[i], &st, 0, 0) != 0)
            return 0;
    }
    return 0;
}

static int cube_open(const char *path, struct fuse_file_info *fi) {
    if ((fi->flags & O_ACCMODE) != O_RDONLY)
        return -EROFS;

    CubePath parsed;
    int type = parse_path(path, &parsed);
    if (type < 0)
        return type;
    if (type != S_IFREG)
        return -EISDIR;

    char *data = NULL;
    int size = make_file(&parsed, &data);
    if (size < 0)
        return size;

    fi->fh = (uintptr_t)data;
    return 0;
}

static int cube_read(const char *path, char *buf, size_t size, off_t offset,
                     struct fuse_file_info *fi) {
    if (offset < 0)
        return -EINVAL;

    const char *data = (const char *)(uintptr_t)fi->fh;
    size_t length = strlen(data);
    if ((size_t)offset >= length)
        return 0;

    size_t remaining = length - offset;
    if (size > remaining)
        size = remaining;

    memcpy(buf, data + offset, size);
    return (int)size;
}

static int cube_release(const char *path, struct fuse_file_info *fi) {
    char *data = (char *)(uintptr_t)fi->fh;
    free(data);
    return 0;
}

static const struct fuse_operations ops = {
    .getattr = cube_getattr,
    .readlink = cube_readlink,
    .readdir = cube_readdir,
    .open = cube_open,
    .read = cube_read,
    .release = cube_release
};

int main(int argc, char **argv) {
    init_solver();
    mounted_at = time(NULL);

    char *args[argc + 4];
    for (int i = 0; i < argc; i++)
        args[i] = argv[i];

    if (argc == 1) {
        args[argc++] = "-f";
        args[argc++] = "/mnt/cube";
    }
    args[argc++] = "-oro,default_permissions,auto_unmount";
    args[argc] = NULL;

    return fuse_main(argc, args, &ops, NULL);
}
