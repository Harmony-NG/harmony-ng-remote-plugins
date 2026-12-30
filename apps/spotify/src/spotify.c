/* Player for Spotify, for a Harmony-NG screen remote: what plays, with its cover; the speakers; the account's lists; what is up next.
 *
 * The remote has no network. The Hub's plugin "spotify" asks Spotify, and this app asks the plugin
 * through the gateway's plugin.call (the questions are in the plugin's app.h). One question is on its
 * way at a time: first what the user did, then the rows on the screen, then what plays, the cover last.
 * The radio is slow and everything on it waits for an answer that is on its way: long ones come in short
 * parts, with a pause after a part of the cover, and a lost part is asked for again only a few times.
 *
 * Volume and the transport keys are not taken: they go to the Hub as in any activity. Nothing here
 * starts music except Play Now and Shuffle, and such a question is never sent twice. */
#include "hng_app.h"
#include "assets.h"
#include "jpeg.h"
#include "jpeg_head.h"

#define W HNG_SCREEN_W
#define H HNG_SCREEN_H
#define FRAME_MS 700
#define ANSWER_MS 6500 /* the Hub gives the plugin 5 s */
#define NOW_MS 2000 /* what plays is asked for this often on its page, */
#define NOW_SLOW_MS 6000 /* and on the others */
#define NOW_COVER_MS 4000 /* while a cover comes */
#define PLAYERS_MS 3000
#define PAGE_MS 250 /* the Hub takes 4 questions a second from an app */
#define RETRY_MS 5000
#define ASKING_MS 500 /* Spotify was asked and has not answered yet */
#define BUSY_AGAIN_MS 2000 /* the Hub could not look this app up: it is asked again this soon, */
#define BUSY_FIRST_MS 4000 /* and only a refusal that stays this long is believed: at the start, */
#define BUSY_MS 30000 /* and once something has worked */
#define TOAST_MS 2600
#define SWIPE 24 /* px */
#define ROWS 5
#define ROW_H 46
#define PART_GAP_MS 400 /* the radio is free this long after a part of the cover */
#define PART_AGAIN_MS 2000
#define PART_TRIES 4
#define PAGE_N 6 /* rows of one question */
#define KEEP 256 /* rows of the open list that are kept */
#define DEEP 16
#define PLAYERS 32
#define TEXT 73
#define COVER 92
#define COVER_MAX 24576

typedef struct { char id[40], name[TEXT], title[44]; int state; } player_t;
#define IMG_KEY 32

typedef struct { int idx; char key[80], title[TEXT], sub[TEXT], kind; } row_t;

enum { STOPPED, PAUSED, PLAYING };
enum { T_PLAY, T_PLAYERS, T_BROWSE, TABS };

static struct {
    bool ok;
    long seq, len, at, clock;
    int keys, state, shuffle, repeat;
    uint64_t when;
    char id[40], player[TEXT], title[TEXT], artist[TEXT], album[TEXT], img[IMG_KEY], want[TEXT], on[TEXT]; /* want: the speaker's name while Spotify does not list it; on: the one that has the music instead */
} s_now = { .seq = -1 };

static player_t s_player[PLAYERS], s_pnew[PLAYERS]; /* s_pnew: the list that comes, in parts */
static int s_pn;
static long s_pnseq = -1;
static int s_players, s_psel, s_ptop;
static long s_pseq = -1;
static player_t s_one;          /* the player that is open */
static bool s_one_open;

static int s_tab, s_tile = -1;  /* s_tile: the tile with the D-pad's frame, -1 none */
static int s_root_sel, s_root_top;
static bool s_queue_open;      /* the queue, over the Playing page: it is in s_list then */
static struct {
    int depth;                  /* 0: the menu of lists */
    const char *h;
    char title[TEXT];
    int count, act, sel, top;
    int from[DEEP];             /* the row that was picked on each level above */
} s_list;
static row_t s_row[KEEP];

static char s_note[2][160] = { "Asking the Hub", "" }; /* instead of the pages while s_now is not known */
static char s_toast[TEXT + 32];
static uint64_t s_toast_until;

static uint8_t s_jpg[COVER_MAX];
static int s_jpg_n, s_jpg_size;  /* bytes so far, and in all (0 not known) */
static int s_jpg_w, s_jpg_h, s_jpg_lost; /* s_jpg_lost: how often in a row a part did not come */
static uint64_t s_part_due;
static char s_jpg_key[IMG_KEY];       /* the cover that comes or is there */
static bool s_cover_ok, s_cover_bad;
static uint8_t s_cover[COVER * COVER * 4];

/* ---- drawing ---- */

typedef struct { uint8_t r, g, b; } rgb_t;
static const rgb_t WHITE = { 255, 255, 255 }, LILAC = { 217, 213, 245 }, SOFT = { 201, 195, 238 }, VIOLET = { 195, 174, 255 }, GREEN = { 111, 220, 154 },
                   GOLD = { 245, 200, 75 }, BLACK = { 0, 0, 0 }, NIGHT = { 23, 20, 63 };

static uint8_t blend(int d, int c, int a) { return (uint8_t)(d + ((c - d) * a + (c >= d ? 127 : -127)) / 255); }

static void dot(rgb_t *px, int x, int y, rgb_t c, int a) {
    if (x < 0 || x >= W || y < 0 || y >= H || a <= 0) return;
    rgb_t *p = &px[y * W + x];
    *p = (rgb_t){ blend(p->r, c.r, a), blend(p->g, c.g, a), blend(p->b, c.b, a) };
}

/* One letter of UTF-8 text (up to U+FFFF) */
static int utf8(const char **s) {
    const uint8_t *p = (const uint8_t *)*s;
    if ((p[0] & 0xE0) == 0xC0 && (p[1] & 0xC0) == 0x80) {
        *s += 2;
        return (p[0] & 31) << 6 | (p[1] & 63);
    }
    if ((p[0] & 0xF0) == 0xE0 && (p[1] & 0xC0) == 0x80 && (p[2] & 0xC0) == 0x80) {
        *s += 3;
        return (p[0] & 15) << 12 | (p[1] & 63) << 6 | (p[2] & 63);
    }
    (*s)++;
    while ((**(const uint8_t **)s & 0xC0) == 0x80) (*s)++;
    return p[0] < 0x80 ? p[0] : 0xFFFF;
}

/* The letters are in the order of their codes. One the app does not have is a question mark */
static const ra_glyph_t *glyph(const ra_font_t *f, int code) {
    int lo = 0, hi = f->n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2;
        if (f->g[mid].code == code) return &f->g[mid];
        if (f->g[mid].code < code) lo = mid + 1;
        else hi = mid - 1;
    }
    return code == '?' ? NULL : glyph(f, '?');
}

/* The width of the first n bytes */
static int text_wn(const ra_font_t *f, const char *s, size_t n) {
    int w = 0;
    for (const char *end = s + n; s < end && *s;) {
        const ra_glyph_t *g = glyph(f, utf8(&s));
        if (g) w += g->adv;
    }
    return (w + 8) / 16;
}

static int text_w(const ra_font_t *f, const char *s) { return text_wn(f, s, strlen(s)); }

