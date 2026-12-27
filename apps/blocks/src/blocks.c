/* Blocks: a falling-blocks puzzle game. Left and right move, Up rotates, Down drops faster,
 * OK drops at once. Back pauses (OK resumes), a second Back leaves. Game over: OK starts again.
 * The best score is kept in the app's data folder. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "hng_app.h"

#define COLS 10
#define ROWS 20
#define CELL 14
#define BX 4              /* the board's left edge */
#define BY 20             /* and its top */
#define PANEL 152

/* 7 pieces x 4 rotations, a 4x4 box each: bit 15 is top left */
static const uint16_t SHAPES[7][4] = {
    { 0x0F00, 0x2222, 0x00F0, 0x4444 }, /* I */
    { 0x6600, 0x6600, 0x6600, 0x6600 }, /* O */
    { 0x4E00, 0x4640, 0x0E40, 0x4C40 }, /* T */
    { 0x6C00, 0x4620, 0x06C0, 0x8C40 }, /* S */
    { 0xC600, 0x2640, 0x0C60, 0x4C80 }, /* Z */
    { 0x8E00, 0x6440, 0x0E20, 0x44C0 }, /* J */
    { 0x2E00, 0x4460, 0x0E80, 0xC440 }, /* L */
};
static const uint16_t COLORS[7] = {
    HNG_RGB(90, 200, 230), HNG_RGB(240, 210, 80), HNG_RGB(180, 120, 230), HNG_RGB(100, 210, 120),
    HNG_RGB(240, 100, 100), HNG_RGB(90, 130, 240), HNG_RGB(245, 160, 70),
};

static uint8_t board[ROWS][COLS];           /* 0 empty, else piece + 1 */
static int piece, rot, px_, py_, next_piece;
static int bag[7], bag_left;
static int score, best, lines;
static bool dead, paused;
static uint64_t next_fall;
static unsigned rng = 12345;

static unsigned rnd(void) {
    rng = rng * 1103515245u + 12345u;
    return rng >> 16;
}

/* every 7 pieces hold each shape once */
static int draw_piece(void) {
    if (!bag_left) {
        for (int i = 0; i < 7; i++) bag[i] = i;
        bag_left = 7;
    }
    int i = (int)(rnd() % (unsigned)bag_left), p = bag[i];
    bag[i] = bag[--bag_left];
    return p;
}

static bool cell_of(int p, int r, int x, int y) { return SHAPES[p][r] & (0x8000 >> (y * 4 + x)); }

/* May the current piece be at x, y in rotation r? Above the board is free. */
static bool fits(int x, int y, int r) {
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            if (!cell_of(piece, r, i, j)) continue;
            int cx = x + i, cy = y + j;
            if (cx < 0 || cx >= COLS || cy >= ROWS || (cy >= 0 && board[cy][cx])) return false;
        }
    return true;
}

static int level(void) { return lines / 10 + 1; }

static uint64_t fall_ms(void) {
    int ms = 800 - (level() - 1) * 70;
    return (uint64_t)(ms < 80 ? 80 : ms);
}

static void load_best(const char *dir) {
    char p[160];
    snprintf(p, sizeof(p), "%s/best", dir ? dir : ".");
    FILE *f = fopen(p, "r");
    if (f) {
        if (fscanf(f, "%d", &best) != 1) best = 0;
        fclose(f);
    }
}

static void save_best(const char *dir) {
    if (score <= best) return;
    best = score;
    char p[160];
    snprintf(p, sizeof(p), "%s/best", dir ? dir : ".");
    FILE *f = fopen(p, "w");
    if (f) {
        fprintf(f, "%d\n", best);
        fclose(f);
    }
}

static void spawn(const char *dir) {
    piece = next_piece;
    next_piece = draw_piece();
    rot = 0;
    px_ = 3;
    py_ = 0;
    next_fall = hng_now_ms() + fall_ms();
    if (!fits(px_, py_, rot)) {
        dead = true;
        save_best(dir);
    }
}

static void reset(const char *dir) {
    memset(board, 0, sizeof(board));
    score = lines = bag_left = 0;
    dead = paused = false;
    next_piece = draw_piece();
    spawn(dir);
}

