/* doomgeneric on a Harmony-NG screen remote: the platform layer (DG_*) over the remote plugin
 * SDK (sdk/hng_app.h). The engine is doomgeneric (GPL-2.0, https://github.com/ozkl/doomgeneric),
 * built from the commit build.sh names. No sound.
 *
 * The game data is not part of the package: the app looks for an IWAD (doom.wad, doom1.wad,
 * doom2.wad, plutonia.wad, tnt.wad, freedoom1.wad, freedoom2.wad, any case) in its data folder,
 * /data/plugin-data/doom, and shows how to copy one there when there is none. Settings and saved
 * games go to that folder too.
 *
 * The 320x200 picture is drawn upright at 3/4 scale (240x150), or turned a quarter for a remote
 * held sideways at full size (Blue switches). Keys: the d-pad moves (turned with the picture), OK
 * fires and selects, Back opens the menu, Play uses (doors, switches), Rewind and Forward strafe,
 * Record runs, Stop or Yellow shows the map, Channel up/down changes weapon, the digits pick one,
 * Green answers yes and Red no.
 */
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>

#include "doomgeneric.h"
#include "doomkeys.h"
#include "hng_app.h"

extern int key_nextweapon, key_prevweapon;

static hng_app_t s_app;
static int s_turned;     /* 1: the picture turned a quarter, for a remote held sideways */
static int s_dirty = 1;  /* the canvas outside the picture needs clearing */

/* ---------------------------------------------------------------- keys */

#define KEYQ 64
static struct { unsigned char key; unsigned char down; } s_q[KEYQ];
static unsigned s_qhead, s_qtail;

static void push_key(unsigned char key, int down) {
    if (!key || s_qtail - s_qhead >= KEYQ) return;
    s_q[s_qtail % KEYQ].key = key;
    s_q[s_qtail % KEYQ].down = (unsigned char)(down != 0);
    s_qtail++;
}

/* The d-pad as Doom's arrows; turned with the picture (its top is on the screen's right). */
static unsigned char dpad(int code) {
    static const int codes[4] = { 103, 106, 108, 105 };      /* up right down left */
    static const unsigned char arrows[4] = { KEY_UPARROW, KEY_RIGHTARROW, KEY_DOWNARROW, KEY_LEFTARROW };
    for (int i = 0; i < 4; i++)
        if (codes[i] == code) return arrows[(i + (s_turned ? 3 : 0)) % 4];
    return 0;
}

/* One remote key (Linux code) as the Doom keys it stands for; returns how many it wrote. */
int hng_doom_keys(int code, int turned, unsigned char out[2]) {
    int saved = s_turned;
    s_turned = turned;
    int n = 0;
    unsigned char k = dpad(code);
    s_turned = saved;
    if (k) { out[n++] = k; return n; }
    switch (code) {
        case 28: case 352: out[n++] = KEY_FIRE; out[n++] = KEY_ENTER; break;   /* OK */
        case 158: case 174: out[n++] = KEY_ESCAPE; break;                     /* Back */
        case 207: case 119: case 164: out[n++] = KEY_USE; break;              /* Play, Pause */
        case 168: out[n++] = KEY_STRAFE_L; break;                             /* Rewind */
        case 159: out[n++] = KEY_STRAFE_R; break;                             /* Forward */
        case 167: out[n++] = KEY_RSHIFT; break;                               /* Record: run */
        case 128: case 400: out[n++] = KEY_TAB; break;                        /* Stop, Yellow: map */
        case 402: case 104: out[n++] = ']'; break;                            /* Channel up */
        case 403: case 109: out[n++] = '['; break;                            /* Channel down */
        case 399: out[n++] = 'y'; break;                                      /* Green */
        case 398: out[n++] = 'n'; break;                                      /* Red */
        default:
            if (code >= 2 && code <= 10) out[n++] = (unsigned char)('1' + code - 2);   /* 1..9 */
            else if (code == 11) out[n++] = '0';
            else if (code >= 513 && code <= 521) out[n++] = (unsigned char)('1' + code - 513);
            else if (code == 512) out[n++] = '0';
            break;
    }
    return n;
}

