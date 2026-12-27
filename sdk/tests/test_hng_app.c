/* The app SDK (sdk/hng_app.h) against a stand-in for remote_ui on a SOCK_SEQPACKET pair, as
 * remote_ui starts an app: the hello, the start message, keys, touches, Hub answers and view
 * events, pause, resume and stop, the two canvas buffers, gateway calls, the heartbeat, a
 * remote_ui that is gone, and the small JSON helpers.
 *
 *   cc -Wall -Wextra -O2 -I.. -o /tmp/test_hng_app test_hng_app.c && /tmp/test_hng_app */
#include "hng_app.h"

#include <stdio.h>
#include <stdlib.h>
#include <sys/mman.h>
#include <unistd.h>

static int failed;
#define CHECK(c, what) do { if (c) printf("  PASS %s\n", what); else { printf("  FAIL %s (line %d)\n", what, __LINE__); failed++; } } while (0)

static int ui; /* remote_ui's end */

static void ui_send(const uint8_t *m, size_t n) {
    if (send(ui, m, n, 0) != (ssize_t)n) { perror("send"); exit(2); }
}

/* The next message the app sent (0 when none within ms), its bytes in m */
static ssize_t ui_recv(uint8_t *m, size_t sz, int ms) {
    struct pollfd p = { ui, POLLIN, 0 };
    if (poll(&p, 1, ms) <= 0) return 0;
    return recv(ui, m, sz, 0);
}