static int text(rgb_t *px, const ra_font_t *f, int x, int base, const char *s, rgb_t c, int alpha) {
    int at = x * 16;
    while (*s) {
        const ra_glyph_t *g = glyph(f, utf8(&s));
        if (!g) continue;
        int gx = (at + 8) / 16 + g->x, gy = base + g->y;
        for (int j = 0; j < g->h; j++)
            for (int i = 0; i < g->w; i++) {
                uint32_t k = g->at + (uint32_t)(j * g->w + i);
                int a = (GLYPH_A[k / 2] >> (k & 1 ? 0 : 4) & 15) * 17;
                dot(px, gx + i, gy + j, c, a * alpha / 255);
            }
        at += g->adv;
    }
    return (at + 8) / 16;
}

static void text_c(rgb_t *px, const ra_font_t *f, int cx, int base, const char *s, rgb_t c, int alpha) {
    text(px, f, cx - text_w(f, s) / 2, base, s, c, alpha);
}

/* As much of s as fits in room px: up to a space when whole is set (at least one letter goes in) */
static size_t fits(const ra_font_t *f, const char *s, int room, bool whole) {
    size_t n = 0, word = 0;
    for (const char *p = s; *p;) {
        const char *was = p;
        utf8(&p);
        if (text_wn(f, s, (size_t)(p - s)) > room) return whole && word ? word : n ? n : (size_t)(p - s);
        if (*was == ' ') word = (size_t)(was - s);
        n = (size_t)(p - s);
    }
    return n;
}

/* A text in at most lines lines of room px, the last one cut with three dots; the number of lines */
static int wrap(const ra_font_t *f, const char *s, int room, int lines, char out[][TEXT + 32]) {
    int n = 0;
    while (*s && n < lines) {
        size_t k = fits(f, s, room, true);
        if (n == lines - 1 && s[k]) {
            k = fits(f, s, room - text_w(f, "\xE2\x80\xA6"), false);
            while (k && s[k - 1] == ' ') k--;
            snprintf(out[n++], TEXT + 32, "%.*s\xE2\x80\xA6", (int)k, s);
            break;
        }
        snprintf(out[n++], TEXT + 32, "%.*s", (int)k, s);
        s += k;
        while (*s == ' ') s++;
    }
    return n;
}

/* One line, cut when it is too long; where it ends */
static int text_cut(rgb_t *px, const ra_font_t *f, int x, int base, const char *s, int room, rgb_t c, int alpha) {
    char line[1][TEXT + 32];
    return wrap(f, s, room, 1, line) ? text(px, f, x, base, line[0], c, alpha) : x;
}

static void icon(rgb_t *px, int id, int x, int y, int alpha) {
    const ra_icon_t *ic = &ICONS[id];
    for (int j = 0; j < ic->h; j++)
        for (int i = 0; i < ic->w; i++) {
            uint32_t k = ic->at + (uint32_t)(j * ic->w + i);
            uint16_t c = ICON_RGB[k];
            rgb_t rgb = { (uint8_t)((c >> 11) << 3 | c >> 13), (uint8_t)(((c >> 5) & 63) << 2 | (c >> 9 & 3)),
                          (uint8_t)((c & 31) << 3 | (c >> 2 & 7)) };
            dot(px, x + ic->x + i, y + ic->y + j, rgb, ICON_A[k] * alpha / 255);
        }
}

static int isqrt(int v) {
    int r = 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}

/* How much of the pixel i, j of a w x h box with round corners of radius r is inside: 0 to 255 */
static int cover(int i, int j, int w, int h, int r) {
    if (i < 0 || j < 0 || i >= w || j >= h) return 0;
    int dx = i < r ? 2 * (r - i) - 1 : i >= w - r ? 2 * (i - w + r) + 1 : 0;
    int dy = j < r ? 2 * (r - j) - 1 : j >= h - r ? 2 * (j - h + r) + 1 : 0;
    if (!dx || !dy) return 255;
    int c = (r * 16 + 8 - isqrt((dx * dx + dy * dy) * 64)) * 255 / 16; /* the distance to the corner's centre, in 1/16 px */
    return c < 0 ? 0 : c > 255 ? 255 : c;
}

static void box(rgb_t *px, int x, int y, int w, int h, int r, rgb_t c, int alpha) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) dot(px, x + i, y + j, c, cover(i, j, w, h, r) * alpha / 255);
}

/* The frame of what the D-pad is on, 2 px */
static void frame(rgb_t *px, int x, int y, int w, int h, int r) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            if (i == r && j >= r && j < h - r) i = w - r;
            dot(px, x + i, y + j, VIOLET, cover(i, j, w, h, r) * (255 - cover(i - 2, j - 2, w - 4, h - 4, r - 2)) / 255);
        }
}

static void background(rgb_t *px) {
    static const rgb_t s[3] = { { 75, 71, 184 }, { 49, 44, 134 }, { 23, 20, 63 } };
    const int mid = H * 45 / 100;
    for (int y = 0; y < H; y++) {
        const rgb_t *a = y < mid ? &s[0] : &s[1], *b = a + 1;
        int k = (y < mid ? y : y - mid) * 255 / (y < mid ? mid : H - mid);
        rgb_t c = { blend(a->r, b->r, k), blend(a->g, b->g, k), blend(a->b, b->b, k) };
        for (int x = 0; x < W; x++) px[y * W + x] = c;
    }
}

/* To the screen's 16 bits, dithered: a slow gradient or a faint box keeps its colour */
static void to_screen(uint16_t *out, const rgb_t *px) {
    static const uint8_t bayer[16] = { 0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5 };
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            const rgb_t *p = &px[y * W + x];
            int d = bayer[(y & 3) * 4 + (x & 3)] * 2 + 1; /* of 32 */
            int r = (p->r * 31 * 32 / 255 + d) / 32, g = (p->g * 63 * 32 / 255 + d) / 32, b = (p->b * 31 * 32 / 255 + d) / 32;
            out[y * W + x] = (uint16_t)(r << 11 | g << 5 | b);
        }
}

/* ---- the pages ---- */

/* The way out for a finger, and where it counts */
static void back_arrow(rgb_t *px) {
    for (int y = -6; y <= 6; y++)
        for (int x = 0; x < 3; x++) dot(px, 12 + abs(y) + x, 18 + y, WHITE, x == 1 ? 255 : 110);
}

static hng_app_t s_app;

static bool on_arrow(int x, int y) { return x < 56 && y < 33; }

static long clock_now(void) { return s_now.ok ? (s_now.clock + (long)((hng_now_ms() - s_now.when) / 1000)) % 86400 : -1; }

/* Spotify wants its logo next to what comes from it: here, but for Playing, which has it at the time */
static void top(rgb_t *px, const char *title, bool logo) {
    char t[16] = "";
    long m = clock_now() / 60;
    if (s_now.ok && s_app.lang && strncmp(s_app.lang, "en", 2) != 0) snprintf(t, sizeof(t), "%ld:%02ld", m / 60 % 24, m % 60);
    else if (s_now.ok) snprintf(t, sizeof(t), "%ld:%02ld %s", m / 60 % 12 ? m / 60 % 12 : 12, m % 60, m < 720 ? "AM" : "PM");
    int w = text_w(&F15, t), right = W - 12 - w - 10;
    back_arrow(px);
    if (logo) icon(px, IC_LOGO, right -= 22, 7, 255), right -= 10;
    text_cut(px, &F15, 29, 23, title, right - 29, WHITE, 255);
    text(px, &F15, W - 12 - w, 23, t, LILAC, 255);
}