static void handle(const hng_event_t *ev) {
    switch (ev->type) {
        case HNG_EV_STOP:
            hng_close(&s_app);
            exit(0);
        case HNG_EV_RESUME:
            s_dirty = 1;
            break;
        case HNG_EV_KEY: {
            if (ev->action == HNG_KEY_REPEAT) break;        /* Doom keeps a held key down itself */
            int down = ev->action == HNG_KEY_PRESS;
            if (ev->code == 401) {                          /* Blue: turn the picture */
                if (down) { s_turned = !s_turned; s_dirty = 1; }
                break;
            }
            unsigned char k[2];
            int n = hng_doom_keys(ev->code, s_turned, k);
            for (int i = 0; i < n; i++) push_key(k[i], down);
            break;
        }
        default:
            break;
    }
}

/* Takes what remote_ui sent, waiting up to ms; keeps the heartbeat going. */
static void pump(int ms) {
    uint64_t until = hng_now_ms() + (uint64_t)(ms > 0 ? ms : 0);
    for (;;) {
        hng_event_t ev;
        uint64_t now = hng_now_ms();
        int left = now < until ? (int)(until - now) : 0;
        int r = hng_poll(&s_app, &ev, left);
        if (r < 0) exit(0);                                 /* remote_ui is gone */
        if (r > 0) handle(&ev);
        if (r == 0 && hng_now_ms() >= until) return;
        if (r > 0 && left == 0) continue;                   /* drain what is waiting */
    }
}

/* ---------------------------------------------------------------- drawing */

static inline uint16_t rgb565(uint32_t p) {
    return (uint16_t)(((p >> 8) & 0xF800) | ((p >> 5) & 0x07E0) | ((p >> 3) & 0x001F));
}

/* The 320x200 frame (0x00RRGGBB) into a 240x320 canvas, upright at 3/4 or turned at full size. */
void hng_doom_blit(const uint32_t *src, uint16_t *dst, int turned) {
    if (!turned) {
        /* the first and last rows and columns of the frame land on the picture's edges */
        static uint16_t col[240];
        static uint8_t row_of[150];
        if (!col[239]) {
            for (int x = 0; x < 240; x++) col[x] = (uint16_t)(x * (DOOMGENERIC_RESX - 1) / 239);
            for (int y = 0; y < 150; y++) row_of[y] = (uint8_t)(y * (DOOMGENERIC_RESY - 1) / 149);
        }
        const int top = (HNG_SCREEN_H - 150) / 2;
        for (int y = 0; y < 150; y++) {
            const uint32_t *row = src + row_of[y] * DOOMGENERIC_RESX;
            uint16_t *out = dst + (top + y) * HNG_SCREEN_W;
            for (int x = 0; x < 240; x++) out[x] = rgb565(row[col[x]]);
        }
    } else {
        /* the picture's top on the screen's right: screen (x, y) shows frame (y, 199 - (x - left)) */
        const int left = (HNG_SCREEN_W - DOOMGENERIC_RESY) / 2;
        for (int y = 0; y < HNG_SCREEN_H; y++) {
            uint16_t *out = dst + y * HNG_SCREEN_W + left;
            for (int x = 0; x < DOOMGENERIC_RESY; x++)
                out[x] = rgb565(src[(DOOMGENERIC_RESY - 1 - x) * DOOMGENERIC_RESX + y]);
        }
    }
}

static void clear_band(uint16_t *px) {
    if (!s_turned) {
        const int top = (HNG_SCREEN_H - 150) / 2;
        hng_fill(px, 0, 0, HNG_SCREEN_W, top, 0);
        hng_fill(px, 0, top + 150, HNG_SCREEN_W, HNG_SCREEN_H - top - 150, 0);
    } else {
        const int left = (HNG_SCREEN_W - DOOMGENERIC_RESY) / 2;
        hng_fill(px, 0, 0, left, HNG_SCREEN_H, 0);
        hng_fill(px, left + DOOMGENERIC_RESY, 0, HNG_SCREEN_W - left - DOOMGENERIC_RESY, HNG_SCREEN_H, 0);
    }
}

#ifndef HNG_DOOM_NO_MAIN
/* ---------------------------------------------------------------- text (the "no WAD" screen) */

