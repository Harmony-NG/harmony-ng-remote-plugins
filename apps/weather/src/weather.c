/* Weather for a Harmony-NG screen remote: now, the next 6 hours, the next 5 days.
 *
 * The remote has no network. The Hub plugin "weather" fetches the forecast and reports it as the
 * state of its device. This app finds that device (its name contains "weather"), follows the Hub's
 * device_state events, and sends the device's Refresh command: the plugin then reports again, and
 * the event brings the weather. (The gateway's devices.state cannot be used: up to 4.1.1 the Hub
 * takes it for a state report and refuses it.) The state's text fields:
 *   app     the place's name
 *   title   "64°F Partly Cloudy"
 *   artist  "w1 <minutes since 1970> <UTC offset, minutes> <code> <temp> <feels like>|<hour> <code>,<temp>,<rain %> ..."
 *   album   "<wind> <humidity> <rain % now> <F|C> <sunrise> <sunset>|<code>,<high>,<low>,<rain %> ..."  (today first)
 * A code is Open-Meteo's weather code, plus 100 at night; sunrise and sunset are minutes of the day. */
#include <ctype.h>
#include "hng_app.h"
#include "assets.h"

#define W HNG_SCREEN_W
#define H HNG_SCREEN_H
#define PAGES 3
#define HOURS 6
#define DAYS 5
#define ROUND_MS 300000 /* subscribe and refresh again: a subscription lasts 10 minutes */
#define RETRY_MS 5000
#define REFUSED_MAX_MS 60000 /* a Hub that refuses is asked again after RETRY_MS, twice that and so on up to this */
#define NONE_MS 60000 /* no weather yet: its event is waited for, and asked for again after this, twice that, up to ROUND_MS */
#define ANSWER_MS 8000
#define EVENT_MS 3000 /* the Hub keeps only the latest event for an app: another device's may replace ours */
#define FRAME_MS 700
#define TRIES 3
#define MATCHES 8 /* devices with "weather" in their name */
#define SWIPE 24 /* px */
#define KEEP_MIN 180 /* weather kept from the last time shows until then */
#define OLD_MIN 90 /* older than this: the page says so */

typedef struct { int code, night, temp, rain; } hour_t;
typedef struct { int code, high, low, rain; } day_t;
typedef struct {
    bool ok;
    char id[64], place[40], text[40];
    long at_min;
    int offset, code, night, temp, feels, wind, humidity, rain, metric, sunrise, sunset, first_hour, high, low;
    hour_t hour[HOURS];
    day_t day[DAYS];
} wx_t;

/* ---- the state's text ---- */

static bool wx_parse(const char *json, wx_t *out) {
    char artist[160], album[160], title[160], unit;
    wx_t w;
    memset(&w, 0, sizeof(w));
    int n = 0;
    if (!hng_json_str(json, "artist", artist, sizeof(artist)) || !hng_json_str(json, "album", album, sizeof(album)))
        return false;
    if (sscanf(artist, "w1 %ld %d %d %d %d|%d%n", &w.at_min, &w.offset, &w.code, &w.temp, &w.feels, &w.first_hour, &n) != 6)
        return false;
    const char *p = artist + n;
    for (int i = 0; i < HOURS; i++, p += n)
        if (sscanf(p, " %d,%d,%d%n", &w.hour[i].code, &w.hour[i].temp, &w.hour[i].rain, &n) != 3) return false;
    if (sscanf(album, "%d %d %d %c %d %d|%n", &w.wind, &w.humidity, &w.rain, &unit, &w.sunrise, &w.sunset, &n) != 6)
        return false;
    int code;
    p = album + n;
    if (sscanf(p, "%d,%d,%d,%*d%n", &code, &w.high, &w.low, &n) != 3) return false;
    p += n;
    for (int i = 0; i < DAYS; i++, p += n)
        if (sscanf(p, " %d,%d,%d,%d%n", &w.day[i].code, &w.day[i].high, &w.day[i].low, &w.day[i].rain, &n) != 4) return false;
    if (w.first_hour < 0 || w.first_hour > 23) return false;
    w.metric = unit == 'C';
    w.night = w.code >= 100;
    w.code %= 100;
    for (int i = 0; i < HOURS; i++) {
        w.hour[i].night = w.hour[i].code >= 100;
        w.hour[i].code %= 100;
    }
    if (hng_json_str(json, "title", title, sizeof(title)) && strchr(title, ' '))
        snprintf(w.text, sizeof(w.text), "%.39s", strchr(title, ' ') + 1);
    if (!hng_json_str(json, "app", w.place, sizeof(w.place)) || !w.place[0]) strcpy(w.place, "Weather");
    w.ok = true;
    *out = w;
    return true;
}

