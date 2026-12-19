/* The PC preview: runs the game with a bot at the controls and writes chosen frames as PPM,
 * scaled to the Q2's 375 x 320 view. Usage: host OUTDIR */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "game.h"
static char *dir;
static void shot(const char *name) {
    const unsigned *c = game_render();
    char path[512];
    snprintf(path, sizeof path, "%s/%s.ppm", dir, name);
    FILE *f = fopen(path, "wb");
    fprintf(f, "P6\n375 320\n255\n");
    for (int y = 0; y < 320; ++y)
        for (int x = 0; x < 375; ++x) {
            unsigned p = GAME_PX(c, x, y);
            unsigned char rgb[3] = { p >> 16, p >> 8, p };
            fwrite(rgb, 1, 3, f);
        }
    fclose(f);
}
static void run(int n, int bot) {
    for (int i = 0; i < n; ++i) {
        if (bot) game_bot();
        game_step();
        game_render();
    }
}
int main(int argc, char **argv) {
    dir = argc > 1 ? argv[1] : ".";
    game_save_t s = { SAVE_MAGIC, 0, 1, 0, 0 };
    /* 1. a first run, with the bot playing: how far does it get? */
    game_init(0, 12345);
    run(30, 0);
    shot("title-first");
    game_input("k d 218"); game_input("k u 218");
    run(40, 1);
    shot("start");
    int best = 0, frames = 0, shots = 0;
    while (game_state_id() != 5 && frames < 60 * 60 * 20) {
        game_bot(); game_step(); ++frames;
        if (game_score() > best) best = game_score();
        if (!shots && game_score() == 5) { run(40, 1); game_render(); shot("play-early"); shots = 1; }
        if (shots == 1 && game_score() == 101) { run(5, 1); shot("level-up"); shots = 2; }
    }
    printf("bot run: floor %d after %d frames (state %d)\n", game_score(), frames, game_state_id());
    { static const int at[8] = { 6, 12, 22, 40, 52, 56, 64, 90 }; int prev = 1;
      for (int i = 0; i < 8; ++i) { run(at[i] - prev, 0); prev = at[i]; char n[16]; snprintf(n, sizeof n, "eat-%d", at[i]); shot(n); } }
    run(40, 0); shot("over");
    const game_save_t *sv = game_save(&frames);
    printf("save: best %u seen %u sel %u dirty %d\n", sv->best, sv->seen, sv->sel, frames);
    /* 2. the bar's stages and the shadow, mid-game */
    static const int floors[3] = { 18, 45, 73 };
    for (int k = 0; k < 3; ++k) {
        game_init(&s, 99 + k);
        run(25, 0);
        game_input("k d 218"); game_input("k u 218");
        run(200, 1);
        game_cheat_score(floors[k]);
        for (int i = 0; i < 400 && game_state_id() == 2; ++i) {
            game_bot(); game_step();
            if (i > 40 && game_score() > floors[k]) { run(100 + 12 * k, 1); break; }
        }
        char name[32]; snprintf(name, sizeof name, "bar-%d", floors[k]);
        shot(name);
    }
    /* 3. the title once hero 2 is unlocked */
    game_save_t s2 = { SAVE_MAGIC, 112, 1, 0, 0 };
    s2.check = s2.magic ^ s2.best * 2654435761u ^ s2.seen * 40503u ^ s2.sel * 97u ^ 0x5a17u;
    game_init(&s2, 7);
    run(30, 0);
    shot("title-unlocked");
    game_input("w -60");
    run(5, 0);
    shot("title-locked");
    /* 4. pause */
    game_init(&s2, 8);
    run(25, 0);
    game_input("k d 218"); game_input("k u 218"); run(30, 1);
    run(150, 1);
    game_input("k d 218");
    run(2, 0);
    shot("paused");
    return 0;
}