static void lock_piece(const char *dir) {
    static const int points[5] = { 0, 100, 300, 500, 800 };
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++)
            if (cell_of(piece, rot, i, j) && py_ + j >= 0) board[py_ + j][px_ + i] = (uint8_t)(piece + 1);
    int cleared = 0;
    for (int y = 0; y < ROWS; y++) {
        if (memchr(board[y], 0, COLS)) continue;
        memmove(board[1], board[0], (size_t)y * COLS);
        memset(board[0], 0, COLS);
        cleared++;
    }
    score += points[cleared] * level();
    lines += cleared;
    spawn(dir);
}

/* one row down, or lock where it is */
static void fall(const char *dir) {
    if (fits(px_, py_ + 1, rot)) py_++;
    else lock_piece(dir);
}

/* clockwise, stepping aside from a wall or the stack if needed */
static void rotate(void) {
    static const int kick[5] = { 0, -1, 1, -2, 2 };
    int r = (rot + 1) % 4;
    for (int i = 0; i < 5; i++)
        if (fits(px_ + kick[i], py_, r)) {
            px_ += kick[i];
            rot = r;
            return;
        }
}

/* 3x5 glyphs, one row of 3 bits each */
static const char GLYPHS[] = "0123456789ABCDEGILMNOPRSTUVX";
static const uint8_t FONT[][5] = {
    { 7, 5, 5, 5, 7 }, { 2, 6, 2, 2, 7 }, { 7, 1, 7, 4, 7 }, { 7, 1, 7, 1, 7 }, { 5, 5, 7, 1, 1 },
    { 7, 4, 7, 1, 7 }, { 7, 4, 7, 5, 7 }, { 7, 1, 1, 1, 1 }, { 7, 5, 7, 5, 7 }, { 7, 5, 7, 1, 7 },
    { 2, 5, 7, 5, 5 }, { 6, 5, 6, 5, 6 }, { 3, 4, 4, 4, 3 }, { 6, 5, 5, 5, 6 }, { 7, 4, 6, 4, 7 },
    { 3, 4, 5, 5, 3 }, { 7, 2, 2, 2, 7 }, { 4, 4, 4, 4, 7 }, { 5, 7, 7, 5, 5 }, { 6, 5, 5, 5, 5 },
    { 2, 5, 5, 5, 2 }, { 6, 5, 6, 4, 4 }, { 6, 5, 6, 5, 5 }, { 3, 4, 2, 1, 6 }, { 7, 2, 2, 2, 2 },
    { 5, 5, 5, 5, 7 }, { 5, 5, 5, 5, 2 }, { 5, 5, 2, 5, 5 },
};

static void draw_text(uint16_t *px, int x, int y, const char *s, int k, uint16_t c) {
    for (; *s; s++, x += 4 * k) {
        const char *g = strchr(GLYPHS, *s);
        if (!g) continue;
        for (int r = 0; r < 5; r++)
            for (int b = 0; b < 3; b++)
                if (FONT[g - GLYPHS][r] & (4 >> b)) hng_fill(px, x + b * k, y + r * k, k, k, c);
    }
}

static void draw_stat(uint16_t *px, int y, const char *label, int n) {
    char s[12];
    snprintf(s, sizeof(s), "%d", n);
    draw_text(px, PANEL, y, label, 2, HNG_RGB(120, 130, 150));
    draw_text(px, PANEL, y + 14, s, 3, HNG_RGB(230, 230, 230));
}

static void draw_cell(uint16_t *px, int x, int y, uint16_t c) { hng_fill(px, x + 1, y + 1, CELL - 2, CELL - 2, c); }