static void tabs(rgb_t *px) {
    static const char *const names[TABS] = { "Playing", "Speakers", "Browse" };
    box(px, 0, 268, W, 52, 0, BLACK, 71);
    box(px, s_tab * 80, 268, 80, 3, 0, VIOLET, 255);
    for (int i = 0; i < TABS; i++) {
        icon(px, IC_TAB_PLAY + i, i * 80 + 30, 276, i == s_tab ? 255 : 115);
        text_c(px, i == s_tab ? &F12S : &F12, i * 80 + 40, 310, names[i], WHITE, i == s_tab ? 255 : 140);
    }
}

static void toast(const char *fmt, const char *a) {
    snprintf(s_toast, sizeof(s_toast), fmt, a);
    s_toast_until = hng_now_ms() + TOAST_MS;
}

static void draw_toast(rgb_t *px) {
    char l[2][TEXT + 32];
    int n = wrap(&F13, s_toast, W - 44, 2, l), w = 0;
    for (int i = 0; i < n; i++) w = text_w(&F13, l[i]) > w ? text_w(&F13, l[i]) : w;
    int h = 12 + 16 * n, y = 262 - h;
    box(px, (W - w) / 2 - 12, y, w + 24, h, 10, NIGHT, 240);
    for (int i = 0; i < n; i++) text_c(px, &F13, W / 2, y + 19 + 16 * i, l[i], WHITE, 255);
}

/* A row's box; its top */
static int row_box(rgb_t *px, int y, bool sel) {
    box(px, 8, y, W - 16, 43, 10, WHITE, sel ? 61 : 23);
    if (sel) frame(px, 8, y, W - 16, 43, 10);
    return y;
}

static void row_text(rgb_t *px, int y, int x, int right, const char *title, const char *sub, int alpha) {
    text_cut(px, &F15, x, y + (sub[0] ? 20 : 27), title, right - x, WHITE, alpha);
    text_cut(px, &F13, x, y + 35, sub, right - x, SOFT, alpha);
}

/* Where in a long list the screen is */
static void scroll_bar(rgb_t *px, int y, int rows, int first, int count) {
    if (count <= rows) return;
    int h = rows * ROW_H - 3, len = h * rows / count < 14 ? 14 : h * rows / count;
    box(px, W - 5, y + (h - len) * first / (count - rows), 3, len, 1, WHITE, 120);
}

static long elapsed(void) {
    long s = s_now.at;
    if (s >= 0 && s_now.state == PLAYING) s += (long)((hng_now_ms() - s_now.when) / 1000);
    return s_now.len > 0 && s > s_now.len ? s_now.len : s;
}

static void time_text(long s, char *out, size_t sz) {
    if (s < 0 || s > 359999) s = 0;
    if (s >= 3600) snprintf(out, sz, "%ld:%02ld:%02ld", s / 3600, s / 60 % 60, s % 60);
    else snprintf(out, sz, "%ld:%02ld", s / 60, s % 60);
}

static void draw_browse(rgb_t *px);

static void draw_playing(rgb_t *px) {
    if (s_queue_open) {
        draw_browse(px);
        return;
    }
    char l[4][TEXT + 32], text2[TEXT + 40];
    top(px, s_now.player[0] ? s_now.player : s_now.want[0] ? s_now.want : "Player for Spotify", false);
    if (s_cover_ok && strcmp(s_jpg_key, s_now.img) == 0) {
        for (int j = 0; j < COVER; j++)
            for (int i = 0; i < COVER; i++) {
                const uint8_t *c = &s_cover[(j * COVER + i) * 4];
                dot(px, 10 + i, 38 + j, (rgb_t){ c[0], c[1], c[2] }, cover(i, j, COVER, COVER, 4) * c[3] / 255);
            }
    } else {
        box(px, 10, 38, COVER, COVER, 4, WHITE, 23);
        icon(px, IC_NO_COVER, 10 + 24, 38 + 24, 90);
    }
    const char *title = s_now.title[0] ? s_now.title : s_now.player[0] ? "Nothing Is Playing" : s_now.want[0] ? "Speaker Not Found" : "No Speaker Yet";
    int y = 38, n = wrap(&F16B, title, W - 8 - 112, 2, l);
    for (int i = 0; i < n; i++, y += 19) text(px, &F16B, 112, y + 15, l[i], WHITE, 255);
    y += 3;
    if (s_now.artist[0]) {
        text_cut(px, &F15, 112, y + 14, s_now.artist, W - 8 - 112, (rgb_t){ 228, 224, 255 }, 255);
        y += 20;
    }
    if (s_now.on[0]) snprintf(text2, sizeof(text2), "Play brings the music here from %s", s_now.on);
    else snprintf(text2, sizeof(text2), "%s", s_now.player[0] ? s_now.album : s_now.want[0] ? "Pick it once in the Spotify app" : "Pick one in Speakers");
    n = wrap(&F13, text2, W - 8 - 112, s_now.on[0] ? 4 : 2, l);
    for (int i = 0; i < n; i++, y += 15) text(px, &F13, 112, y + 12, l[i], (rgb_t){ 189, 182, 232 }, 255);

    if (s_now.title[0]) icon(px, IC_LOGO, W - 33, 144, 255);
    long at = elapsed();
    if (s_now.len > 0 && at >= 0) {
        char a[16], b[16];
        time_text(at, a, sizeof(a));
        time_text(s_now.len, b, sizeof(b));
        int x0 = text(px, &F13, 12, 159, a, LILAC, 255) + 8, x1 = W - 42 - text_w(&F13, b);
        text(px, &F13, x1, 159, b, LILAC, 255);
        x1 -= 8;
        int w = (int)((x1 - x0) * at / s_now.len);
        box(px, x0, 152, x1 - x0, 5, 2, WHITE, 56);
        if (w >= 4) box(px, x0, 152, w, 5, 2, VIOLET, 255);
    } else if (s_now.title[0]) {
        text(px, &F13, 12, 159, s_now.state == PLAYING ? "Playing" : "Paused", LILAC, 255);
    }

    static const char *const names[3] = { "Shuffle", "Repeat", "Queue" }, *const repeat[3] = { "Off", "All", "One" };
    const int on[3] = { s_now.shuffle, s_now.repeat, s_now.title[0] != 0 }, xs[4] = { 10, 86, 161, 237 };
    const char *const value[3] = { s_now.shuffle ? "On" : "Off", repeat[s_now.repeat], on[2] ? "Open" : "Empty" };
    for (int i = 0; i < 3; i++) {
        int x = xs[i], w = xs[i + 1] - 7 - x, c = x + w / 2;
        box(px, x, 176, w, 76, 12, WHITE, on[i] ? 46 : 18);
        if (s_tile == i) frame(px, x, 176, w, 76, 12);
        icon(px, IC_SHUFFLE_ON + 2 * i + !on[i], c - 12, 185, on[i] ? 255 : 115);
        text_c(px, &F12, c, 223, names[i], WHITE, on[i] ? 255 : 153);
        text_c(px, &F13B, c, 240, value[i], WHITE, on[i] ? 255 : 153);
    }
}