/* The last weather stays in the app's own folder: the next start shows it at once, before the Hub answers */
#define KEEP_FILE "weather"
static const char KEEP_MARK[8] = "wx-1.2";

static void keep(const wx_t *w) {
    static long at_min;
    if (w->at_min == at_min) return;
    FILE *f = fopen(KEEP_FILE, "wb");
    if (!f) return;
    bool ok = fwrite(KEEP_MARK, sizeof(KEEP_MARK), 1, f) == 1 && fwrite(w, sizeof(*w), 1, f) == 1;
    if (fclose(f) == 0 && ok) at_min = w->at_min;
}

/* id: the device it came from, also when the weather itself is too old */
static bool kept(wx_t *out, char id[64]) {
    char mark[sizeof(KEEP_MARK)];
    wx_t w;
    FILE *f = fopen(KEEP_FILE, "rb");
    if (!f) return false;
    bool ok = fread(mark, sizeof(mark), 1, f) == 1 && memcmp(mark, KEEP_MARK, sizeof(mark)) == 0 && fread(&w, sizeof(w), 1, f) == 1;
    fclose(f);
    if (ok) snprintf(id, 64, "%.63s", w.id);
    long age = ok ? (long)(time(NULL) / 60) - w.at_min : -1;
    if (age < 0 || age > KEEP_MIN) return false;
    *out = w;
    return true;
}

/* ---- which device ---- */

static char s_ids[MATCHES][64]; /* those whose name contains "weather", in the Hub's order */
static int s_ids_n, s_try;      /* s_try: the one that is asked */
static bool s_any;              /* all were asked, or the Hub could not list them: the first that has weather is it */
static char s_known[64];        /* the one that gave weather */

/* {"devices":[{"id":"20","name":"Weather"},...]} */
static void find_devices(const char *json) {
    const char *p = json;
    s_ids_n = s_try = 0;
    s_any = false;
    while (s_ids_n < MATCHES && (p = strstr(p, "{\"id\":")) != NULL) {
        char name[128];
        const char *next = strstr(p + 1, "{\"id\":"), *nm = strstr(p, "\"name\":");
        if (nm && (!next || nm < next) && hng_json_str(nm, "name", name, sizeof(name))) {
            for (char *c = name; *c; c++) *c = (char)tolower((unsigned char)*c);
            char *id = s_ids[s_ids_n];
            if (strstr(name, "weather") && hng_json_str(p, "id", id, sizeof(s_ids[0])) && id[0]) {
                if (strcmp(id, s_known) == 0) s_try = s_ids_n;
                s_ids_n++;
            }
        }
        p++;
    }
    if (!s_ids_n || strcmp(s_ids[s_try], s_known) != 0) s_known[0] = '\0';
}

static const char *device(void) { return s_known[0] ? s_known : s_ids_n ? s_ids[s_try] : ""; }

/* The one asked gave no weather: on to the next. False when there is none, or it did give weather before */
static bool next_device(void) {
    if (s_known[0] && s_ids_n) return false;
    s_known[0] = '\0';
    if (s_try + 1 < s_ids_n) {
        s_try++;
        return true;
    }
    s_try = 0;
    s_any = true;
    return false;
}

static bool may_be_it(const char *id) {
    if (strcmp(id, device()) == 0) return true;
    if (s_known[0] || !s_any) return false;
    for (int i = 0; i < s_ids_n; i++)
        if (strcmp(id, s_ids[i]) == 0) return true;
    return !s_ids_n;
}

/* The weather out of a device_state event, which may carry other devices too. 1 the weather, 0 the
 * device has none now, -1 the event is not about it */
static int from_event(const char *json, wx_t *out) {
    static const char MARK[] = "{\"device\":\"";
    int got = -1;
    for (const char *p = strstr(json, MARK), *next; p; p = next) {
        char one[2048], id[64];
        wx_t w;
        next = strstr(p + 1, MARK);
        snprintf(one, sizeof(one), "%.*s", next ? (int)(next - p) : (int)strlen(p), p);
        if (!hng_json_str(one, "device", id, sizeof(id)) || !may_be_it(id)) continue;
        if (wx_parse(one, &w)) {
            snprintf(w.id, sizeof(w.id), "%s", id);
            snprintf(s_known, sizeof(s_known), "%s", id);
            *out = w;
            return 1;
        }
        if (strcmp(id, device()) == 0) got = 0;
    }
    return got;
}