/* 5x7 capitals, digits and a few marks: one byte per row, the low 5 bits */
static const struct { char c; unsigned char rows[7]; } k_font[] = {
    { 'A', { 14, 17, 17, 31, 17, 17, 17 } }, { 'B', { 30, 17, 17, 30, 17, 17, 30 } },
    { 'C', { 14, 17, 16, 16, 16, 17, 14 } }, { 'D', { 30, 17, 17, 17, 17, 17, 30 } },
    { 'E', { 31, 16, 16, 30, 16, 16, 31 } }, { 'F', { 31, 16, 16, 30, 16, 16, 16 } },
    { 'G', { 14, 17, 16, 23, 17, 17, 15 } }, { 'H', { 17, 17, 17, 31, 17, 17, 17 } },
    { 'I', { 14, 4, 4, 4, 4, 4, 14 } },      { 'J', { 7, 2, 2, 2, 2, 18, 12 } },
    { 'K', { 17, 18, 20, 24, 20, 18, 17 } }, { 'L', { 16, 16, 16, 16, 16, 16, 31 } },
    { 'M', { 17, 27, 21, 21, 17, 17, 17 } }, { 'N', { 17, 17, 25, 21, 19, 17, 17 } },
    { 'O', { 14, 17, 17, 17, 17, 17, 14 } }, { 'P', { 30, 17, 17, 30, 16, 16, 16 } },
    { 'Q', { 14, 17, 17, 17, 21, 18, 13 } }, { 'R', { 30, 17, 17, 30, 20, 18, 17 } },
    { 'S', { 15, 16, 16, 14, 1, 1, 30 } },   { 'T', { 31, 4, 4, 4, 4, 4, 4 } },
    { 'U', { 17, 17, 17, 17, 17, 17, 14 } }, { 'V', { 17, 17, 17, 17, 17, 10, 4 } },
    { 'W', { 17, 17, 17, 21, 21, 21, 10 } }, { 'X', { 17, 17, 10, 4, 10, 17, 17 } },
    { 'Y', { 17, 17, 10, 4, 4, 4, 4 } },     { 'Z', { 31, 1, 2, 4, 8, 16, 31 } },
    { '0', { 14, 17, 19, 21, 25, 17, 14 } }, { '1', { 4, 12, 4, 4, 4, 4, 14 } },
    { '2', { 14, 17, 1, 2, 4, 8, 31 } },     { '3', { 31, 2, 4, 2, 1, 17, 14 } },
    { '4', { 2, 6, 10, 18, 31, 2, 2 } },     { '5', { 31, 16, 30, 1, 1, 17, 14 } },
    { '6', { 6, 8, 16, 30, 17, 17, 14 } },   { '7', { 31, 1, 2, 4, 8, 8, 8 } },
    { '8', { 14, 17, 17, 14, 17, 17, 14 } }, { '9', { 14, 17, 17, 15, 1, 2, 12 } },
    { '.', { 0, 0, 0, 0, 0, 12, 12 } },      { ':', { 0, 12, 12, 0, 12, 12, 0 } },
    { '/', { 1, 1, 2, 4, 8, 16, 16 } },      { '-', { 0, 0, 0, 31, 0, 0, 0 } },
    { '_', { 0, 0, 0, 0, 0, 0, 31 } },       { ',', { 0, 0, 0, 0, 12, 4, 8 } },
};

static void draw_text(uint16_t *px, int x, int y, const char *s, uint16_t colour) {
    for (; *s; s++, x += 7) {
        char c = (char)toupper((unsigned char)*s);
        for (size_t g = 0; g < sizeof(k_font) / sizeof(k_font[0]); g++) {
            if (k_font[g].c != c) continue;
            for (int r = 0; r < 7; r++)
                for (int b = 0; b < 5; b++)
                    if (k_font[g].rows[r] & (16 >> b)) px[(y + r) * HNG_SCREEN_W + x + b] = colour;
            break;
        }
    }
}