static void draw_players(rgb_t *px) {
    if (s_one_open) {
        top(px, s_one.name, true);
        int y = row_box(px, 35, true);
        icon(px, IC_CTL, 17, y + 7, 255);
        row_text(px, y, 54, W - 17, "Control This Speaker", s_now.keys ? "Keys and Browse use it" : "Browse uses it", 255);
        return;
    }
    static const char *const names[3] = { "Ready", "Paused", "Playing" };
    top(px, "Speakers", true);
    if (!s_players) text_c(px, &F13, W / 2, 150, s_pseq < 0 ? "Asking Spotify" : "Spotify lists no speakers now", SOFT, 255);
    for (int i = s_ptop; i < s_players && i < s_ptop + ROWS; i++) {
        const player_t *p = &s_player[i];
        int y = row_box(px, 35 + (i - s_ptop) * ROW_H, i == s_psel), x = W - 17 - text_w(&F12S, names[p->state]);
        icon(px, IC_SPEAKER, 17, y + 7, 255);
        row_text(px, y, 54, x - 8, p->name, p->title, 255);
        text(px, &F12S, x, y + 26, names[p->state], p->state == PLAYING ? GREEN : p->state == PAUSED ? GOLD : WHITE, p->state == STOPPED ? 115 : 255);
    }
    scroll_bar(px, 35, ROWS, s_ptop, s_players);
}

#define MENUS 6
static const struct { const char *name, *h; int icon; } MENU[MENUS] = { { "Playlists", "playlists", IC_LIST }, { "Liked Songs", "liked", IC_HEART }, { "Albums", "albums", IC_DISC },
    { "Artists", "artists", IC_ARTIST }, { "Recently Played", "recent", IC_CLOCK }, { "Top Songs", "top", IC_STAR } };

/* Rows on the screen, and where they begin: a list of actions first says where it will play */
static int list_rows(void) { return s_list.act ? 4 : ROWS; }
static int list_y(void) { return s_list.act ? 62 : 35; }

static int action_icon(const char *t) {
    static const struct { const char *word; int icon; } known[] = { { "Play", IC_ACT_PLAY }, { "Songs", IC_LIST }, { "Shuffle", IC_SHUFFLE_ON }, { "Add to Queue", IC_ACT_QUEUE } };
    for (size_t i = 0; i < sizeof(known) / sizeof(known[0]); i++) if (strncmp(t, known[i].word, strlen(known[i].word)) == 0) return known[i].icon;
    return -1;
}

static row_t *row_at(int idx) { return idx >= 0 && s_row[idx % KEEP].idx == idx ? &s_row[idx % KEEP] : NULL; }

static void draw_browse(rgb_t *px) {
    if (!s_list.depth) {
        top(px, "Browse", true);
        for (int i = s_root_top; i < MENUS && i < s_root_top + ROWS; i++) {
            int y = row_box(px, 35 + (i - s_root_top) * ROW_H, i == s_root_sel);
            icon(px, MENU[i].icon, 17, y + 7, 255);
            row_text(px, y, 54, 200, MENU[i].name, "", 255);
            icon(px, IC_CHEV, 207, y + 13, 115);
        }
        scroll_bar(px, 35, ROWS, s_root_top, MENUS);
        return;
    }
    top(px, s_list.title, true);
    if (s_list.act) {
        int x = text(px, &F13, 12, 51, "Plays on ", SOFT, 255);
        text_cut(px, &F15, x, 51, s_now.player[0] ? s_now.player : "no speaker yet", W - 12 - x, WHITE, 255);
    }
    if (s_list.count <= 0) text_c(px, &F13, W / 2, 150, s_list.count < 0 ? "Asking Spotify" : "Nothing here", SOFT, 255);
    for (int i = s_list.top; i < s_list.count && i < s_list.top + list_rows(); i++) {
        const row_t *r = row_at(i);
        int y = row_box(px, list_y() + (i - s_list.top) * ROW_H, i == s_list.sel), ic = r && s_list.act ? action_icon(r->title) : -1;
        if (!r) {
            text(px, &F15, 17, y + 26, "\xE2\x80\xA6", SOFT, 255);
            continue;
        }
        if (ic >= 0) icon(px, ic, 17, y + 8, 255);
        bool more = r->kind == 'l' || r->kind == 'm';
        row_text(px, y, ic >= 0 ? 52 : 17, more ? 203 : W - 17, r->title, r->sub, r->kind == 'x' && !s_queue_open ? 130 : 255);
        if (more) icon(px, IC_CHEV, 207, y + 13, 115);
    }
    scroll_bar(px, list_y(), list_rows(), s_list.top, s_list.count);
}

static void draw(uint16_t *out) {
    static rgb_t px[W * H];
    background(px);
    if (!s_now.ok) {
        char l[4][TEXT + 32];
        back_arrow(px);
        icon(px, IC_NO_COVER, W / 2 - 22, 92, 200);
        text_c(px, &F16B, W / 2, 168, s_note[0], WHITE, 255);
        for (int i = 0, n = wrap(&F13, s_note[1], W - 32, 4, l); i < n; i++) text_c(px, &F13, W / 2, 192 + 17 * i, l[i], SOFT, 255);
    } else {
        if (s_tab == T_PLAY) draw_playing(px);
        else if (s_tab == T_PLAYERS) draw_players(px);
        else draw_browse(px);
        tabs(px);
        if (s_toast_until) draw_toast(px);
    }
    to_screen(out, px);
}

/* ---- the Hub ---- */

enum { NONE, NOW, LIST_PLAYERS, PART, PAGE, PICK, SET, OPEN };
static int s_asked, s_kind;       /* the question on its way: its id (0 none) and what it is */
static uint64_t s_asked_at, s_now_due, s_players_due, s_page_due, s_rest_until; /* s_rest_until: the Hub said slow down */
static bool s_worked;             /* the Hub has answered a question in this run */
static uint64_t s_barred;         /* since when it refuses the app itself, 0 it does not */
static int s_missed;              /* questions in a row without an answer */
/* The rows of a list are on the screen */
static bool in_list(void) { return s_list.depth && (s_tab == T_BROWSE || s_queue_open); }

static struct {                   /* what the user did, until it is answered */
    int kind;
    bool dropped;                 /* the user went away from it */
    char args[480], name[TEXT];
    int go;                       /* OPEN: 1 a level down, -1 up, 2 an action */
} s_do;

static void escape(const char *s, char *out, size_t sz) {
    size_t n = 0;
    for (; *s && n + 3 < sz; s++) {
        if (*s == '"' || *s == '\\') out[n++] = '\\';
        out[n++] = *s;
    }
    out[n] = '\0';
}

static void ask(int kind, const char *what, const char *params) {
    char args[600];
    snprintf(args, sizeof(args), "{\"plugin\":\"spotify\",\"action\":\"%s\",\"params\":{%s}}", what, params);
    s_asked = hng_hub_call(&s_app, "plugin.call", args);
    if (s_asked < 0) s_asked = 0;
    s_kind = kind;
    s_asked_at = hng_now_ms();
}