static void draw(uint16_t *px) {
    const uint16_t bg = HNG_RGB(16, 20, 28), well = HNG_RGB(32, 40, 56), edge = HNG_RGB(70, 80, 105),
                   text = HNG_RGB(230, 230, 230);
    hng_fill(px, 0, 0, HNG_SCREEN_W, HNG_SCREEN_H, bg);
    hng_fill(px, BX - 2, BY - 2, COLS * CELL + 4, ROWS * CELL + 4, edge);
    hng_fill(px, BX, BY, COLS * CELL, ROWS * CELL, well);
    for (int y = 0; y < ROWS; y++)
        for (int x = 0; x < COLS; x++)
            if (board[y][x]) draw_cell(px, BX + x * CELL, BY + y * CELL, COLORS[board[y][x] - 1]);
    int ghost = py_;
    while (!dead && fits(px_, ghost + 1, rot)) ghost++;
    for (int j = 0; j < 4; j++)
        for (int i = 0; i < 4; i++) {
            if (!dead && cell_of(piece, rot, i, j)) {
                int x = BX + (px_ + i) * CELL;
                draw_cell(px, x, BY + (ghost + j) * CELL, edge);
                draw_cell(px, x, BY + (py_ + j) * CELL, COLORS[piece]);
            }
            if (cell_of(next_piece, 0, i, j))
                draw_cell(px, PANEL + i * CELL, 36 + j * CELL, COLORS[next_piece]);
        }
    draw_text(px, PANEL, BY, "NEXT", 2, HNG_RGB(120, 130, 150));
    draw_stat(px, 90, "SCORE", score);
    draw_stat(px, 140, "BEST", best > score ? best : score);
    draw_stat(px, 190, "LINES", lines);
    draw_stat(px, 240, "LEVEL", level());
    if (dead || paused) {
        hng_fill(px, BX, 130, COLS * CELL, 60, bg);
        /* both centred on the board */
        if (dead) draw_text(px, BX + 17, 150, "GAME OVER", 3, text);
        else draw_text(px, BX + 22, 148, "PAUSED", 4, text);
    }
}

static bool is_ok(int code) { return code == 28 || code == 352; }
static bool is_back(int code) { return code == 158 || code == 174; }

/* false: leave the app */
static bool key(const hng_event_t *ev, const char *dir) {
    bool press = ev->action == HNG_KEY_PRESS;
    if (is_back(ev->code)) {
        if (!press) return true;
        if (paused || dead) return false;
        paused = true;
    } else if (dead || paused) {
        if (press && is_ok(ev->code)) {
            if (dead) reset(dir);
            else {
                paused = false;
                next_fall = hng_now_ms() + fall_ms();
            }
        }
    } else if (ev->code == 105) {
        if (fits(px_ - 1, py_, rot)) px_--;
    } else if (ev->code == 106) {
        if (fits(px_ + 1, py_, rot)) px_++;
    } else if (ev->code == 103) {
        if (press) rotate();
    } else if (ev->code == 108) {
        if (fits(px_, py_ + 1, rot)) {
            py_++;
            score++;
            next_fall = hng_now_ms() + fall_ms();
        } else if (press) {
            lock_piece(dir);
        }
    } else if (is_ok(ev->code) && press) {
        while (fits(px_, py_ + 1, rot)) {
            py_++;
            score += 2;
        }
        lock_piece(dir);
    }
    return true;
}

int main(int argc, char **argv) {
    if (hng_check(argc, argv)) return 0;
    hng_app_t app;
    if (hng_open(&app) != 0) return 1;
    rng ^= (unsigned)hng_now_ms();
    load_best(app.data_dir);
    reset(app.data_dir);
    bool dirty = true;
    for (;;) {
        uint64_t now = hng_now_ms();
        int wait = next_fall > now ? (int)(next_fall - now) : 0;
        if (dead || paused || wait > 40) wait = 40;
        hng_event_t ev;
        if (hng_poll(&app, &ev, wait) < 0 || ev.type == HNG_EV_STOP) break;
        if (ev.type == HNG_EV_PAUSE && !dead) paused = dirty = true;
        if (ev.type == HNG_EV_RESUME) dirty = true;
        if (ev.type == HNG_EV_KEY && ev.action != HNG_KEY_RELEASE) {
            if (!key(&ev, app.data_dir)) break;
            dirty = true;
        }
        if (!dead && !paused && hng_now_ms() >= next_fall) {
            next_fall = hng_now_ms() + fall_ms();
            fall(app.data_dir);
            dirty = true;
        }
        uint16_t *px = dirty ? hng_canvas(&app) : NULL;
        if (px) {
            draw(px);
            hng_present(&app);
            dirty = false;
        }
    }
    save_best(app.data_dir);
    hng_close(&app);
    return 0;
}
