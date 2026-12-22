/* Host checks of the Doom platform layer: keys, drawing and finding the IWAD.
 * ./build.sh host-test builds it with the doomgeneric headers. */
#include "../src/doomgeneric_hng.c"

#include <stdio.h>
#include <unistd.h>

/* what the engine would give */
pixel_t *DG_ScreenBuffer;
int key_nextweapon, key_prevweapon;
void doomgeneric_Create(int argc, char **argv) { (void)argc; (void)argv; }
void doomgeneric_Tick(void) {}

static int failed;
#define CHECK(c, what) do { if (c) printf("  PASS %s\n", what); else { printf("  FAIL %s\n", what); failed++; } } while (0)

static int keys(int code, int turned, unsigned char *a, unsigned char *b) {
    unsigned char k[2] = { 0, 0 };
    int n = hng_doom_keys(code, turned, k);
    *a = k[0];
    *b = k[1];
    return n;
}

static void touch(const char *path, size_t size) {
    FILE *f = fopen(path, "wb");
    for (size_t i = 0; i < size; i++) fputc(i < 4 ? "IWAD"[i] : 0, f);
    fclose(f);
}

int main(void) {
    unsigned char a, b;
    CHECK(keys(103, 0, &a, &b) == 1 && a == KEY_UPARROW, "up moves forward");
    CHECK(keys(105, 0, &a, &b) == 1 && a == KEY_LEFTARROW, "left turns left");
    CHECK(keys(106, 1, &a, &b) == 1 && a == KEY_UPARROW, "turned: right (the picture's top) moves forward");
    CHECK(keys(103, 1, &a, &b) == 1 && a == KEY_LEFTARROW, "turned: up turns left");
    CHECK(keys(108, 1, &a, &b) == 1 && a == KEY_RIGHTARROW, "turned: down turns right");
    CHECK(keys(28, 0, &a, &b) == 2 && a == KEY_FIRE && b == KEY_ENTER, "OK fires and selects");
    CHECK(keys(158, 0, &a, &b) == 1 && a == KEY_ESCAPE, "Back opens the menu");
    CHECK(keys(207, 0, &a, &b) == 1 && a == KEY_USE, "Play uses");
    CHECK(keys(168, 0, &a, &b) == 1 && a == KEY_STRAFE_L && keys(159, 0, &a, &b) == 1 && a == KEY_STRAFE_R,
          "Rewind and Forward strafe");
    CHECK(keys(402, 0, &a, &b) == 1 && a == ']' && keys(403, 0, &a, &b) == 1 && a == '[', "Channel changes weapon");
    CHECK(keys(2, 0, &a, &b) == 1 && a == '1' && keys(8, 0, &a, &b) == 1 && a == '7', "digits pick a weapon");
    CHECK(keys(514, 0, &a, &b) == 1 && a == '2', "the number pad's digits too");
    CHECK(keys(399, 0, &a, &b) == 1 && a == 'y' && keys(398, 0, &a, &b) == 1 && a == 'n', "Green yes, Red no");
    CHECK(keys(115, 0, &a, &b) == 0, "volume is not the game's");

    DG_Init();
    CHECK(key_nextweapon == ']' && key_prevweapon == '[', "the weapon keys are bound");

    /* drawing: one red pixel at the frame's top left, one blue at its bottom right */
    static uint32_t frame[320 * 200];
    static uint16_t canvas[HNG_SCREEN_W * HNG_SCREEN_H];
    frame[0] = 0x00FF0000;
    frame[199 * 320 + 319] = 0x000000FF;
    hng_doom_blit(frame, canvas, 0);
    int top = (HNG_SCREEN_H - 150) / 2;
    CHECK(canvas[top * HNG_SCREEN_W] == 0xF800, "upright: the top left is drawn at the picture's top left, red");
    CHECK(canvas[(top + 149) * HNG_SCREEN_W + 239] == 0x001F, "upright: the bottom right at 3/4 scale, blue");
    memset(canvas, 0, sizeof(canvas));
    hng_doom_blit(frame, canvas, 1);
    int left = (HNG_SCREEN_W - 200) / 2;
    CHECK(canvas[0 * HNG_SCREEN_W + left + 199] == 0xF800, "turned: the frame's top left at the screen's top right");
    CHECK(canvas[319 * HNG_SCREEN_W + left] == 0x001F, "turned: its bottom right at the screen's bottom left");

    /* the IWAD */
    char dir[] = "/tmp/hng_doom_testXXXXXX";
    if (!mkdtemp(dir)) return 1;
    char p[300];
    CHECK(hng_doom_find_iwad(dir) == NULL, "no IWAD: none");
    snprintf(p, sizeof(p), "%s/DOOM.WAD", dir);
    touch(p, 64);
    char *found = hng_doom_find_iwad(dir);
    CHECK(found && strcmp(found, p) == 0, "DOOM.WAD in capitals is found");
    free(found);
    char p2[300];
    snprintf(p2, sizeof(p2), "%s/doom2.wad", dir);
    touch(p2, 64);
    found = hng_doom_find_iwad(dir);
    CHECK(found && strcmp(found, p2) == 0, "doom2.wad comes first");
    free(found);
    touch(p2, 4);
    found = hng_doom_find_iwad(dir);
    CHECK(found && strcmp(found, p) == 0, "an empty file is passed over");
    free(found);
    unlink(p);
    unlink(p2);
    rmdir(dir);

    if (failed) { printf("[-] %d check(s) failed\n", failed); return 1; }
    printf("[+] doom: all passed\n");
    return 0;
}