/* The next question, when none is on its way */
static void ask_next(void) {
    static const char *const names[] = { [PICK] = "pick", [SET] = "set", [OPEN] = "open" };
    uint64_t now = hng_now_ms();
    char p[IMG_KEY + 80];
    if (s_asked || now < s_rest_until) return;
    if (s_do.kind) {
        ask(s_do.kind, names[s_do.kind], s_do.args);
        return;
    }
    if (s_now.ok && in_list() && now >= s_page_due) {
        int a = s_list.top, b = s_list.top + list_rows(); /* what is on the screen, then a page on both sides */
        for (int round = 0; round < 2; round++, a = s_list.top - ROWS, b += ROWS)
            for (int i = a < 0 ? 0 : a; i < b && i < s_list.count; i++) {
                if (row_at(i)) continue;
                int from = i;
                while (from > 0 && from > b - PAGE_N && !row_at(from - 1)) from--;
                snprintf(p, sizeof(p), "\"h\":\"%s\",\"player\":\"%s\",\"at\":%d,\"n\":%d", s_list.h, s_now.id, from, PAGE_N);
                ask(PAGE, "page", p);
                s_page_due = now + PAGE_MS;
                return;
            }
    }
    if (now < s_part_due && now + PART_GAP_MS >= s_part_due && !s_jpg_lost) return; /* the pause */
    if (now >= s_now_due) {
        snprintf(p, sizeof(p), "\"seq\":%ld", s_now.seq);
        ask(NOW, "now", p);
    } else if (s_now.ok && s_tab == T_PLAYERS && now >= s_players_due) {
        if (s_pn) snprintf(p, sizeof(p), "\"from\":%d", s_pn);
        else snprintf(p, sizeof(p), "\"seq\":%ld", s_pseq);
        ask(LIST_PLAYERS, "players", p);
    } else if (s_now.ok && s_tab == T_PLAY && !s_queue_open && s_now.img[0] && !(strcmp(s_jpg_key, s_now.img) == 0 && (s_cover_ok || s_cover_bad || now < s_part_due))) {
        if (strcmp(s_jpg_key, s_now.img) != 0) {
            snprintf(s_jpg_key, sizeof(s_jpg_key), "%s", s_now.img);
            s_jpg_n = s_jpg_size = s_jpg_lost = 0;
            s_cover_ok = s_cover_bad = false;
        }
        char key[IMG_KEY + 8];
        escape(s_jpg_key, key, sizeof(key));
        snprintf(p, sizeof(p), "\"key\":\"%s\",\"size\":%d,\"at\":%d", key, COVER, s_jpg_n);
        ask(PART, "cover", p);
    }
}

/* What the user did; one thing at a time */
static bool act(int kind, const char *name, const char *args) {
    if (s_do.kind) return false;
    memset(&s_do, 0, sizeof(s_do));
    s_do.kind = kind;
    snprintf(s_do.args, sizeof(s_do.args), "%s", args);
    snprintf(s_do.name, sizeof(s_do.name), "%s", name);
    return true;
}

/* The row that the frame goes to: on the way back the one picked before */
static int start_row(int go) {
    return go < 0 && s_list.depth >= 2 && s_list.depth <= DEEP + 1 ? s_list.from[s_list.depth - 2] : 0;
}

static void open_list(const char *key, int go, const char *name) {
    char k[170], t[2 * TEXT], a[480];
    int row = start_row(go), at = row < 2 ? 0 : row - 2;
    int n = snprintf(a, sizeof(a), "\"h\":\"%s\",\"player\":\"%s\",\"at\":%d,\"n\":%d%s", s_list.h, s_now.id, at, PAGE_N, go < 0 ? ",\"back\":1" : "");
    if (key[0]) {
        escape(key, k, sizeof(k));
        escape(name, t, sizeof(t));
        snprintf(a + n, sizeof(a) - (size_t)n, ",\"key\":\"%s\",\"t\":\"%s\",\"row\":%d", k, t, s_list.sel);
    }
    if (act(OPEN, name, a)) s_do.go = go;
}

static void rows_forget(void) {
    for (int i = 0; i < KEEP; i++) s_row[i].idx = -1;
}

static void list_show(int sel) {
    int rows = list_rows(), max = s_list.count > rows ? s_list.count - rows : 0;
    s_list.sel = sel >= s_list.count ? s_list.count - 1 : sel;
    if (s_list.sel < 0) s_list.sel = 0;
    if (s_list.sel < s_list.top) s_list.top = s_list.sel;
    if (s_list.sel >= s_list.top + rows) s_list.top = s_list.sel - rows + 1;
    if (s_list.top > max) s_list.top = max;
}

/* The menu of lists again, or from the queue to what plays; an answer that still comes is not wanted */
static void list_leave(void) {
    s_list.depth = 0;
    s_queue_open = false;
    if (s_do.kind == OPEN) s_do.dropped = true;
}

/* {"k":"a:14482","t":"Kind of Blue","s":"Miles Davis","h":"m"}, ... from row at */
static int rows_read(const char *json) {
    int idx = (int)hng_json_num(json, "at", 0), n = 0;
    for (const char *p = strstr(json, "{\"k\":"); p; p = strstr(p + 1, "{\"k\":"), n++) {
        char kind[4] = "";
        row_t *r = &s_row[(idx + n) % KEEP];
        r->idx = idx + n;
        hng_json_str(p, "k", r->key, sizeof(r->key));
        hng_json_str(p, "t", r->title, sizeof(r->title));
        hng_json_str(p, "s", r->sub, sizeof(r->sub));
        hng_json_str(p, "h", kind, sizeof(kind));
        r->kind = kind[0];
    }
    return n;
}

static void got_list(const char *json) {
    int level = (int)hng_json_num(json, "level", 0), was = s_list.depth - 1, sel = start_row(s_do.go); /* what the plugin says counts */
    if (level < 0) level = 0;
    for (int i = was < 0 ? 0 : was; i < level && i < DEEP; i++) s_list.from[i] = s_list.sel;
    s_list.depth = level + 1;
    hng_json_str(json, "title", s_list.title, sizeof(s_list.title));
    s_list.count = (int)hng_json_num(json, "count", 0);
    s_list.act = (int)hng_json_num(json, "act", 0);
    rows_forget();
    rows_read(json);
    s_list.top = 0;
    for (int i = sel; i < s_list.count && row_at(i); i++) {
        if (row_at(i)->kind == 'x') continue; /* past what cannot be picked */
        sel = i;
        break;
    }
    list_show(sel);
}

static void got_now(const char *json) {
    long seq = hng_json_num(json, "seq", -1);
    s_now.at = hng_json_num(json, "at", -1);
    s_now.clock = hng_json_num(json, "clock", 0);
    s_now.when = hng_now_ms();
    s_now.ok = true;
    if (seq == s_now.seq) return;
    char was[sizeof(s_now.id)];
    snprintf(was, sizeof(was), "%s", s_now.id);
    s_now.seq = seq;
    s_now.keys = (int)hng_json_num(json, "keys", 0);
    s_now.state = (int)hng_json_num(json, "state", 0);
    s_now.shuffle = hng_json_num(json, "shuffle", 0) == 1;
    s_now.repeat = (int)hng_json_num(json, "repeat", 0);
    if (s_now.repeat < 0 || s_now.repeat > 2) s_now.repeat = 0;
    s_now.len = hng_json_num(json, "len", -1);
    struct { const char *key; char *to; size_t sz; } const f[] = { { "pid", s_now.id, sizeof(s_now.id) }, { "player", s_now.player, sizeof(s_now.player) },
        { "title", s_now.title, sizeof(s_now.title) }, { "artist", s_now.artist, sizeof(s_now.artist) }, { "album", s_now.album, sizeof(s_now.album) }, { "img", s_now.img, sizeof(s_now.img) },
        { "want", s_now.want, sizeof(s_now.want) }, { "on", s_now.on, sizeof(s_now.on) } };
    for (size_t i = 0; i < sizeof(f) / sizeof(f[0]); i++) if (!hng_json_str(json, f[i].key, f[i].to, f[i].sz)) f[i].to[0] = '\0';
    if (strcmp(was, s_now.id) == 0) return;
    if (s_cover_bad) s_jpg_key[0] = '\0'; /* another player: once more */
    if (s_list.depth) list_leave(); /* it was the other player's */
}