/* ---- drawing ---- */

enum { IK_SUN, IK_MOON, IK_PARTLY, IK_PARTLYNIGHT, IK_CLOUD, IK_FOG, IK_DRIZZLE, IK_RAIN, IK_STORM, IK_SNOW };
enum { S104, S84, S38, S34 };

static int kind_of(int code, int night) {
    if (code <= 1) return night ? IK_MOON : IK_SUN;
    if (code == 2) return night ? IK_PARTLYNIGHT : IK_PARTLY;
    if (code == 3) return IK_CLOUD;
    if (code == 45 || code == 48) return IK_FOG;
    if (code >= 51 && code <= 57) return IK_DRIZZLE;
    if ((code >= 71 && code <= 77) || code == 85 || code == 86) return IK_SNOW;
    if (code >= 95) return IK_STORM;
    if ((code >= 61 && code <= 67) || (code >= 80 && code <= 82)) return IK_RAIN;
    return IK_CLOUD;
}

typedef struct { uint8_t r, g, b; } rgb_t;
static const rgb_t WHITE = { 255, 255, 255 }, SOFT = { 220, 230, 245 };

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

static const wx_glyph_t *glyph(const wx_font_t *f, int code) {
    for (int i = 0; i < f->n; i++)
        if (f->g[i].code == code) return &f->g[i];
    return NULL;
}

static bool can_draw(const wx_font_t *f, const char *s) {
    while (*s)
        if (!glyph(f, utf8(&s))) return false;
    return true;
}

/* track: extra space after each letter, 1/16 px */
static int text_w(const wx_font_t *f, const char *s, int track) {
    int w = 0;
    while (*s) {
        const wx_glyph_t *g = glyph(f, utf8(&s));
        if (g) w += g->adv + track;
    }
    return (w + 8) / 16;
}

static int text(rgb_t *px, const wx_font_t *f, int x, int base, const char *s, rgb_t c, int alpha, int track) {
    int at = x * 16;
    while (*s) {
        const wx_glyph_t *g = glyph(f, utf8(&s));
        if (!g) continue;
        int gx = (at + 8) / 16 + g->x, gy = base + g->y;
        for (int j = 0; j < g->h; j++)
            for (int i = 0; i < g->w; i++) {
                uint32_t k = g->at + (uint32_t)(j * g->w + i);
                int a = (GLYPH_A[k / 2] >> (k & 1 ? 0 : 4) & 15) * 17;
                dot(px, gx + i, gy + j, c, a * alpha / 255);
            }
        at += g->adv + track;
    }
    return (at + 8) / 16;
}

static void text_c(rgb_t *px, const wx_font_t *f, int cx, int base, const char *s, rgb_t c) {
    text(px, f, cx - text_w(f, s, 0) / 2, base, s, c, 255, 0);
}

static void text_r(rgb_t *px, const wx_font_t *f, int right, int base, const char *s, rgb_t c, int alpha) {
    text(px, f, right - text_w(f, s, 0), base, s, c, alpha, 0);
}

static void icon(rgb_t *px, int id, int x, int y, int alpha) {
    const wx_icon_t *ic = &ICONS[id];
    for (int j = 0; j < ic->h; j++)
        for (int i = 0; i < ic->w; i++) {
            uint32_t k = ic->at + (uint32_t)(j * ic->w + i);
            uint16_t c = ICON_RGB[k];
            rgb_t rgb = { (uint8_t)((c >> 11) << 3 | c >> 13), (uint8_t)(((c >> 5) & 63) << 2 | (c >> 9 & 3)),
                          (uint8_t)((c & 31) << 3 | (c >> 2 & 7)) };
            dot(px, x + ic->x + i, y + ic->y + j, rgb, ICON_A[k] * alpha / 255);
        }
}

static int kind_icon(int kind, int size) { return IC_SUN_104 + kind * 4 + size; }

static int isqrt(int v) {
    int r = 0;
    while ((r + 1) * (r + 1) <= v) r++;
    return r;
}

