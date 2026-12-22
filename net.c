#include "cube.h"

static const char *rgb(char sticker) {
    switch (sticker) {
    case 'U': return "248;250;252";
    case 'R': return "239;51;64";
    case 'F': return "0;184;107";
    case 'D': return "255;212;53";
    case 'L': return "255;126;24";
    case 'B': return "41;121;255";
    default:  return "0;0;0";
    }
}

static void print_row(FILE *out, const char face[], int row, bool color) {
    for (int col = 0; col < 3; col++) {
        char sticker = face[row * 3 + col];
        if (col > 0)
            fputc(' ', out);

        if (color)
            fprintf(out, "\033[48;2;%sm  \033[0m", rgb(sticker));
        else
            fputc(sticker, out);
    }
}

static void print_face(FILE *out, const char face[], bool color) {
    for (int row = 0; row < 3; row++) {
        if (color)
            fputs("          ", out);
        else
            fputs("       ", out);

        print_row(out, face, row, color);
        fputc('\n', out);
    }
}

void print_net(FILE *out, Cube cube, bool color) {
    print_face(out, cube.sticker + U, color);
    fputc('\n', out);

    for (int row = 0; row < 3; row++) {
        print_row(out, cube.sticker + L, row, color);
        fputs("  ", out);
        print_row(out, cube.sticker + F, row, color);
        fputs("  ", out);
        print_row(out, cube.sticker + R, row, color);
        fputs("  ", out);
        print_row(out, cube.sticker + B, row, color);
        fputc('\n', out);
    }

    fputc('\n', out);
    print_face(out, cube.sticker + D, color);
}