static void players_show(int sel) {
    s_psel = sel >= s_players ? s_players - 1 : sel;
    if (s_psel < 0) s_psel = 0;
    if (s_psel < s_ptop) s_ptop = s_psel;
    if (s_psel >= s_ptop + ROWS) s_ptop = s_psel - ROWS + 1;
    if (s_ptop > s_players - ROWS) s_ptop = s_players > ROWS ? s_players - ROWS : 0;
}

/* A part of the players. They may come in another order: the frame stays on its player. true: there are more */
static bool got_players(const char *json) {
    char on[40] = "";
    long seq = hng_json_num(json, "seq", -1);
    int was = s_pn, sel = 0;
    if (!s_pn && seq == s_pseq) return false;
    if (s_pn && seq != s_pnseq) { /* changed since the part before */
        s_pn = 0;
        return true;
    }
    s_pnseq = seq;
    for (const char *p = strstr(json, "{\"i\":"); p && s_pn < PLAYERS; p = strstr(p + 1, "{\"i\":")) {
        player_t *pl = &s_pnew[s_pn++];
        hng_json_str(p, "i", pl->id, sizeof(pl->id));
        hng_json_str(p, "n", pl->name, sizeof(pl->name));
        hng_json_str(p, "t", pl->title, sizeof(pl->title));
        pl->state = (int)hng_json_num(p, "s", 0);
        if (pl->state < STOPPED || pl->state > PLAYING) pl->state = STOPPED;
    }
    bool more = s_pn > was && s_pn < PLAYERS && s_pn < hng_json_num(json, "n", 0);
    if (more && s_pn <= s_players) return true; /* the list on the screen says more until then */
    if (s_psel < s_players) snprintf(on, sizeof(on), "%s", s_player[s_psel].id);
    memcpy(s_player, s_pnew, sizeof(s_player));
    s_players = s_pn;
    for (int i = 0; on[0] && i < s_players; i++) if (strcmp(s_player[i].id, on) == 0) sel = i;
    players_show(sel);
    if (more) return true;
    s_pseq = seq;
    s_pn = 0;
    return false;
}

static int b64(int c) {
    return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 : c == '+' ? 62 : c == '/' ? 63 : -1;
}

/* The whole cover, in the middle of its square when it is not one */
static bool cover_read(void) {
    static uint8_t whole[sizeof(JPEG_HEAD) + COVER_MAX];
    int w, h, n, head = s_jpg_n > 1 && s_jpg[0] == 0xFF && s_jpg[1] == 0xD8 ? 0 : (int)sizeof(JPEG_HEAD);
    memcpy(whole, JPEG_HEAD, sizeof(JPEG_HEAD));
    whole[JPEG_HEAD_SIZE + 1] = (uint8_t)s_jpg_h;
    whole[JPEG_HEAD_SIZE + 3] = (uint8_t)s_jpg_w;
    memcpy(whole + head, s_jpg, (size_t)s_jpg_n);
    uint8_t *px = stbi_load_from_memory(whole, head + s_jpg_n, &w, &h, &n, 3);
    if (!px) return false;
    bool ok = w <= COVER && h <= COVER;
    memset(s_cover, 0, sizeof(s_cover));
    for (int y = 0; ok && y < h; y++)
        for (int x = 0; x < w; x++) {
            uint8_t *to = &s_cover[((y + (COVER - h) / 2) * COVER + x + (COVER - w) / 2) * 4];
            memcpy(to, px + (y * w + x) * 3, 3);
            to[3] = 255;
        }
    stbi_image_free(px);
    return ok;
}

/* The Hub and the plugin get some time, and after a few tries there is no cover until another one is wanted */
static void part_lost(void) {
    s_cover_bad = ++s_jpg_lost >= PART_TRIES;
    s_part_due = hng_now_ms() + PART_AGAIN_MS;
}

static void got_part(const char *json) {
    if (strcmp(s_jpg_key, s_now.img) != 0) return; /* another track meanwhile */
    const char *p = strstr(json, "\"d\":\"");
    int size = (int)hng_json_num(json, "size", 0), at = (int)hng_json_num(json, "at", -1), was = s_jpg_n;
    if (p && at == s_jpg_n && size > 0 && size <= COVER_MAX && (!s_jpg_size || size == s_jpg_size)) {
        uint32_t v = 0;
        int bits = 0;
        s_jpg_size = size;
        if (!at) {
            s_jpg_w = (int)hng_json_num(json, "w", 0);
            s_jpg_h = (int)hng_json_num(json, "h", 0);
        }
        for (p += 5; b64((uint8_t)*p) >= 0; p++) {
            v = v << 6 | (uint32_t)b64((uint8_t)*p);
            bits += 6;
            if (bits < 8) continue;
            bits -= 8;
            if (s_jpg_n < size) s_jpg[s_jpg_n++] = (uint8_t)(v >> bits);
        }
    }
    if (s_jpg_n == was) {
        s_jpg_n = s_jpg_size = 0; /* it is another picture now, or none */
        part_lost();
        return;
    }
    s_jpg_lost = 0;
    s_part_due = hng_now_ms() + PART_GAP_MS;
    if (s_jpg_n == s_jpg_size) {
        s_cover_ok = cover_read();
        s_cover_bad = !s_cover_ok;
    }
}

static void note(const char *a, const char *b) {
    s_now.ok = false;
    s_now.seq = -1;
    snprintf(s_note[0], sizeof(s_note[0]), "%s", a);
    snprintf(s_note[1], sizeof(s_note[1]), "%s", b);
}

static void go_tab(int tab) {
    if (s_queue_open) list_leave();
    s_tab = tab;
    s_tile = -1;
    s_one_open = false;
    if (tab == T_PLAY) s_now_due = 0;
    if (tab == T_PLAYERS) s_players_due = 0;
    s_pn = 0;
}

/* What the user did is answered, or was in vain (why) */
static void act_done(const char *json, const char *why) {
    int kind = s_do.kind;
    s_now_due = s_players_due = 0;
    if (why) {
        if (!s_do.dropped) toast("%s", why);
        /* the first page never came, or the plugin has no such list open any more */
        if (kind == OPEN && !s_do.dropped && (s_list.count < 0 || strstr(why, "list again") || strstr(why, "has changed"))) list_leave();
    } else if (kind == PICK) {
        go_tab(T_PLAY);
    } else if (kind == OPEN && !s_do.dropped) {
        char name[TEXT];
        snprintf(name, sizeof(name), "%s", s_do.name);
        if (s_do.go != 2) {
            got_list(json);
        } else {
            s_do.kind = NONE;
            toast("%s: Done", name);
            open_list("", -1, ""); /* the list of actions has done its work */
            if (strcmp(name, "Add to Queue") != 0) go_tab(T_PLAY);
            return;
        }
    }
    s_do.kind = NONE;
}

/* The plugin refused it, or no answer came: it may be on another level of its list by now than the app is. So
 * back to the menu, where every list begins anew. An action does not change the level. */