int main(void) {
    int sv[2];
    if (socketpair(AF_UNIX, SOCK_SEQPACKET, 0, sv) != 0) { perror("socketpair"); return 2; }
    ui = sv[0];
    /* the canvas as remote_ui passes it: a shared file */
    char canvas_path[] = "/tmp/hng_canvas_XXXXXX";
    int cfd = mkstemp(canvas_path);
    if (cfd < 0 || ftruncate(cfd, HNG_CANVAS_BYTES) != 0) { perror("canvas"); return 2; }
    unlink(canvas_path);
    char fdtxt[16], cfdtxt[16];
    snprintf(fdtxt, sizeof(fdtxt), "%d", sv[1]);
    snprintf(cfdtxt, sizeof(cfdtxt), "%d", cfd);
    setenv("HNG_APP_FD", fdtxt, 1);
    setenv("HNG_CANVAS_FD", cfdtxt, 1);
    setenv("HNG_APP_ID", "snake", 1);
    setenv("HNG_DATA_DIR", "/data/plugin-data/snake", 1);
    setenv("HNG_LANG", "nl", 1);
    setenv("HNG_ENTRY", "apps", 1);

    char *argv_check[] = { "app", "--check", NULL }, *argv_run[] = { "app", NULL };
    CHECK(hng_check(2, argv_check) && !hng_check(1, argv_run), "--check is told apart");

    hng_app_t a;
    uint8_t m[HNG_MSG_MAX + 1];
    hng_event_t ev;
    CHECK(hng_open(&a) == 0, "it opens");
    CHECK(a.fd == sv[1] && a.canvas && strcmp(a.id, "snake") == 0 && strcmp(a.lang, "nl") == 0 &&
              strcmp(a.data_dir, "/data/plugin-data/snake") == 0 && strcmp(a.entry, "apps") == 0,
          "the environment remote_ui gives");
    CHECK(ui_recv(m, sizeof(m), 500) == 2 && m[0] == HNG_APP_HELLO && m[1] == HNG_APP_PROTO, "the hello comes first");

    /* the start message: size and direction, no event */
    uint8_t start[8] = { HNG_UI_START, HNG_APP_PROTO, 240, 0, 64, 1, 1, 1 };
    ui_send(start, sizeof(start));
    CHECK(hng_poll(&a, &ev, 100) == 0 && a.width == 240 && a.height == 320 && a.rtl, "the start message: size and right to left");

    /* a key, a touch */
    uint8_t key[6] = { HNG_UI_KEY, HNG_KEY_PRESS, 103, 0, 0x34, 0x12 };
    ui_send(key, sizeof(key));
    CHECK(hng_poll(&a, &ev, 500) == 1 && ev.type == HNG_EV_KEY && ev.action == HNG_KEY_PRESS && ev.code == 103 &&
              ev.rf == 0x1234, "a key: action, Linux code, Harmony code");
    uint8_t touch[6] = { HNG_UI_TOUCH, HNG_TOUCH_DOWN, 0x2C, 0x01, 200, 0 };
    ui_send(touch, sizeof(touch));
    CHECK(hng_poll(&a, &ev, 500) == 1 && ev.type == HNG_EV_TOUCH && ev.action == HNG_TOUCH_DOWN && ev.x == 300 &&
              ev.y == 200 && ev.x0 == -1 && ev.y0 == -1, "a touch: action and position");
    uint8_t lift[10] = { HNG_UI_TOUCH, HNG_TOUCH_UP, 10, 0, 20, 0, 0xE6, 0, 0x2D, 0x01 };
    ui_send(lift, sizeof(lift));
    CHECK(hng_poll(&a, &ev, 500) == 1 && ev.type == HNG_EV_TOUCH && ev.action == HNG_TOUCH_UP && ev.x == 10 &&
              ev.y == 20 && ev.x0 == 230 && ev.y0 == 301, "a lift also tells where the finger went down");
    uint8_t shortkey[3] = { HNG_UI_KEY, HNG_KEY_PRESS, 103 };
    ui_send(shortkey, sizeof(shortkey));
    CHECK(hng_poll(&a, &ev, 100) == 0, "a cut message is no event");

    /* a gateway call and its answer */
    int id = hng_hub_call(&a, "devices.list", NULL);
    ssize_t n = ui_recv(m, sizeof(m) - 1, 500);
    m[n > 0 ? n : 0] = 0;
    CHECK(id == 1 && n > 1 && m[0] == HNG_APP_HUB && strcmp((char *)m + 1, "{\"id\":1,\"call\":\"devices.list\",\"args\":{}}") == 0,
          "a gateway call: its id, the call and empty args");
    CHECK(hng_hub_call(&a, "bt.pair", "{\"slot\":1}") == 2 && ui_recv(m, sizeof(m), 500) > 0 &&
              strstr((char *)m + 1, "\"args\":{\"slot\":1}"), "the next call has the next id and its args");
    const char *ans = "\x84{\"id\":1,\"ok\":true,\"name\":\"TV \\\"big\\\"\",\"count\":42}";
    ui_send((const uint8_t *)ans, strlen(ans));
    CHECK(hng_poll(&a, &ev, 500) == 1 && ev.type == HNG_EV_HUB && ev.len == strlen(ans) - 1 && ev.json[ev.len] == 0,
          "a Hub answer: its JSON, ended");
    char name[16];
    CHECK(hng_json_ok(ev.json) && hng_json_num(ev.json, "id", -1) == 1 && hng_json_num(ev.json, "count", 0) == 42 &&
              hng_json_num(ev.json, "missing", 7) == 7, "the JSON helpers: ok and numbers");
    CHECK(hng_json_str(ev.json, "name", name, sizeof(name)) && strcmp(name, "TV \"big\"") == 0, "a string with quotes");
    CHECK(hng_json_str(ev.json, "name", name, 4) && strcmp(name, "TV ") == 0, "a string cut to the room given");
    CHECK(!hng_json_str(ev.json, "nothing", name, sizeof(name)), "a missing string");
    const char *view = "\x89{\"event\":\"select\",\"id\":\"pair\"}";
    ui_send((const uint8_t *)view, strlen(view));
    CHECK(hng_poll(&a, &ev, 500) == 1 && ev.type == HNG_EV_VIEW && hng_json_str(ev.json, "id", name, sizeof(name)) &&
              strcmp(name, "pair") == 0, "a view event");
    CHECK(hng_view(&a, "{\"title\":\"Pair\"}") == 0 && ui_recv(m, sizeof(m), 500) == 17 && m[0] == HNG_APP_VIEW,
          "a view is sent");

    /* the two canvas buffers */
    uint16_t *px = hng_canvas(&a);
    CHECK(px == a.canvas, "the first frame is drawn in buffer 0");
    hng_fill(px, -10, -10, 20, 20, HNG_RGB(255, 0, 0));
    CHECK(px[0] == 0xF800 && px[9 * HNG_SCREEN_W + 9] == 0xF800 && px[10] == 0, "a fill is clipped at the edge");
    hng_fill(px, 230, 310, 50, 50, 0x07E0);
    CHECK(px[HNG_SCREEN_W * HNG_SCREEN_H - 1] == 0x07E0, "and at the far edge");
    CHECK(hng_present(&a) == 0 && ui_recv(m, sizeof(m), 500) == 2 && m[0] == HNG_APP_FRAME && m[1] == 0, "buffer 0 is shown");
    uint16_t *px1 = hng_canvas(&a);
    CHECK(px1 == a.canvas + HNG_SCREEN_W * HNG_SCREEN_H, "the next frame goes to buffer 1");
    CHECK(hng_present(&a) == 0 && ui_recv(m, sizeof(m), 500) == 2 && m[1] == 1, "buffer 1 is shown");
    CHECK(hng_canvas(&a) == NULL && hng_present(&a) == -1, "while remote_ui copies both, there is none to draw in");
    uint8_t done0[2] = { HNG_UI_FRAME_DONE, 0 };
    ui_send(done0, sizeof(done0));
    CHECK(hng_poll(&a, &ev, 100) == 0 && hng_canvas(&a) == a.canvas, "once copied, buffer 0 is free again");
    uint8_t bad[2] = { HNG_UI_FRAME_DONE, 9 };
    ui_send(bad, sizeof(bad));
    CHECK(hng_poll(&a, &ev, 100) == 0, "an unknown buffer number is ignored");

    /* pause, resume, stop */
    uint8_t pause = HNG_UI_PAUSE, resume = HNG_UI_RESUME, stop = HNG_UI_STOP;
    hng_present(&a);
    ui_recv(m, sizeof(m), 500);
    ui_send(&pause, 1);
    CHECK(hng_poll(&a, &ev, 500) == 1 && ev.type == HNG_EV_PAUSE, "pause");
    ui_send(&resume, 1);
    CHECK(hng_poll(&a, &ev, 500) == 1 && ev.type == HNG_EV_RESUME && !a.busy[0] && !a.busy[1],
          "resume: both buffers are free (remote_ui drew its own screen)");
    uint8_t unknown = 0xEE;
    ui_send(&unknown, 1);
    CHECK(hng_poll(&a, &ev, 100) == 0, "an unknown message is no event");
    ui_send(&stop, 1);
    CHECK(hng_poll(&a, &ev, 500) == 1 && ev.type == HNG_EV_STOP, "stop");

    /* the heartbeat: a poll with nothing to read keeps the app known to be alive */
    while (ui_recv(m, sizeof(m), 0) > 0) {}
    uint64_t t0 = hng_now_ms();
    int pings = 0;
    while (hng_now_ms() - t0 < 2300) {
        hng_poll(&a, &ev, 200);
        while ((n = ui_recv(m, sizeof(m), 0)) > 0) pings += m[0] == HNG_APP_PING;
    }
    CHECK(pings >= 2 && pings <= 3, "a ping about every second while idle");

    /* messages too long or empty are not sent */
    CHECK(hng_send(&a, m, 0) == -1 && hng_send(&a, m, HNG_MSG_MAX + 1) == -1, "an empty or too long message is not sent");
    char big[HNG_MSG_MAX + 8];
    memset(big, 'x', sizeof(big) - 1);
    big[sizeof(big) - 1] = 0;
    CHECK(hng_view(&a, big) == -1, "a view larger than a message is refused");

    /* the end */
    hng_close(&a);
    CHECK(ui_recv(m, sizeof(m), 500) == 1 && m[0] == HNG_APP_EXIT && a.canvas == NULL, "close says exit and unmaps");
    close(ui);
    CHECK(hng_poll(&a, &ev, 300) == -1, "remote_ui gone: -1");

    if (failed) {
        printf("[-] hng_app: %d check(s) failed\n", failed);
        return 1;
    }
    printf("[+] hng_app: all passed\n");
    return 0;
}