/* A box with round corners of radius r and smooth edges; from c0 (left) to c1 (right) */
static void box(rgb_t *px, int x, int y, int w, int h, int r, rgb_t c0, rgb_t c1, int alpha) {
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++) {
            int dx = i < r ? 2 * (r - i) - 1 : i >= w - r ? 2 * (i - w + r) + 1 : 0;
            int dy = j < r ? 2 * (r - j) - 1 : j >= h - r ? 2 * (j - h + r) + 1 : 0;
            int cover = 255;
            if (dx && dy) { /* the distance to the corner's centre, in 1/16 px */
                cover = (r * 16 + 8 - isqrt((dx * dx + dy * dy) * 64)) * 255 / 16;
                if (cover <= 0) continue;
                if (cover > 255) cover = 255;
            }
            int k = w > 1 ? i * 255 / (w - 1) : 0;
            rgb_t c = { (uint8_t)(c0.r + (c1.r - c0.r) * k / 255), (uint8_t)(c0.g + (c1.g - c0.g) * k / 255),
                        (uint8_t)(c0.b + (c1.b - c0.b) * k / 255) };
            dot(px, x + i, y + j, c, cover * alpha / 255);
        }
}

/* The sky: three colours from top to bottom */
static void sky(rgb_t *px, const rgb_t s[3]) {
    const int mid = H * 55 / 100;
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

static const rgb_t SKY_DAY[3] = { { 43, 111, 214 }, { 29, 76, 156 }, { 18, 48, 95 } },
                   SKY_GREY[3] = { { 84, 101, 124 }, { 60, 74, 95 }, { 37, 46, 62 } },
                   SKY_LOW_SUN[3] = { { 74, 62, 142 }, { 168, 82, 79 }, { 107, 47, 63 } },
                   SKY_NIGHT[3] = { { 27, 31, 74 }, { 19, 22, 56 }, { 10, 12, 32 } },
                   SKY_WET_NIGHT[3] = { { 37, 43, 66 }, { 24, 28, 46 }, { 13, 16, 28 } },
                   SKY_STORM[3] = { { 58, 51, 88 }, { 38, 34, 64 }, { 20, 18, 36 } };

static const rgb_t *sky_of(const wx_t *w, int minute) {
    int kind = kind_of(w->code, w->night);
    bool clear = w->code <= 2;
    if (kind == IK_STORM) return SKY_STORM;
    if (clear && (abs(minute - w->sunrise) <= 40 || abs(minute - w->sunset) <= 40)) return SKY_LOW_SUN;
    if (w->night) return clear ? SKY_NIGHT : SKY_WET_NIGHT;
    return clear ? SKY_DAY : SKY_GREY;
}

static void clock_text(int minute, char *out, size_t sz, bool minutes) {
    int h = minute / 60, h12 = h % 12 ? h % 12 : 12;
    if (minutes) snprintf(out, sz, "%d:%02d %s", h12, minute % 60, h < 12 ? "AM" : "PM");
    else snprintf(out, sz, "%d %s", h12, h < 12 ? "AM" : "PM");
}

/* The way out for a finger, and where it counts */
static void back_arrow(rgb_t *px) {
    for (int y = -6; y <= 6; y++)
        for (int x = 0; x < 3; x++) dot(px, 12 + abs(y) + x, 18 + y, WHITE, x == 1 ? 255 : 110);
}

static bool on_arrow(int x, int y) { return x < 56 && y < 44; }

static void top(rgb_t *px, const char *title, const char *clock) {
    char t[44];
    int room = W - 40 - text_w(&F15, clock, 0) - 10;
    snprintf(t, sizeof(t), "%s", title);
    for (size_t n = strlen(t); n && text_w(&F15, t, 0) > room;) { /* whole letters go */
        do n--; while (n && ((uint8_t)t[n] & 0xC0) == 0x80);
        t[n] = '\0';
    }
    back_arrow(px);
    text(px, &F15, 28, 23, t, WHITE, 255, 0);
    text_r(px, &F15, W - 12, 23, clock, (rgb_t){ 215, 227, 244 }, 255);
}

static void page_dots(rgb_t *px, int page) {
    int x = W / 2 - (18 + 2 * 6 + 2 * 7) / 2;
    for (int i = 0; i < PAGES; i++) {
        int w = i == page ? 18 : 6;
        box(px, x, H - 9, w, 6, 3, WHITE, WHITE, i == page ? 255 : 102);
        x += w + 7;
    }
}

/* Open-Meteo's license asks for this wherever its data is shown */
static void credit(rgb_t *px) { text_c(px, &F12, W / 2, H - 15, "Weather data by Open-Meteo.com", SOFT); }

static void tile(rgb_t *px, int x, int id, const char *value, const char *label) {
    box(px, x, 221, 69, 72, 12, WHITE, WHITE, 33);
    icon(px, id, x + 26, 228, 255);
    text_c(px, &F17B, x + 34, 264, value, WHITE);
    text_c(px, &F12, x + 34, 281, label, SOFT);
}

static void draw_now(rgb_t *px, const wx_t *w, const char *clock, long age_min) {
    char s[64];
    top(px, can_draw(&F15, w->place) ? w->place : "Weather", clock);
    snprintf(s, sizeof(s), "%d", w->temp);
    bool wide = strlen(s) > 2;
    const wx_font_t *f = wide ? &F50 : &F66;
    int size = wide ? 84 : 104, tw = text_w(f, s, -48), all = size + 8 + tw + 3 + text_w(&F34, "\xC2\xB0", 0);
    int x = (W - all) / 2, base = wide ? 102 : 108;
    icon(px, kind_icon(kind_of(w->code, w->night), wide ? S84 : S104), x, wide ? 42 : 32, 255);
    x = text(px, f, x + size + 8, base, s, WHITE, 255, -48);
    text(px, &F34, x + 3, base - (wide ? 11 : 22), "\xC2\xB0", WHITE, 255, 0);
    text_c(px, &F20, W / 2, 159, w->text, WHITE);
    if (age_min >= OLD_MIN) {
        if (age_min < 48 * 60) snprintf(s, sizeof(s), "From %ld hours ago", (age_min + 30) / 60);
        else snprintf(s, sizeof(s), "From %ld days ago", age_min / 1440);
    } else {
        snprintf(s, sizeof(s), "Feels like %d\xC2\xB0", w->feels);
    }
    text_c(px, &F14, W / 2, 181, s, age_min >= OLD_MIN ? (rgb_t){ 245, 200, 75 } : SOFT);
    char hi[16], lo[16];
    snprintf(hi, sizeof(hi), "%d\xC2\xB0", w->high);
    snprintf(lo, sizeof(lo), "%d\xC2\xB0", w->low);
    int gap = 22, wide_all = text_w(&F14, "High ", 0) + text_w(&F17B, hi, 0) + gap + text_w(&F14, "Low ", 0) + text_w(&F17B, lo, 0);
    x = text(px, &F14, (W - wide_all) / 2, 207, "High ", SOFT, 255, 0);
    x = text(px, &F17B, x, 207, hi, WHITE, 255, 0);
    x = text(px, &F14, x + gap, 207, "Low ", SOFT, 255, 0);
    text(px, &F17B, x, 207, lo, WHITE, 255, 0);
    snprintf(s, sizeof(s), "%d%%", w->rain);
    tile(px, 10, IC_DROP_17, s, "Rain");
    snprintf(s, sizeof(s), "%d", w->wind);
    tile(px, 86, IC_WIND_17, s, w->metric ? "km/h" : "mph");
    snprintf(s, sizeof(s), "%d%%", w->humidity);
    tile(px, 162, IC_HUM_17, s, "Humidity");
}

/* "Next 6 Hours", less those that passed since the weather was fetched */
static void next_title(rgb_t *px, int n, const char *one, const char *clock) {
    char t[24];
    if (n == 1) snprintf(t, sizeof(t), "Next %s", one);
    else snprintf(t, sizeof(t), "Next %d %ss", n, one);
    top(px, n ? t : "Old Forecast", clock);
    if (n) return;
    text_c(px, &F20, W / 2, 150, "Forecast Too Old", WHITE);
    text_c(px, &F14, W / 2, 175, "The Hub has no newer one", SOFT);
}

/* at, now: minutes since 1970 where the weather is */
static void draw_hours(rgb_t *px, const wx_t *w, const char *clock, long at, long now) {
    long first = at / 1440 * 1440 + w->first_hour * 60;
    if (first < at - 60) first += 1440; /* fetched before midnight, for after it */
    int gone = now < first ? 0 : (int)((now - first) / 60 < HOURS ? (now - first) / 60 : HOURS);
    next_title(px, HOURS - gone, "Hour", clock);
    for (int i = gone; i < HOURS; i++) {
        const hour_t *h = &w->hour[i];
        char s[24];
        int y = 36 + (i - gone) * 43, dim = h->rain < 20 ? 158 : 255;
        box(px, 8, y, W - 16, 40, 10, WHITE, WHITE, 26);
        clock_text((w->first_hour + i) % 24 * 60, s, sizeof(s), false);
        text(px, &F16, 17, y + 26, s, WHITE, 255, 0);
        icon(px, kind_icon(kind_of(h->code, h->night), S34), 75, y + 3, 255);
        snprintf(s, sizeof(s), "%d\xC2\xB0", h->temp);
        text(px, &F20B, 115, y + 27, s, WHITE, 255, 0);
        snprintf(s, sizeof(s), "%d%%", h->rain);
        text_r(px, &F15, W - 17, y + 26, s, WHITE, dim);
        icon(px, IC_DROP_14, W - 17 - text_w(&F15, s, 0) - 17, y + 13, dim);
    }
}

/* days: the day the weather was fetched, since 1970; today: now */
static void draw_days(rgb_t *px, const wx_t *w, const char *clock, long days, long today) {
    static const char *const names[7] = { "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" };
    int gone = (int)(today - days < DAYS ? today - days : DAYS);
    next_title(px, DAYS - gone, "Day", clock);
    if (gone == DAYS) return;
    int min = w->day[gone].low, max = w->day[gone].high;
    for (int i = gone + 1; i < DAYS; i++) {
        if (w->day[i].low < min) min = w->day[i].low;
        if (w->day[i].high > max) max = w->day[i].high;
    }
    for (int i = gone; i < DAYS; i++) {
        const day_t *d = &w->day[i];
        char s[24];
        int y = 36 + (i - gone) * 52, dim = d->rain < 20 ? 158 : 255;
        box(px, 8, y, W - 16, 49, 10, WHITE, WHITE, 26);
        text(px, &F17B, 17, y + 21, names[(days + 4 + 1 + i) % 7], WHITE, 255, 0); /* 1970-01-01 was a Thursday */
        icon(px, IC_DROP_11, 17, y + 28, dim);
        snprintf(s, sizeof(s), "%d%%", d->rain);
        text(px, &F12, 30, y + 38, s, WHITE, dim, 0);
        icon(px, kind_icon(kind_of(d->code, 0), S38), 65, y + 5, 255);
        snprintf(s, sizeof(s), "%d\xC2\xB0", d->low);
        text(px, &F16, 111, y + 30, s, SOFT, 255, 0);
        int x = 147, bw = 33, span = max > min ? max - min : 1;
        int from = (d->low - min) * (bw - 6) / span, to = 6 + (d->high - min) * (bw - 6) / span;
        box(px, x, y + 22, bw, 6, 3, WHITE, WHITE, 46);
        box(px, x + from, y + 22, to - from, 6, 3, (rgb_t){ 124, 203, 250 }, (rgb_t){ 245, 200, 75 }, 255);
        snprintf(s, sizeof(s), "%d\xC2\xB0", d->high);
        text_r(px, &F17B, W - 17, y + 31, s, WHITE, 255);
    }
}

/* ---- the app ---- */

static uint16_t s_page[PAGES][W * H];
static wx_t s_wx;
static char s_note[2][40] = { "Asking the Hub", "" }; /* shown until there is weather */

/* Minutes since 1970 where the weather is. A remote whose clock was never set shows the weather's own time. */
static long local_min(const wx_t *w) {
    long now = (long)(time(NULL) / 60);
    if (now < w->at_min) now = w->at_min;
    return now + w->offset;
}

static void draw_pages(void) {
    static rgb_t px[W * H];
    if (!s_wx.ok) {
        sky(px, SKY_NIGHT);
        back_arrow(px);
        icon(px, kind_icon(IK_CLOUD, S104), (W - 104) / 2, 70, 255);
        text_c(px, &F20, W / 2, 205, s_note[0], WHITE);
        text_c(px, &F14, W / 2, 230, s_note[1], SOFT);
        to_screen(s_page[0], px);
        return;
    }
    long now = local_min(&s_wx);
    char clock[16];
    clock_text((int)(now % 1440), clock, sizeof(clock), true);
    const rgb_t *s = sky_of(&s_wx, (int)(now % 1440));
    for (int i = 0; i < PAGES; i++) {
        sky(px, s);
        if (i == 0) draw_now(px, &s_wx, clock, now - s_wx.offset - s_wx.at_min);
        else if (i == 1) draw_hours(px, &s_wx, clock, s_wx.at_min + s_wx.offset, now);
        else draw_days(px, &s_wx, clock, (s_wx.at_min + s_wx.offset) / 1440, now / 1440);
        credit(px);
        page_dots(px, i);
        to_screen(s_page[i], px);
    }
}

/* The pages side by side, seen from pos (px from the first one's left edge) */
static void compose(uint16_t *px, int pos) {
    int max = (PAGES - 1) * W;
    pos = pos < 0 ? 0 : pos > max ? max : pos;
    int p = pos / W, off = pos % W;
    for (int y = 0; y < H; y++) {
        memcpy(px + y * W, s_page[p] + y * W + off, (size_t)(W - off) * 2);
        if (off) memcpy(px + y * W + W - off, s_page[p + 1] + y * W, (size_t)off * 2);
    }
}

static void note(const char *a, const char *b) {
    snprintf(s_note[0], sizeof(s_note[0]), "%s", a);
    snprintf(s_note[1], sizeof(s_note[1]), "%s", b);
}

/* Which way a finger went: 1 on, -1 back, 0 neither (a tap, up or down) */
static int swiped(const hng_event_t *ev, int page) {
    if (ev->x0 < 0) {
        /* Older remote software tells only where the finger left the screen. The first page has one way to go,
         * and so has the last; between them a finger that leaves on the left was swiping to the next one */
        return !s_wx.ok ? 0 : page == 0 ? 1 : page == PAGES - 1 || ev->x >= W / 2 ? -1 : 1;
    }
    int dx = ev->x - ev->x0, dy = ev->y - ev->y0;
    return abs(dx) < SWIPE || abs(dx) * 2 < abs(dy) * 3 ? 0 : dx < 0 ? 1 : -1;
}

/* first, twice that and so on, up to max */
static int longer(int times, int first, int max) {
    while (times-- > 0 && first < max) first *= 2;
    return first < max ? first : max;
}

int main(int argc, char **argv) {
    if (hng_check(argc, argv)) return 0;
    static hng_app_t app;
    if (hng_open(&app) != 0 || !app.canvas) return 1;
    bool is_page = hng_is_page(&app); /* one of the remote's main pages: past the first or last page it goes on to them */
    int leave = HNG_EXIT_BACK;
    char last_id[64] = "";
    kept(&s_wx, last_id);
    enum { LIST, FOLLOW, REFRESH, WAIT } step = LIST; /* WAIT: for the event */
    int page = 0, pos = 0, asked = 0, tries = 0, none = 0, refused = 0; /* the last two: times in a row */
    uint64_t next_ask = 0, asked_at = 0, shown_at = 0;
    long shown_min = -1;
    bool redraw = true, dirty = true, held = false, came = false; /* came: the weather, since the last refresh was asked */
    for (;;) {
        uint64_t now = hng_now_ms();
        if (step == WAIT && now - asked_at > EVENT_MS) {
            step = REFRESH;
            next_ask = now;
            if (++tries >= TRIES) {
                tries = 0;
                if (!next_device()) { /* the Hub tells of changes only: still no weather is no event */
                    step = FOLLOW;
                    next_ask = now + longer(none++, NONE_MS, ROUND_MS);
                    note("No Weather Yet", "The Hub is fetching it");
                    redraw = true;
                }
            }
        }
        if (asked && now - asked_at > ANSWER_MS) {
            tries = 0;
            asked = 0;
            step = LIST;
            next_ask = now + RETRY_MS;
            note("No Answer Yet", "The Hub is out of reach");
            redraw = true;
        }
        if (!asked && step != WAIT && now >= next_ask) {
            char args[128];
            snprintf(args, sizeof(args), "{\"deviceId\":\"%s\",\"command\":\"Refresh\"}", device());
            asked = step == LIST     ? hng_hub_call(&app, "devices.list", NULL)
                    : step == FOLLOW ? hng_hub_call(&app, "events.subscribe", "{\"events\":[\"device_state\"]}")
                                     : hng_hub_call(&app, "devices.command", args);
            if (asked < 0) asked = 0;
            asked_at = now;
            next_ask = now + RETRY_MS;
        }
        if ((long)(time(NULL) / 60) != shown_min) {
            shown_min = (long)(time(NULL) / 60);
            redraw = true;
        }
        if (redraw) {
            draw_pages();
            redraw = false;
            dirty = true;
        }
        int target = s_wx.ok ? page * W : 0;
        if (pos != target) {
            int step = (target - pos) / 3;
            pos = abs(target - pos) < 4 ? target : pos + step;
            dirty = true;
        }
        /* One frame at a time: remote_ui draws only the newest one, and never gives back the buffer of a
         * frame it passed over. One not given back for FRAME_MS never will be: it is sent again. */
        if ((app.busy[0] || app.busy[1]) && now - shown_at > FRAME_MS) {
            app.busy[0] = app.busy[1] = false;
            dirty = true;
        }
        uint16_t *px = dirty && !app.busy[0] && !app.busy[1] ? hng_canvas(&app) : NULL;
        if (px) {
            compose(px, pos);
            hng_present(&app);
            shown_at = now;
            dirty = false;
        }
        int by = 0;
        hng_event_t ev;
        int r = hng_poll(&app, &ev, pos != target ? 15 : dirty ? 20 : 500);
        if (r < 0 || ev.type == HNG_EV_STOP) break;
        if (ev.type == HNG_EV_RESUME) {
            asked = tries = none = refused = 0;
            next_ask = 0;
            step = LIST;
            redraw = true;
        } else if (ev.type == HNG_EV_KEY && ev.action == HNG_KEY_PRESS && ev.code == 412) {
            break; /* the Elite's Back button is KEY_PREVIOUS, for remote_ui a channel key: it leaves no app */
        } else if (ev.type == HNG_EV_TOUCH && ev.action == HNG_TOUCH_UP && on_arrow(ev.x, ev.y) &&
                   (ev.x0 < 0 || on_arrow(ev.x0, ev.y0))) {
            break;
        } else if (ev.type == HNG_EV_KEY && ev.action != HNG_KEY_RELEASE) {
            if (ev.code == 106 || ev.code == 403) by = 1;
            else if (ev.code == 105 || ev.code == 402) by = -1;
            else if ((ev.code == 28 || ev.code == 352) && ev.action == HNG_KEY_PRESS && s_wx.ok) page = (page + 1) % PAGES;
            held = ev.action == HNG_KEY_REPEAT;
        } else if (ev.type == HNG_EV_TOUCH && ev.action == HNG_TOUCH_UP) {
            by = swiped(&ev, page);
            held = false;
        } else if (ev.type == HNG_EV_HUB && strstr(ev.json, "\"event\":\"device_state\"")) {
            int got = from_event(ev.json, &s_wx);
            if (got < 0) continue;
            if (!got) note("No Weather Yet", "The Hub is fetching it");
            came = got;
            if (got) {
                tries = none = refused = 0;
                keep(&s_wx);
            }
            if (step == WAIT) {
                bool other = !got && next_device();
                step = other ? REFRESH : FOLLOW;
                next_ask = hng_now_ms() + (got ? ROUND_MS : other ? 0 : longer(none++, NONE_MS, ROUND_MS));
            }
            redraw = true;
        } else if (ev.type == HNG_EV_HUB && asked && hng_json_num(ev.json, "id", -1) == asked) {
            asked = 0;
            if (!hng_json_ok(ev.json)) {
                char err[80] = "";
                long code = hng_json_num(ev.json, "code", 0);
                hng_json_str(ev.json, "error", err, sizeof(err));
                printf("[-] the Hub answered %ld: %s\n", code, err);
                fflush(stdout);
                snprintf(err, sizeof(err), "The Hub refused (%ld)", code);
                note("No Weather Yet", code == 403 ? "Accept this app's permission" : err);
                next_ask = 0;
                if (step == LIST && code == 413) { /* too many devices for one answer: the weather's next event tells which it is */
                    note("Too Many Devices", "The weather can take 15 minutes");
                    s_ids_n = 0;
                    s_any = true;
                    if (!s_known[0]) strcpy(s_known, last_id);
                    step = FOLLOW;
                } else if (step != REFRESH || code == 403 || !next_device()) {
                    step = LIST;
                    next_ask = hng_now_ms() + longer(refused++, RETRY_MS, REFUSED_MAX_MS);
                }
            } else if (step == LIST && (find_devices(ev.json), !s_ids_n)) {
                note("No Weather Yet", "Add Weather to the Hub first");
                next_ask = hng_now_ms() + longer(refused++, RETRY_MS, REFUSED_MAX_MS);
            } else if (step == FOLLOW && !device()[0]) {
                next_ask = hng_now_ms() + ROUND_MS;
            } else if (step == REFRESH && came) { /* the event overtook this answer */
                step = FOLLOW;
                next_ask = hng_now_ms() + ROUND_MS;
            } else {
                step++;
                came = false;
                next_ask = 0;
                asked_at = hng_now_ms();
            }
            redraw = true;
        }
        if (by) {
            int last = s_wx.ok ? PAGES - 1 : 0;
            if (page + by >= 0 && page + by <= last) {
                page += by;
            } else if (is_page && !held) { /* a key held down stops at the end */
                leave = by > 0 ? HNG_EXIT_NEXT : HNG_EXIT_BACK;
                break;
            }
        }
    }
    hng_close_to(&app, leave);
    return 0;
}