static void act_failed(const char *why) {
    bool open = s_do.kind == OPEN && !s_do.dropped && s_do.go != 2;
    act_done("", why);
    if (open) list_leave();
}

/* The Hub refuses the app itself. While its radio is busy it cannot look the app up, and some versions then
 * say that it is not installed (403): that passes. false: it has stayed, so it is true. */
static bool passing(long code, const char *err) {
    if (code != 403 && !(code == 503 && strstr(err, "busy"))) return false;
    uint64_t now = hng_now_ms();
    if (!s_barred) s_barred = now;
    if (now - s_barred >= (s_worked ? BUSY_MS : BUSY_FIRST_MS)) return false;
    if (s_kind >= PICK) act_done("", "The Hub is busy: try again");
    else if (s_kind == PART) part_lost();
    s_now_due = s_players_due = s_page_due = now + BUSY_AGAIN_MS;
    return true;
}

/* Spotify, or the Hub for it, cannot say what plays: why, in the words of the plugin (its why_not()) */
static void no_answer_yet(const char *err) {
    char t[160];
    const char *when = strstr(err, "Next try at");
    if (strstr(err, "Asking Spotify")) {
        note("Asking Spotify", "");
        s_now_due = hng_now_ms() + ASKING_MS;
    } else if (when) {
        snprintf(t, sizeof(t), "%s%s. Music that plays goes on.", strstr(err, "limit is used up") ? "Its limit is used up. " : "", when);
        note("Spotify Says Wait", t);
    } else if (strstr(err, "Sign in to Spotify again")) {
        note("Sign In to Spotify Again", "Spotify ends a sign-in after 6 months. Open the Hub's web page, then Devices, to renew it.");
    } else if (strstr(err, "Sign in to Spotify first")) {
        note("Sign In to Spotify First", "Open the Hub's web page, then Devices, and press Connect at the Spotify Speaker.");
    } else if (strstr(err, "enough for today")) {
        note("Enough for Today", "The Hub asks Spotify no more until tomorrow. Play, Pause and the other keys still work.");
    } else {
        note("No Spotify Yet", err);
    }
}

static void refused(long code, const char *err) {
    printf("[-] the Hub answered %ld: %s\n", code, err);
    fflush(stdout);
    if (code == 429) {
        s_rest_until = hng_now_ms() + 600; /* the Hub did not pass it on: it is asked again */
        return;
    }
    if (!strstr(err, "takes no") && passing(code, err)) return;
    if (s_kind >= PICK) act_failed(err);
    else if (s_kind == PART) part_lost();
    else if (s_kind == PAGE) {
        toast("%s", err);
        list_leave();
    } else {
        s_now_due = s_players_due = hng_now_ms() + RETRY_MS;
        if (s_kind == LIST_PLAYERS) return;
        if (code == 403 && strstr(err, "install")) note("Not Known to the Hub", "Install this app through the Hub");
        else if (code == 503 && strstr(err, "busy")) note("No Answer Yet", "The Hub is busy with the remote");
        else if (code == 403 && strstr(err, "takes no")) note("Plugin Too Old", "Update the Spotify plugin on the Hub");
        else if (code == 403) note("Not Allowed Yet", "Accept this app's permission on the Hub");
        else if (code == 404) note("The Hub Is Too Old", "It cannot pass questions to a plugin yet");
        else if (code == 503) note("No Spotify Plugin", "Install and start the plugin Player for Spotify on the Hub");
        else if (code == 504) note("No Answer Yet", "The Spotify plugin on the Hub is silent");
        else no_answer_yet(err);
    }
}

static void answered(const char *json) {
    s_asked = 0;
    s_missed = 0;
    if (!hng_json_ok(json)) {
        char err[100] = "";
        hng_json_str(json, "error", err, sizeof(err));
        refused(hng_json_num(json, "code", 0), err);
        return;
    }
    uint64_t now = hng_now_ms();
    json = strstr(json, "\"result\":");
    if (!json) return;
    s_worked = true;
    s_barred = 0;
    if (s_kind == NOW) {
        got_now(json);
        s_now_due = now + (s_tab != T_PLAY ? NOW_SLOW_MS : s_jpg_n && s_jpg_n < s_jpg_size ? NOW_COVER_MS : NOW_MS);
    } else if (s_kind == LIST_PLAYERS) {
        s_players_due = got_players(json) ? 0 : now + PLAYERS_MS;
    } else if (s_kind == PAGE) {
        if (in_list() && s_list.count >= 0) { /* and not one that is only just asked for */
            if (!rows_read(json)) s_list.count = (int)hng_json_num(json, "count", 0); /* the list got shorter */
            list_show(s_list.sel);
        }
    } else if (s_kind == PART) {
        got_part(json);
    } else {
        act_done(json, NULL);
    }
}

static void unanswered(void) {
    s_asked = 0;
    if (s_kind == PART) part_lost();
    if (s_kind >= PICK) act_failed("No answer from the Hub");
    s_now_due = hng_now_ms() + (s_missed ? RETRY_MS : 0);
    if (++s_missed >= 2) note("No Answer Yet", "The Hub is out of reach");
}

/* ---- the user ---- */

/* One step back; false: out of the app */
static bool go_back(void) {
    if (!s_now.ok) return false;
    if (s_tab == T_PLAYERS && s_one_open) {
        s_one_open = false;
    } else if (in_list()) {
        if (s_list.depth == 1 || s_list.count < 0) list_leave();
        else open_list("", -1, "");
    } else {
        return false;
    }
    return true;
}

static void enter_list(const char *h, const char *title) {
    s_list.h = h;
    s_list.depth = 1;
    s_list.count = -1; /* not known yet */
    s_list.act = s_list.sel = s_list.top = 0;
    snprintf(s_list.title, sizeof(s_list.title), "%s", title);
    rows_forget();
    open_list("", 0, "");
}

static void set_tile(int i) {
    int *v = i ? &s_now.repeat : &s_now.shuffle, to = (*v + 1) % (i ? 3 : 2);
    char a[32];
    if (!s_now.title[0] || s_do.kind) return; /* nothing plays on this speaker */
    if (i == 2) {
        s_queue_open = true;
        enter_list("queue", "Queue");
        return;
    }
    snprintf(a, sizeof(a), "\"%s\":%d", i ? "repeat" : "shuffle", to);
    if (!act(SET, "", a)) return;
    *v = to; /* at once; what the Hub says next counts */
    s_now.seq = -1;
}

static void pick_row(void) {
    char a[80];
    if (in_list()) {
        const row_t *r = row_at(s_list.sel);
        if (r && r->kind != 'x') open_list(r->key, r->kind == 'a' ? 2 : 1, r->title);
    } else if (s_tab == T_PLAY) {
        if (s_tile >= 0) set_tile(s_tile);
    } else if (s_tab == T_PLAYERS && s_one_open) {
        snprintf(a, sizeof(a), "\"id\":\"%s\"", s_one.id);
        act(PICK, "", a);
    } else if (s_tab == T_PLAYERS) {
        if (s_psel >= s_players) return;
        s_one = s_player[s_psel];
        s_one_open = true;
    } else if (!s_do.kind) {
        enter_list(MENU[s_root_sel].h, MENU[s_root_sel].name);
    }
}