/* Shows how to bring a WAD until the user leaves (Back, or the app is stopped). */
static void no_wad_screen(void) {
    static const char *const lines[] = {
        "NO GAME DATA", "", "COPY A DOOM IWAD:", "DOOM.WAD, DOOM1.WAD,", "DOOM2.WAD OR FREEDOOM1.WAD",
        "TO /DATA/PLUGIN-DATA/DOOM", "", "OVER USB:", "TOOLS/REMOTE_PLUGIN.PY", "PUT DOOM DOOM.WAD", "",
        "BACK: LEAVE",
    };
    int drawn = 0;
    for (;;) {
        hng_event_t ev;
        int r = hng_poll(&s_app, &ev, 200);
        if (r < 0 || ev.type == HNG_EV_STOP) return;
        if (ev.type == HNG_EV_KEY && ev.action == HNG_KEY_PRESS && (ev.code == 158 || ev.code == 174)) return;
        if (ev.type == HNG_EV_RESUME) drawn = 0;
        uint16_t *px = drawn ? NULL : hng_canvas(&s_app);
        if (px) {
            hng_fill(px, 0, 0, HNG_SCREEN_W, HNG_SCREEN_H, 0);
            for (size_t i = 0; i < sizeof(lines) / sizeof(lines[0]); i++)
                draw_text(px, 8, 40 + (int)i * 14, lines[i], i == 0 ? HNG_RGB(255, 80, 60) : HNG_RGB(230, 230, 230));
            hng_present(&s_app);
            drawn = 1;
        }
    }
}

#endif

/* ---------------------------------------------------------------- the IWAD */

/* The first IWAD in dir, by the names above in that order; NULL for none. */
char *hng_doom_find_iwad(const char *dir) {
    static const char *const names[] = { "doom2.wad", "doom.wad", "plutonia.wad", "tnt.wad", "doom1.wad",
                                         "freedoom2.wad", "freedoom1.wad", NULL };
    DIR *d = opendir(dir);
    if (!d) return NULL;
    char found[sizeof(names) / sizeof(names[0])][256];
    memset(found, 0, sizeof(found));
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        for (int i = 0; names[i]; i++) {
            if (strcasecmp(e->d_name, names[i]) != 0 || strlen(e->d_name) >= sizeof(found[i])) continue;
            snprintf(found[i], sizeof(found[i]), "%s", e->d_name);
        }
    }
    closedir(d);
    for (int i = 0; names[i]; i++) {
        if (!found[i][0]) continue;
        char *path = malloc(strlen(dir) + strlen(found[i]) + 2);
        if (!path) return NULL;
        sprintf(path, "%s/%s", dir, found[i]);
        struct stat st;
        if (stat(path, &st) == 0 && S_ISREG(st.st_mode) && st.st_size > 12) return path;
        free(path);
    }
    return NULL;
}

/* ---------------------------------------------------------------- doomgeneric */

void DG_Init(void) {
    key_nextweapon = ']';
    key_prevweapon = '[';
}

void DG_DrawFrame(void) {
    pump(0);
    uint16_t *px = hng_canvas(&s_app);
    if (!px) return;    /* remote_ui still copies both buffers: drop this frame */
    if (s_dirty) {
        /* both buffers get the band cleared once */
        static int cleared;
        clear_band(px);
        if (++cleared >= HNG_CANVAS_BUFFERS) { s_dirty = 0; cleared = 0; }
    }
    hng_doom_blit(DG_ScreenBuffer, px, s_turned);
    hng_present(&s_app);
}

void DG_SleepMs(uint32_t ms) { pump((int)ms); }

uint32_t DG_GetTicksMs(void) { return (uint32_t)hng_now_ms(); }

int DG_GetKey(int *pressed, unsigned char *key) {
    if (s_qhead == s_qtail) return 0;
    *key = s_q[s_qhead % KEYQ].key;
    *pressed = s_q[s_qhead % KEYQ].down;
    s_qhead++;
    return 1;
}

void DG_SetWindowTitle(const char *title) { (void)title; }

#ifndef HNG_DOOM_NO_MAIN
int main(int argc, char **argv) {
    if (hng_check(argc, argv)) return 0;
    if (hng_open(&s_app) != 0) return 1;
    const char *dir = s_app.data_dir && s_app.data_dir[0] ? s_app.data_dir : ".";
    char *iwad = hng_doom_find_iwad(dir);
    if (!iwad) {
        no_wad_screen();
        hng_close(&s_app);
        return 0;
    }
    if (chdir(dir) != 0) { /* settings and saves then land where it started */ }
    char *args[] = { argv[0], "-iwad", iwad, "-nosound", "-nomusic", NULL };
    doomgeneric_Create(5, args);
    for (;;) doomgeneric_Tick();
}
#endif