static void root_show(int sel) {
    s_root_sel = sel < 0 ? 0 : sel >= MENUS ? MENUS - 1 : sel;
    if (s_root_sel < s_root_top) s_root_top = s_root_sel;
    if (s_root_sel >= s_root_top + ROWS) s_root_top = s_root_sel - ROWS + 1;
}

static void move_by(int by) {
    if (in_list()) list_show(s_list.sel + by);
    else if (s_tab == T_PLAY) s_tile = by > 0 ? (s_tile < 0 ? 0 : s_tile) : -1;
    else if (s_tab == T_BROWSE) root_show(s_root_sel + by);
    else if (!s_one_open) players_show(s_psel + by);
}

/* Left and right: the tiles while the frame is on them, else the tabs. false: past the first or last */
static bool go_side(int by) {
    if (s_now.ok && s_tab == T_PLAY && s_tile >= 0 && !s_queue_open) {
        if (s_tile + by >= 0 && s_tile + by < 3) s_tile += by;
        return true;
    }
    if (!s_now.ok || s_tab + by < 0 || s_tab + by >= TABS) return false;
    go_tab(s_tab + by);
    return true;
}

static void tapped(int x, int y) {
    int row = (y - 35) / ROW_H;
    if (y >= 268) {
        if (x / 80 == s_tab) list_leave();
        go_tab(x / 80 >= TABS ? TABS - 1 : x / 80);
    } else if (y < 35) {
        return;
    } else if (in_list()) {
        row = y < list_y() ? list_rows() : (y - list_y()) / ROW_H;
        if (row < list_rows() && s_list.top + row < s_list.count) {
            s_list.sel = s_list.top + row;
            pick_row();
        }
    } else if (s_tab == T_PLAY) {
        if (y >= 176 && y < 252) set_tile(x < 82 ? 0 : x < 158 ? 1 : 2);
    } else if (s_tab == T_PLAYERS && s_one_open) {
        if (!row) pick_row();
    } else if (s_tab == T_PLAYERS) {
        if (row < ROWS && s_ptop + row < s_players) {
            s_psel = s_ptop + row;
            pick_row();
        }
    } else if (row < ROWS) {
        s_root_sel = s_root_top + row;
        pick_row();
    }
}

/* A finger that went up or down: the rows follow, and the frame stays on the screen */
static void scrolled(int dy) {
    int by = -dy / ROW_H;
    if (!by) by = dy < 0 ? 1 : -1;
    if (in_list()) list_show(by > 0 ? s_list.top + list_rows() - 1 + by : s_list.top + by);
    else if (s_tab == T_PLAYERS && !s_one_open) players_show(by > 0 ? s_ptop + ROWS - 1 + by : s_ptop + by);
    else if (s_tab == T_BROWSE) root_show(by > 0 ? s_root_top + ROWS - 1 + by : s_root_top + by);
}

int main(int argc, char **argv) {
    if (hng_check(argc, argv)) return 0;
    if (hng_open(&s_app) != 0 || !s_app.canvas) return 1;
    bool is_page = hng_is_page(&s_app), dirty = true; /* is_page: past the first or last tab it goes on to the remote's pages */
    int leave = HNG_EXIT_BACK, held = 0;
    uint64_t shown_at = 0;
    long shown_s = -1, shown_min = -1;
    rows_forget();
    for (;;) {
        uint64_t now = hng_now_ms();
        if (s_asked && now - s_asked_at > ANSWER_MS) {
            unanswered();
            dirty = true;
        }
        ask_next();
        if (s_toast_until && now >= s_toast_until) {
            s_toast_until = 0;
            dirty = true;
        }
        long sec = s_now.ok && s_tab == T_PLAY && !s_queue_open ? elapsed() : -1, min = clock_now() / 60;
        if (sec != shown_s || min != shown_min) {
            shown_s = sec;
            shown_min = min;
            dirty = true;
        }
        /* One frame at a time: remote_ui draws only the newest one, and never gives back the buffer of a
         * frame it passed over. One not given back for FRAME_MS never will be: it is sent again. */
        if ((s_app.busy[0] || s_app.busy[1]) && now - shown_at > FRAME_MS) {
            s_app.busy[0] = s_app.busy[1] = false;
            dirty = true;
        }
        uint16_t *px = dirty && !s_app.busy[0] && !s_app.busy[1] ? hng_canvas(&s_app) : NULL;
        if (px) {
            draw(px);
            hng_present(&s_app);
            shown_at = now;
            dirty = false;
        }
        hng_event_t ev;
        int r = hng_poll(&s_app, &ev, dirty ? 20 : s_asked ? 250 : 100);
        if (r < 0 || ev.type == HNG_EV_STOP) break;
        if (ev.type == HNG_EV_NONE) continue;
        dirty = true;
        int side = 0;
        if (ev.type == HNG_EV_RESUME) {
            /* an answer that came while the app stood still is lost: what the user did then is not asked again */
            if (s_asked && s_kind >= PICK) act_failed("No answer from the Hub");
            s_asked = s_missed = 0;
            s_now_due = s_players_due = 0;
        } else if (ev.type == HNG_EV_HUB) {
            if (s_asked && hng_json_num(ev.json, "id", -1) == s_asked) answered(ev.json);
        } else if (ev.type == HNG_EV_KEY && ev.action != HNG_KEY_RELEASE) {
            bool press = ev.action == HNG_KEY_PRESS;
            held = press ? 0 : held + 1;
            int step = held > 40 ? 20 : held > 15 ? 5 : 1; /* a key held down in a long list */
            if (ev.code == 412 || ev.code == 158 || ev.code == 174) { /* the Elite's Back is KEY_PREVIOUS, for remote_ui a channel key */
                if (press && !go_back()) break;
            } else if (ev.code == 106 || ev.code == 105) {
                side = ev.code == 106 ? 1 : -1;
            } else if (!s_now.ok) {
                continue;
            } else if (ev.code == 103 || ev.code == 108) {
                move_by(ev.code == 108 ? step : -step);
            } else if (ev.code == 402 || ev.code == 403) {
                move_by(ev.code == 403 ? ROWS * step : -ROWS * step);
            } else if ((ev.code == 28 || ev.code == 352) && press) {
                pick_row();
            }
        } else if (ev.type == HNG_EV_TOUCH && ev.action == HNG_TOUCH_UP) {
            /* older remote software tells only where the finger left the screen, so a swipe looks like a tap there:
             * only the tabs and the arrow count then, never a row that could start music */
            bool sure = ev.x0 >= 0;
            int x0 = ev.x0 < 0 ? ev.x : ev.x0, y0 = ev.x0 < 0 ? ev.y : ev.y0, dx = ev.x - x0, dy = ev.y - y0;
            held = 0;
            if (abs(dx) >= SWIPE && abs(dx) * 2 >= abs(dy) * 3) {
                side = dx < 0 ? 1 : -1;
                s_tile = -1;
            } else if (abs(dy) >= SWIPE) {
                if (s_now.ok) scrolled(dy);
            } else if (on_arrow(x0, y0)) {
                if (!go_back()) break;
            } else if (s_now.ok && (sure || y0 >= 268)) {
                tapped(x0, y0);
            }
        }
        if (side && !go_side(side) && is_page && !held) { /* a key held down stops at the end */
            leave = side > 0 ? HNG_EXIT_NEXT : HNG_EXIT_BACK;
            break;
        }
    }
    hng_close_to(&s_app, leave);
    return 0;
}
