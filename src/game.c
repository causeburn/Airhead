/* Airhead! - the game: everything but the device.
 *
 * The bounce, the platforms and the levels follow OBONO's Hopper for Arduboy (MIT,
 * https://github.com/obono/ArduboyWorks/tree/master/hopper), in its own units: a platform's x and y
 * are 1/256 of an Arduboy pixel, z is its depth below the hero (0 = where the hero lands), and the
 * hero's jump counter is how far everything moves in z each frame. Here one Arduboy pixel is
 * F canvas pixels, and the 188 x 160 canvas is shown doubled on the Q2's 375 x 320 screen.
 *
 * Airhead! adds the monster at the bottom of the shaft, the heroes and their unlocks, the shadow,
 * the lightning bar and the Q2's controls. */
#include "game.h"
#include "assets.h"
#include "speaker.h"

#define F 2                 /* canvas pixels per Arduboy pixel */
#define CX 94               /* the shaft's centre: the monster's mouth */
#define CY 80
#define FLOORS_MANAGE 10
#define FLOORS_LEVEL 100
#define FLOOR_Z_MAX 4096
#define CHIPS 64
#define CHIP_ZRANGE 1024
#define UNLOCK_EVERY 100

enum { FL_NONE, FL_NORMAL, FL_MOVE, FL_VANISH, FL_SMALL, FL_GOAL, FL_HAZARD };
enum { S_TITLE, S_START, S_GAME, S_CLEAR, S_PAUSE, S_EATEN, S_OVER };

typedef struct { int type, pos, x, y, z, vx, vy, size, size_back; } floor_t;
typedef struct { int x, y; } chip_t;

static game_save_t sv;
static int save_dirty;

static int state, paused_from, frames, counter, ignore_cnt;
static int score, level, new_best, new_hero;
static int blink_t, blink_wait = 150, eye_look = 16; /* the monster's eyes */
static int rate_fps, rate_work; /* the device's pace, for the pause screen */
/* look and feel: the last landing (puff, flash, dip, squash), the floor counter's pop, the monster's lick,
 * dust drifting up the shaft, the title's slide */
static int land_t, land_idx = -1, land_px, land_py, pop_t, pop_big, lick_t, shown_score, title_slide;
#define DUST 40
static struct { int x, y, v, b; } dust[DUST]; /* x, y in 1/16 screen px */
static int player_x, player_y, player_jump, fall_acc;
static floor_t fl[FLOORS_MANAGE];
static int first, last, next_idx; /* next_idx: the platform the hero lands on next */
/* the black floor: from floor 200, once in each 50 floors, a small black platform beside a real one.
 * Landing on it is death. hazard_at: the floor number it comes with in this 50 (0: none due). */
static floor_t hazard;
static int hazard_with, hazard_at, hazard_block = -1;
static int types[8], ntypes;
static floor_t *blur;
static chip_t chips[CHIPS];
static int chip_base_z;
static int banner;          /* frames left of LEVEL UP */
static int best_t, best_done; /* frames left of the mid-run NEW BEST!, and whether this run had it */
static int sel; /* the title screen's hero */
static int hero;             /* the hero playing */
static int quit_asked;

/* input, as the device hands it */
static int touch_acc_x, touch_acc_y, held_up, held_down, held_left, held_right;
static int vel_x, vel_y; /* the hero's steering speed, eased */
static int touch_on, touch_x, touch_y, touch_x0, touch_y0, touch_moved;

/* ---- small maths ---- */
static unsigned rng = 0x2545f491u;
static unsigned rnd(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static int rnd_n(int n) { return (int)(rnd() % (unsigned)n); }
static int rnd16(void) { return (int)(short)((rnd() >> 17) * 2); } /* Arduino's rand() * 2, as int16 */
static int iabs(int v) { return v < 0 ? -v : v; }
static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static int sin256[256]; /* sin of k/256 turns, times 1024 */
static void make_sin(void) {
    for (int k = 0; k < 256; ++k) {
        float t = (float)k / 256.0f * 6.2831853f, s = 0;
        int neg = 0;
        if (t > 3.1415927f) t -= 3.1415927f, neg = 1;
        if (t > 1.5707963f) t = 3.1415927f - t;
        float t2 = t * t;
        s = t * (1 - t2 / 6 * (1 - t2 / 20 * (1 - t2 / 42 * (1 - t2 / 72))));
        sin256[k] = (int)(s * 1024 + (s >= 0 ? 0.5f : -0.5f)) * (neg ? -1 : 1);
    }
}
#define COS256(k) sin256[((k) + 64) & 255]

/* ---- drawing on the canvas ----
 * The canvas is the screen's full 376 x 320 (the last column is cut). Layout is planned on a
 * 188 x 160 grid, so by default coordinates are doubled and each point is a 2 x 2 block, the
 * chunky retro look. With 'fine' set, coordinates are the screen's own pixels: moving things
 * (the hero, platforms, shadow, speed lines) are drawn that way so they glide a pixel at a time. */
/* Stored turned clockwise, as the Q2's portrait panel wants it: view (x, y) is canvas[x * FH + FH-1-y],
 * so the device copies it to the screen a whole row at a time. Pixels keep alpha 0xff (the panel honours it). */
static unsigned canvas[FW * FH];
#define AT(x, y) canvas[(x) * FH + (FH - 1 - (y))]
#define OPAQUE 0xff000000u
static int fine;
/* c over d at a/255, both channels of a pair at once, the /255 by shifts */
static unsigned mix(unsigned c, unsigned d, int a) {
    unsigned rb = (c & 0xff00ff) * (unsigned)a + (d & 0xff00ff) * (unsigned)(255 - a);
    unsigned g = (c & 0xff00) * (unsigned)a + (d & 0xff00) * (unsigned)(255 - a);
    rb = ((rb + 0x800080 + ((rb >> 8) & 0xff00ff)) >> 8) & 0xff00ff;
    g = ((g + 0x8000 + ((g >> 8) & 0xff00)) >> 8) & 0xff00;
    return OPAQUE | rb | g;
}
static void fpx(int x, int y, unsigned c) {
    if ((unsigned)x < FW && (unsigned)y < FH) AT(x, y) = c | OPAQUE;
}
static void fblend(int x, int y, unsigned c, int a) {
    if ((unsigned)x >= FW || (unsigned)y >= FH || a <= 0) return;
    unsigned *p = &AT(x, y);
    *p = a >= 255 ? c | OPAQUE : mix(c, *p, a);
}
static void fadd(int x, int y, unsigned c, int a) {
    if ((unsigned)x >= FW || (unsigned)y >= FH || a <= 0) return;
    unsigned *p = &AT(x, y), d = *p;
    unsigned add = mix(c, 0, imin(a, 255));
    unsigned r = imin(255, (int)((d >> 16 & 255) + (add >> 16 & 255)));
    unsigned g = imin(255, (int)((d >> 8 & 255) + (add >> 8 & 255)));
    unsigned b = imin(255, (int)((d & 255) + (add & 255)));
    *p = OPAQUE | r << 16 | g << 8 | b;
}
static void px_set(int x, int y, unsigned c) {
    if (fine) { fpx(x, y, c); return; }
    fpx(2 * x, 2 * y, c), fpx(2 * x + 1, 2 * y, c), fpx(2 * x, 2 * y + 1, c), fpx(2 * x + 1, 2 * y + 1, c);
}
static void px_blend(int x, int y, unsigned c, int a) {
    if (fine) { fblend(x, y, c, a); return; }
    fblend(2 * x, 2 * y, c, a), fblend(2 * x + 1, 2 * y, c, a), fblend(2 * x, 2 * y + 1, c, a), fblend(2 * x + 1, 2 * y + 1, c, a);
}
static void px_add(int x, int y, unsigned c, int a) {
    if (fine) { fadd(x, y, c, a); return; }
    fadd(2 * x, 2 * y, c, a), fadd(2 * x + 1, 2 * y, c, a), fadd(2 * x, 2 * y + 1, c, a), fadd(2 * x + 1, 2 * y + 1, c, a);
}
static void rect(int x0, int y0, int x1, int y1, unsigned c) { /* inclusive */
    if (!fine) x0 *= 2, y0 *= 2, x1 = 2 * x1 + 1, y1 = 2 * y1 + 1;
    x0 = imax(x0, 0), y0 = imax(y0, 0), x1 = imin(x1, FW - 1), y1 = imin(y1, FH - 1);
    c |= OPAQUE;
    for (int x = x0; x <= x1; ++x) {
        unsigned *p = &AT(x, y0);
        for (int y = y0; y <= y1; ++y) *p-- = c;
    }
}
static void rect_a(int x0, int y0, int x1, int y1, unsigned c, int a) {
    if (!fine) x0 *= 2, y0 *= 2, x1 = 2 * x1 + 1, y1 = 2 * y1 + 1;
    x0 = imax(x0, 0), y0 = imax(y0, 0), x1 = imin(x1, FW - 1), y1 = imin(y1, FH - 1);
    for (int x = x0; x <= x1; ++x) {
        unsigned *p = &AT(x, y0);
        for (int y = y0; y <= y1; ++y, --p) *p = mix(c, *p, a);
    }
}
static void frame_rect(int x0, int y0, int x1, int y1, unsigned c) {
    for (int x = x0; x <= x1; ++x) px_set(x, y0, c), px_set(x, y1, c);
    for (int y = y0; y <= y1; ++y) px_set(x0, y, c), px_set(x1, y, c);
}
static void line(int x0, int y0, int x1, int y1, unsigned c, int a) {
    int dx = iabs(x1 - x0), sx = x0 < x1 ? 1 : -1, dy = -iabs(y1 - y0), sy = y0 < y1 ? 1 : -1, e = dx + dy;
    for (;;) {
        px_blend(x0, y0, c, a);
        if (x0 == x1 && y0 == y1) break;
        int e2 = 2 * e;
        if (e2 >= dy) e += dy, x0 += sx;
        if (e2 <= dx) e += dx, y0 += sy;
    }
}
static void ellipse_a(int cx, int cy, int rx, int ry, unsigned c, int a) {
    if (rx < 1) rx = 1;
    if (ry < 1) ry = 1;
    for (int y = -ry; y <= ry; ++y)
        for (int x = -rx; x <= rx; ++x)
            if (x * x * ry * ry + y * y * rx * rx <= rx * rx * ry * ry) px_blend(cx + x, cy + y, c, a);
}
/* an ARGB image (alpha 0 or 255) at a whole-number scale; tint: 0 = as drawn, else every pixel that colour */
static void blit(const unsigned *img, int w, int h, int x0, int y0, int k, unsigned tint) {
    if (!fine) x0 *= 2, y0 *= 2, k *= 2;
    for (int sy = 0; sy < h; ++sy)
        for (int sx = 0; sx < w; ++sx) {
            unsigned p = img[sy * w + sx];
            if (p >> 24 < 128) continue;
            p = tint ? tint : p;
            int bx = x0 + sx * k, by = y0 + sy * k;
            if (bx >= 0 && by >= 0 && bx + k <= FW && by + k <= FH) {
                p |= OPAQUE;
                for (int i = 0; i < k; ++i) {
                    unsigned *q = &AT(bx + i, by);
                    for (int j = 0; j < k; ++j) q[-j] = p;
                }
            } else
                for (int i = 0; i < k; ++i)
                    for (int j = 0; j < k; ++j) fpx(bx + i, by + j, p);
        }
}
/* a 188 x 160 picture (alpha already 0xff) over the whole screen, doubled, moved down dy screen
 * pixels: two canvas columns per picture column, each picture pixel four canvas pixels */
static void background(const unsigned *img, int dy) {
    for (int x = 0; x < FW; x += 2) {
        unsigned *c0 = &AT(x, 0), *c1 = &AT(x + 1, 0);
        const unsigned *src = img + (x >> 1);
        int y = 0;
        for (; y < FH && y < dy; ++y) c0[-y] = c1[-y] = OPAQUE;          /* above the picture */
        if (y < FH && (y - dy) & 1) {                                       /* half a picture row */
            unsigned v = src[((y - dy) >> 1) * CW];
            c0[-y] = c1[-y] = v, ++y;
        }
        int sy = (y - dy) >> 1;
        for (const unsigned *p = src + sy * CW; y + 1 < FH && sy < CH; y += 2, ++sy, p += CW) {
            unsigned v = *p;
            c0[-y] = c1[-y] = c0[-y - 1] = c1[-y - 1] = v;
        }
        for (; y < FH; ++y) {                                               /* the rest */
            sy = (y - dy) >> 1;
            c0[-y] = c1[-y] = sy < CH ? src[sy * CW] : OPAQUE;
        }
    }
}

/* ---- Pixuf text: y is the capitals' top ---- */
static int text_w(const char *s, int k) {
    int w = 0;
    for (; *s; ++s) {
        int c = *s < 32 || *s > 126 ? 32 : *s;
        w += (font[c - 32][0] + 1) * k;
    }
    return w ? w - k : 0;
}
static void glyphs(const char *s, int x, int y, int k, unsigned col) {
    for (; *s; ++s) {
        int c = *s < 32 || *s > 126 ? 32 : *s;
        const unsigned short *g = font[c - 32];
        for (int r = 0; r < 11; ++r)
            for (int i = 0; i < g[0]; ++i)
                if (g[1 + r] >> i & 1)
                    for (int a = 0; a < k; ++a)
                        for (int b = 0; b < k; ++b) px_set(x + i * k + a, y + (r - 2) * k + b, col);
        x += (g[0] + 1) * k;
    }
}
#define NO_SHADOW 0xff000000u
static int text(const char *s, int x, int y, int k, unsigned col, unsigned shadow, int align) {
    int w = text_w(s, k);
    x -= w * align / 2; /* 0 left, 1 centre, 2 right */
    if (shadow != NO_SHADOW) {
        int o = k > 1 ? k / 2 : 1;
        glyphs(s, x + o, y + o, k, shadow);
    }
    glyphs(s, x, y, k, col);
    return w;
}
static char *num(char *p, int v) { /* writes v, returns the end */
    char t[12];
    int n = 0;
    if (v < 0) *p++ = '-', v = -v;
    do t[n++] = (char)('0' + v % 10), v /= 10;
    while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static char *cat(char *p, const char *s) {
    while (*s) *p++ = *s++;
    *p = 0;
    return p;
}

/* ---- the save ---- */
static int unlocked_for(int best) { return imin(HEROES, 1 + best / UNLOCK_EVERY); }
static void save_check(void) {
    sv.check = sv.magic ^ sv.best * 2654435761u ^ sv.seen * 40503u ^ sv.sel * 97u ^ 0x5a17u;
}
const game_save_t *game_save(int *dirty) {
    *dirty = save_dirty;
    save_dirty = 0;
    save_check();
    return &sv;
}

/* ---- the platforms (Hopper's) ---- */
static void game_over(void);
static void add_floor(int type, int pos, int x, int y, int z) {
    floor_t *f = &fl[last];
    f->type = type, f->pos = pos, f->x = x, f->y = y, f->z = z;
    int vd = rnd_n(256), vr = type == FL_MOVE ? 256 + level * 16 : 0;
    f->vx = COS256(vd) * vr / 1024;
    f->vy = sin256[vd] * vr / 1024;
    int size = type == FL_SMALL ? 36 - level : 64 - level * 3;
    f->size = f->size_back = imax(size, 16);
}

static unsigned sound_ev; /* sounds asked for since the device last looked (SND_*) */

static void init_level(int start) {
    if (start) {
        state = S_START;
        frames = 0, score = 0, level = 0;
        hazard.type = FL_NONE, hazard_at = 0, hazard_block = -1;
    } else {
        ++level;
        banner = 90;
    }
    ntypes = 0;
    if (level < 6) types[ntypes++] = FL_NORMAL;
    if (level == 1) types[ntypes++] = FL_NORMAL;
    if (level & 1) types[ntypes++] = FL_MOVE;
    if (level & 2) types[ntypes++] = FL_VANISH;
    if (level & 4 || level == 8) types[ntypes++] = FL_SMALL;
    for (int i = 0; i < imin(level, 3); ++i) types[ntypes++] = FL_SMALL; /* more small ones every 100 floors */
    for (int i = 0; i < FLOORS_MANAGE; ++i) fl[i].type = FL_NONE;
    first = last = next_idx = 0;
    add_floor(FL_NORMAL, 0, player_x, player_y, FLOOR_Z_MAX);
}

static void spring(floor_t *f) {
    score = imax(score, level * FLOORS_LEVEL + f->pos);
    blur = f;
    next_idx = (int)(f - fl + 1) % FLOORS_MANAGE;
    if (f->type == FL_GOAL) {
        player_jump = 96;
        state = S_CLEAR;
        sound_ev |= SND_CHIME;
    } else {
        player_jump = 64;
        sound_ev |= SND_BOUNCE;
        land_t = 14, land_idx = (int)(f - fl), land_px = player_x, land_py = player_y;
        { int edge = imax(iabs(f->x - player_x), iabs(f->y - player_y)) * 100 / imax(1, f->size * 128);
          if (edge > 62 && lick_t == 0) lick_t = 40; } /* a close call: the monster licks its lips */
        if (f->type == FL_VANISH) f->size--;
        if (state == S_START || state == S_CLEAR) state = S_GAME;
    }
}

static void move_floors(int sx, int sy, int sz) {
    for (int i = 0; i < FLOORS_MANAGE; ++i) {
        floor_t *f = &fl[i];
        if (f->type == FL_NONE) continue;
        f->x += sx + f->vx;
        f->y += sy + f->vy;
        f->z += sz;
        int z = f->z;
        if (f->type == FL_VANISH) {
            if (z < 0) f->size = f->size_back;
            else if (f->size != f->size_back && f->size > 0) f->size--;
        }
        if (sz <= 0 && z >= 0 && z + sz - 1 < 0 && state != S_EATEN) {
            int diff = imax(iabs(f->x - player_x), iabs(f->y - player_y));
            if (diff < f->size * 128) spring(f);
        }
    }
    if (hazard.type) {
        hazard.x += sx, hazard.y += sy, hazard.z += sz;
        if (sz <= 0 && hazard.z >= 0 && hazard.z + sz - 1 < 0 && state != S_EATEN &&
            imax(iabs(hazard.x - player_x), iabs(hazard.y - player_y)) < hazard.size * 128) {
            hazard.type = FL_NONE;
            game_over(); /* touched the black floor */
            return;
        }
        if (hazard.z < -2048) hazard.type = FL_NONE;
    }
    floor_t *f = &fl[first];
    if (f->z > FLOOR_Z_MAX) {
        f->type = FL_NONE;
        first = (first + 1) % FLOORS_MANAGE;
    }
    f = &fl[last];
    if (state == S_GAME && f->z >= 0 && f->type != FL_GOAL) {
        int pos = f->pos + 1, z = f->z;
        int type = pos == FLOORS_LEVEL ? FL_GOAL : types[rnd_n(ntypes)];
        last = (last + 1) % FLOORS_MANAGE;
        add_floor(type, pos, rnd16(), rnd16(), z - (512 + level * 32));
        int n = level * FLOORS_LEVEL + pos;
        if (n > 200 && n / 50 != hazard_block) hazard_block = n / 50, hazard_at = n / 50 * 50 + 1 + rnd_n(48);
        if (n == hazard_at && type != FL_GOAL) {
            const floor_t *r = &fl[last];
            int dir = rnd_n(4), gap = (r->size + 30) * 128 + 1500;
            hazard = *r;
            hazard.type = FL_HAZARD, hazard.vx = hazard.vy = 0, hazard.size = hazard.size_back = 30;
            hazard.x += dir == 0 ? gap : dir == 1 ? -gap : 0;
            hazard.y += dir == 2 ? gap : dir == 3 ? -gap : 0;
            hazard_with = last, hazard_at = 0;
        }
    }
}

static void init_chips(void) {
    for (int i = 0; i < CHIPS; ++i) chips[i].x = rnd16(), chips[i].y = rnd16();
    chip_base_z = 0;
}
static void move_chips(int sx, int sy, int sz) {
    for (int i = 0; i < CHIPS; ++i) {
        chips[i].x += sx, chips[i].y += sy;
        /* Hopper's chips are int16 and wrap: keep them in its window */
        chips[i].x = (int)(short)chips[i].x, chips[i].y = (int)(short)chips[i].y;
    }
    chip_base_z = ((chip_base_z + sz) % CHIP_ZRANGE + CHIP_ZRANGE) % CHIP_ZRANGE;
}

/* the player's steering: Return up, Play/Pause down, Previous left, Next right, or a finger.
 * The speed eases up to full and back down over about a tenth of a second, so the hero glides. */
#define MAX_SPEED 1100
static void move_player(void) {
    int tx = (held_right - held_left) * MAX_SPEED, ty = (held_down - held_up) * MAX_SPEED;
    if (tx && ty) tx = tx * 3 / 4, ty = ty * 3 / 4;
    vel_x += (tx - vel_x) / 3 + (tx > vel_x) - (tx < vel_x);
    vel_y += (ty - vel_y) / 3 + (ty > vel_y) - (ty < vel_y);
    int dx = clampi(touch_acc_x / 3, -900, 900), dy = clampi(touch_acc_y / 3, -900, 900);
    touch_acc_x -= dx, touch_acc_y -= dy;
    player_x += vel_x + dx;
    player_y += vel_y + dy;
}

static void start_run(void) {
    hero = sel;
    if ((int)sv.seen < unlocked_for((int)sv.best)) sv.seen = (unsigned)unlocked_for((int)sv.best), save_dirty = 1;
    if ((sv.sel & SEL_HERO) != (unsigned)sel) sv.sel = (sv.sel & ~SEL_HERO) | (unsigned)sel, save_dirty = 1;
    player_x = player_y = 0;
    player_jump = 0;
    blur = 0;
    touch_acc_x = touch_acc_y = vel_x = vel_y = 0;
    init_level(1);
    init_chips();
    best_t = best_done = 0;
    ignore_cnt = 20;
}

static void game_over(void) {
    state = S_EATEN;
    counter = 0;
    sound_ev |= SND_OHNO;
    int before = unlocked_for((int)sv.best);
    new_best = score > (int)sv.best;
    if (new_best) sv.best = (unsigned)score, save_dirty = 1;
    new_hero = unlocked_for((int)sv.best) > before;
}

static void to_title(void) {
    state = S_TITLE;
    int un = unlocked_for((int)sv.best);
    /* a newly unlocked hero greets the player on the start screen */
    sel = (int)sv.seen < un ? un - 1 : clampi((int)(sv.sel & SEL_HERO), 0, un - 1);
    ignore_cnt = 20;
}

void game_init(const game_save_t *loaded, unsigned seed) {
    for (int d = 0; d < DUST; ++d) dust[d].x = (d * 97 % FW) * 16, dust[d].y = (d * 211 % FH) * 16, dust[d].v = 4 + d % 9, dust[d].b = 40 + d * 37 % 70;
    make_sin();
    rng ^= seed | 1;
    for (int i = 0; i < 7; ++i) rnd();
    if (loaded && loaded->magic == SAVE_MAGIC) {
        sv = *loaded;
        save_check();
        if (sv.check != loaded->check) sv = (game_save_t){ 0 };
    }
    sv.magic = SAVE_MAGIC;
    if (sv.seen < 1) sv.seen = 1;
    to_title();
    init_chips();
}

/* ---- input from the device ---- */
static int down_keys[5]; /* Return, Play/Pause, Centre, Previous, Next: held now */
/* Steering holds a key through a release that is followed within 3 frames by a new press, so a
 * held button that the device reports as quick releases and presses still steers without a stutter. */
static int steer[5], steer_grace[5];
static void steer_update(void) {
    held_up = steer[0], held_down = steer[1], held_left = steer[3], held_right = steer[4];
}
static int key_slot(int code) {
    return code == KEY_RETURN ? 0 : code == KEY_PLAY ? 1 : code == KEY_CENTRE ? 2 : code == KEY_PREV ? 3 : code == KEY_NEXT ? 4 : -1;
}
static void key(int down, int code) {
    int k = key_slot(code);
    if (k < 0) return;
    int repeat = down && down_keys[k];
    down_keys[k] = down;
    if (down) steer[k] = 1, steer_grace[k] = 0;
    else if (steer[k]) steer_grace[k] = 3;
    steer_update();
    if (!down || repeat || ignore_cnt) return; /* a held key's repeats do nothing more */
    int un = unlocked_for((int)sv.best);
    switch (state) {
    case S_TITLE:
        if (code == KEY_CENTRE) {
            if (sel < un) start_run();
        } else if (code == KEY_PLAY) { /* the speaker button: all sound, effects only, muted */
            int m = game_sound_mode();
            sv.sel = (sv.sel & SEL_HERO) | (m == 0 ? SEL_NOMUSIC : m == 1 ? SEL_MUTED : 0u), save_dirty = 1;
        }
        else if (code == KEY_RETURN) quit_asked = 1;
        else if (code == KEY_PREV) sel = (sel + HEROES - 1) % HEROES, title_slide = -52;
        else if (code == KEY_NEXT) sel = (sel + 1) % HEROES, title_slide = 52;
        break;
    case S_START: case S_GAME: case S_CLEAR:
        if (code == KEY_CENTRE) paused_from = state, state = S_PAUSE, ignore_cnt = 10;
        break;
    case S_PAUSE:
        if (code == KEY_CENTRE) state = paused_from, ignore_cnt = 10;
        else if (code == KEY_RETURN) game_over(), counter = 999, sound_ev &= ~SND_OHNO; /* give up: straight to the results */
        break;
    case S_OVER: /* Centre: again with the same hero (a new hero first shows on the title); Return: the title */
        if (code == KEY_CENTRE) { if (new_hero) to_title(); else start_run(); }
        else if (code == KEY_RETURN) to_title();
        break;
    }
}

void game_input(const char *m) {
    char kind = m[0], what = m[1] ? m[2] : 0;
    const char *p = m + (kind == 'w' ? 2 : 4);
    int v[2] = { 0, 0 }, n = 0;
    while (*p && n < 2) {
        int neg = 0, x = 0, any = 0;
        while (*p == ' ') ++p;
        if (*p == '-') neg = 1, ++p;
        while (*p >= '0' && *p <= '9') x = x * 10 + (*p++ - '0'), any = 1;
        if (!any) break;
        v[n++] = neg ? -x : x;
    }
    if (kind == 'k' && n >= 1) key(what == 'd', v[0]);
    else if (kind == 'w' && n >= 1) {
        /* the wheel isn't used: Previous and Next pick the hero */
    } else if (kind == 't' && n == 2) {
        if (what == 'd') touch_on = 1, touch_x = touch_x0 = v[0], touch_y = touch_y0 = v[1], touch_moved = 0;
        else if (what == 'm' && touch_on) {
            if (state == S_GAME || state == S_START)
                touch_acc_x += (v[0] - touch_x) * 200, touch_acc_y += (v[1] - touch_y) * 200;
            touch_x = v[0], touch_y = v[1];
            if (iabs(touch_x - touch_x0) + iabs(touch_y - touch_y0) > 12) touch_moved = 1;
        } else if (what == 'u') {
            if (touch_on && !touch_moved && !ignore_cnt) {
                if (state == S_TITLE) key(1, KEY_CENTRE); /* a tap plays */
                else if (state == S_PAUSE || state == S_OVER) key(1, KEY_CENTRE);
            }
            touch_on = 0;
        }
    }
}

/* ---- one frame of the game (60 a second) ---- */
int game_step(void) {
    ++frames;
    if (ignore_cnt > 0) --ignore_cnt;
    if (banner > 0) --banner;
    if (state == S_TITLE || state == S_PAUSE) return quit_asked;
    if (state == S_OVER) { ++counter; return quit_asked; }
    for (int k = 0; k < 5; ++k)
        if (steer_grace[k] && --steer_grace[k] == 0) steer[k] = 0, steer_update();
    if (land_t > 0) --land_t;
    if (lick_t > 0) --lick_t;
    if (pop_t > 0) --pop_t;
    if (best_t > 0) --best_t;
    if (!best_done && sv.best > 0 && score > (int)sv.best && (state == S_GAME || state == S_CLEAR || state == S_START))
        best_t = 100, best_done = 1; /* past the record: say so now, not only at the end */
    if (score != shown_score) pop_t = 12, pop_big = score % 10 == 0 && score > 0, shown_score = score;
    for (int i = 0; i < DUST; ++i) {
        dust[i].y -= dust[i].v;
        if (dust[i].y < 0) dust[i].y += FH * 16, dust[i].x = rnd_n(FW) * 16;
    }
    if (blink_t > 0) --blink_t;
    else if (--blink_wait <= 0) blink_t = 13, blink_wait = 120 + rnd_n(240);

    int sx = -player_x / 4, sy = -player_y / 4;
    player_x += sx, player_y += sy;
    if (player_jump > -64 && --player_jump == 0) {
        blur = 0;
        if (state == S_CLEAR) init_level(0);
    }
    int dz = player_jump;
    if (dz < 0) { /* the way down is a little slower than the way up */
        fall_acc += dz * 3;
        dz = fall_acc / 4, fall_acc -= dz * 4;
    } else fall_acc = 0;
    if (state != S_EATEN || counter < 50) move_floors(sx, sy, dz);
    move_chips(sx, sy, dz);
    if (state == S_GAME || state == S_START) {
        move_player();
    }
    /* fallen past every platform: before the first landing too, and after a level's goal */
    if ((state == S_GAME || state == S_START || state == S_CLEAR) && fl[first].type != FL_NONE && fl[first].z < 0) game_over();
    if (state == S_EATEN && counter == 60) sound_ev |= SND_CRUNCH; /* the jaws snap shut */
    if (state == S_EATEN && ++counter >= 105) state = S_OVER, counter = 0;
    return quit_asked;
}

/* ---- drawing ---- */
static unsigned pad_top[] = { 0, 0x5ac8ff, 0x5affbe, 0xc86eff, 0xffdc50 };
static unsigned pad_edge[] = { 0, 0x1e5aa0, 0x148264, 0x5a288c, 0xaa7814 };
static unsigned pad_hi[] = { 0, 0xc8f0ff, 0xd2ffeb, 0xf0d2ff, 0xfffac8 };
static const unsigned rainbow[6] = { 0xff5a5a, 0xffaa3c, 0xffe650, 0x6edc6e, 0x5aaaff, 0xaa6ef0 };

static void draw_pad(const floor_t *f, int x, int y, int s) {
    int th = imax(1, s / 8);
    if (f->type == FL_HAZARD) { /* the black floor: black, a pulsing red rim and a red X */
        int th2 = imax(1, s / 8), pulse = 150 + (sin256[(frames * 8) & 255] * 100 >> 10);
        for (int g = 1; g <= 3; ++g)
            for (int t = -g; t < s + g; ++t)
                px_add(x + t, y - g, 0xff1e14, pulse / (g * 2)), px_add(x + t, y + s - 1 + th2 + g, 0xff1e14, pulse / (g * 2)),
                px_add(x - g, y + t, 0xff1e14, pulse / (g * 2)), px_add(x + s - 1 + g, y + t, 0xff1e14, pulse / (g * 2));
        rect(x, y + th2, x + s - 1, y + s - 1 + th2, 0x3c0000);
        rect(x, y, x + s - 1, y + s - 1, 0x060608);
        frame_rect(x, y, x + s - 1, y + s - 1, mix(0xff2814, 0x3c0000, pulse));
        if (s > 8) {
            int m = s / 4;
            line(x + m, y + m, x + s - 1 - m, y + s - 1 - m, 0xff2814, pulse);
            line(x + s - 1 - m, y + m, x + m, y + s - 1 - m, 0xff2814, pulse);
        }
        return;
    }
    if (f->type == FL_GOAL) { /* the level's goal: a rainbow, its bands running */
        for (int i = 0; i < s; ++i) {
            unsigned c = rainbow[((i * 6 / imax(1, s)) + frames / 4) % 6];
            rect(x, y + i, x + s - 1, y + i, c);
        }
        rect(x, y + s, x + s - 1, y + s - 1 + th, 0x505050);
        frame_rect(x, y, x + s - 1, y + s - 1, frames / 8 & 1 ? 0xffffff : 0x202020);
        return;
    }
    unsigned top = pad_top[f->type], edge = pad_edge[f->type], hi = pad_hi[f->type];
    if (f->type == FL_NORMAL) { /* plain platforms change colour every 20 floors */
        static const unsigned bt[5] = { 0x5ac8ff, 0xff8c50, 0xff64b4, 0xe6e6f0, 0x7882ff };
        static const unsigned be[5] = { 0x1e5aa0, 0xa04614, 0x9b1e64, 0x6e6e8c, 0x2d329b };
        static const unsigned bh[5] = { 0xc8f0ff, 0xffd2b4, 0xffd2eb, 0xffffff, 0xd2d7ff };
        int band = (level * FLOORS_LEVEL + f->pos) / 20 % 5;
        top = bt[band], edge = be[band], hi = bh[band];
    }
    rect(x, y + th, x + s - 1, y + s - 1 + th, edge);
    rect(x, y, x + s - 1, y + s - 1, top);
    frame_rect(x, y, x + s - 1, y + s - 1, edge);
    if (s > 3) line(x + 1, y + 1, x + s - 2, y + 1, hi, 255);
    int h = s / 2, cx = x + h, cy = y + h;
    if (f->type == FL_MOVE && s > 10) { /* arrows the way it drifts */
        for (int side = -1; side <= 1; side += 2) {
            int ax = cx + side * s * 28 / 100;
            for (int k = 0; k <= s / 8; ++k)
                line(ax + side * k, cy - (s / 8 - k), ax + side * k, cy + (s / 8 - k), pad_edge[f->type], 255);
        }
    }
    if (f->type == FL_VANISH && s > 10) { /* a crack */
        line(cx - h / 2, cy - h * 6 / 10, cx - h / 10, cy - h / 10, pad_edge[f->type], 255);
        line(cx - h / 10, cy - h / 10, cx + h * 3 / 10, cy + h / 10, pad_edge[f->type], 255);
        line(cx + h * 3 / 10, cy + h / 10, cx + h * 6 / 10, cy + h * 7 / 10, pad_edge[f->type], 255);
    }
}

static void draw_bar(int x0, int y0, int x1, int y1) {
    int f = score % UNLOCK_EVERY, stage = f < 30 ? 0 : f < 60 ? 1 : 2;
    int to = x0 + (x1 - x0) * f / UNLOCK_EVERY;
    frame_rect(x0 - 1, y0 - 1, x1 + 1, y1 + 1, 0x46465a);
    rect(x0, y0, x1, y1, 0x0a0a14);
    if (f == 0) return;
    if (stage < 2) {
        for (int g = 1; g <= 2; ++g) /* a soft blue halo */
            for (int x = x0 - g; x <= to + g; ++x) px_add(x, y0 - g, 0x50b4ff, 50 / g), px_add(x, y1 + g, 0x50b4ff, 50 / g);
        rect(x0, y0, to, y1, 0x78d2ff);
        line(x0, y0, to, y0, 0xc8f0ff, 255);
    } else {
        int pulse = 120 + (sin256[(frames * 6) & 255] * 60 >> 10);
        for (int g = 1; g <= 4; ++g)
            for (int x = x0 - g; x <= to + g; ++x)
                px_add(x, y0 - g, 0xff2014, pulse / g), px_add(x, y1 + g, 0xff2014, pulse / g);
        rect(x0, y0, to, y1, 0xdc1414);
        line(x0, y0, to, y0, 0xff8c6e, 255);
        line(x0, y1, to, y1, 0x8c0000, 255);
    }
    /* lightning: now and then from floor 30, crackling all along it from floor 60 */
    unsigned save = rng;
    rng = (unsigned)(frames / 3) * 2654435761u + 1;
    int bolts = stage == 0 ? 0 : stage == 1 ? (rnd_n(100) < 12 ? 1 + rnd_n(2) : 0) : 3 + rnd_n(4);
    unsigned bc = stage == 2 ? 0xffffc8 : 0xffffff;
    for (int b = 0; b < bolts; ++b) {
        int x = x0 + 2 + rnd_n(imax(1, to - x0 - 4)), y = y0 - (stage == 2 ? 4 + rnd_n(6) : 2 + rnd_n(4));
        while (y < y1 + (stage == 2 ? 3 : 1)) {
            int nx = x + (rnd_n(2) ? 1 : -1) * (1 + rnd_n(2)), ny = y + 1 + rnd_n(3);
            line(x, y, nx, ny, bc, 255);
            px_add(x - 1, y, 0xffff80, 90), px_add(x + 1, y, 0xffff80, 90);
            x = nx, y = ny;
        }
    }
    if (stage == 2) {
        int x = x0, y = (y0 + y1) / 2;
        while (x < to) {
            int nx = imin(to, x + 2 + rnd_n(3)), ny = y0 + rnd_n(y1 - y0 + 1);
            line(x, y, nx, ny, 0xffffc8, 230);
            x = nx, y = ny;
        }
        for (int i = 0; i < 10; ++i) px_set(x0 + rnd_n(imax(1, to - x0)), y0 - 7 + rnd_n(y1 - y0 + 13), 0xffc878);
    }
    rng = save;
}

static void draw_hud(void) {
    char b[32], *p;
    int bx0 = 61, bx1 = CW - 61, by = CH - 11; /* the bar: half as long, same centre */
    text("FLOOR", bx0 - 18, by - 31, 1, 0xc8c8dc, 0, 0);
    num(b, score);
    if (pop_t > 8) { /* the number bumps up as it changes; gold with a flash every 10 floors */
        unsigned col = pop_big ? 0xffe650 : 0xffffff;
        text(b, bx0 - 18, by - 24, 3, col, pop_big ? 0xfff0b4 : 0x780000, 0);
        if (pop_big) { /* sparkles round it */
            int w = text_w(b, 3), cx = bx0 - 18 + w / 2, cy = by - 16, r = 6 + (12 - pop_t) * 3;
            for (int i = 0; i < 6; ++i) {
                int ang = i * 43 + 10, sx = cx + COS256(ang) * (w / 2 + r) / 1024, sy = cy + sin256[ang] * (r + 6) / 1024;
                px_set(sx, sy, 0xffffff), px_set(sx - 1, sy, 0xffe650), px_set(sx + 1, sy, 0xffe650), px_set(sx, sy - 1, 0xffe650), px_set(sx, sy + 1, 0xffe650);
            }
        }
    } else
        text(b, bx0 - 18, by - 21, 2, pop_big && pop_t > 0 ? 0xffe650 : 0xffffff, 0x780000, 0);
    p = cat(b, "BEST "), num(p, imax(score, (int)sv.best));
    text(b, bx1 + 18, by - 29, 1, 0xffdc5a, 0x503c00, 2);
    p = cat(b, "LEVEL "), num(p, score / UNLOCK_EVERY + 1);
    text(b, bx1 + 18, by - 18, 1, 0x96c8ff, 0, 2);
    int next = (score / UNLOCK_EVERY + 1) * UNLOCK_EVERY;
    draw_bar(bx0, by, bx1, by + 4);
    num(b, next - UNLOCK_EVERY);
    text(b, bx0 - 5, by - 1, 1, 0xc8c8dc, 0, 2);
    num(b, next);
    text(b, bx1 + 5, by - 1, 1, 0xc8c8dc, 0, 0);
}

static void draw_hero_at(int cx, int cy, int k) {
    int w = hero_wh[hero][0], h = hero_wh[hero][1];
    blit(hero_px[hero], w, h, cx - w * k / 2, cy - h * k / 2, k, 0);
}
/* a soft red glow added over a disc */
static void ellipse_glow(int cx, int cy, int r, int a) {
    for (int y = -r; y <= r; ++y)
        for (int x = -r; x <= r; ++x)
            if (x * x + y * y <= r * r) fadd(cx + x, cy + y, 0xff2010, a * (r * r - x * x - y * y) / (r * r));
}
/* the hero at w*k*sw/100 by h*k*sh/100 screen pixels, feet kept on the same line (fine mode) */
static void draw_hero_squashed(int cx, int cy, int k, int sw, int sh) {
    int w = hero_wh[hero][0], h = hero_wh[hero][1], dw = w * k * sw / 100, dh = h * k * sh / 100;
    int x0 = cx - dw / 2, y0 = cy + h * k / 2 - dh;
    const unsigned *img = hero_px[hero];
    for (int y = 0; y < dh; ++y)
        for (int x = 0; x < dw; ++x) {
            unsigned p = img[(y * h / dh) * w + x * w / dw];
            if (p >> 24 >= 128) fpx(x0 + x, y0 + y, p);
        }
}

static void draw_play(void) {
    /* the monster, its claws waving; as the hero falls its mouth opens wide, then snaps shut */
    if (state == S_EATEN || state == S_OVER) {
        int c = state == S_OVER ? 999 : counter;
        int f = c < 24 ? c / 6 : c < 52 ? 3 : imin(EAT_FRAMES - 1, 4 + (c - 52) / 3);
        int shake = c >= 61 && c < 73 ? (c & 2 ? 4 : -4) : 0; /* the snap shakes the screen */
        background(eat_px[f], shake);
    } else { /* it breathes, follows the hero with its eyes and blinks now and then */
        int br = (sin256[(frames * 2) & 255] * 2 + 512) >> 10; /* -2..2 screen pixels */
        background(mon_px[(frames / 10) % MON_FRAMES], br);
        int e;
        if (blink_t > 0) e = blink_t > 9 || blink_t < 4 ? 5 : 6;
        else {
            int want = clampi(player_x + 4000, 0, 7999) * 5 / 8000; /* 0 far left .. 4 far right */
            if (eye_look < want * 8) ++eye_look;
            if (eye_look > want * 8) --eye_look;
            e = (eye_look + 4) / 8;
        }
        fine = 1;
        blit(eye_px[e], EYE_W, EYE_H, 2 * EYE_X, 2 * EYE_Y + br, 2, 0);
        int hot = score % UNLOCK_EVERY; /* its eyes burn brighter as the bar turns red */
        if (hot >= 60 && e < 5) {
            int a = 90 + (hot - 60) * 4 + (sin256[(frames * 5) & 255] * 40 >> 10);
            int ix = 149 + (eye_look - 16);
            for (int side = 0; side < 2; ++side)
                for (int g = 3; g >= 1; --g) ellipse_glow(ix + side * 78, 87 + br, 6 + 5 * g, a / g);
        }
        if (lick_t > 0) { /* the tongue sweeps along the top lip */
            int t = 40 - lick_t, tx = 188 - 70 + t * 140 / 40, ty = 2 * 68 + br + (t < 20 ? t : 40 - t) / 3;
            ellipse_a(tx, ty, 22, 13, 0x5a0a1e, 255);
            ellipse_a(tx, ty - 1, 20, 11, 0xe0466e, 255);
            ellipse_a(tx - 4, ty - 4, 12, 5, 0xff7a9a, 255);
            ellipse_a(tx - 7, ty - 6, 4, 2, 0xffc8d6, 255);
            line(tx + 2, ty - 6, tx + 2, ty + 6, 0x9a1e40, 255);
        }
        fine = 0;
    }

    /* everything that moves is drawn in the screen's own pixels: FCX, FCY the shaft's centre */
    fine = 1;
    const int FF = 2 * F, FCX = 2 * CX, FCY = 2 * CY;
    /* speed lines */
    for (int i = 0; i < CHIPS; ++i) {
        int q1 = 256 + (chip_base_z + i * (CHIP_ZRANGE / CHIPS)) % CHIP_ZRANGE, q2 = q1 + iabs(player_jump);
        int x1 = FCX + FF * chips[i].x / q1, y1 = FCY + FF * chips[i].y / q1;
        int x2 = FCX + FF * chips[i].x / q2, y2 = FCY + FF * chips[i].y / q2;
        line(x1, y1, x2, y2, 0xb4b4c8, 150);
    }
    for (int i = 0; i < DUST; ++i) { /* dust drifting up the shaft */
        int x = dust[i].x >> 4, y = dust[i].y >> 4;
        px_add(x, y, 0xa0b4ff, dust[i].b);
        if (i % 3 == 0) px_add(x + 1, y, 0xa0b4ff, dust[i].b / 2), px_add(x, y + 1, 0xa0b4ff, dust[i].b / 2);
    }
    if (state == S_OVER) { fine = 0; return; }

    /* the platforms, far to near */
    floor_t *target = 0;
    for (int i = 0; i < FLOORS_MANAGE && !(state == S_EATEN && counter > 24); ++i) {
        floor_t *f = &fl[(first + i) % FLOORS_MANAGE];
        if (f->type == FL_NONE) break;
        if (f->z < 0 || f->size == 0) continue;
        int q = 256 + f->z, s = FF * f->size * 256 / q;
        int x = FCX + FF * f->x / q - s / 2, y = FCY + FF * f->y / q - s / 2;
        if (f == blur) {
            int b = (player_jump + 16) / 32 * 2;
            x += b * (rnd_n(3) - 1), y += b * (rnd_n(3) - 1);
        }
        int landed = land_t > 0 && (int)(f - fl) == land_idx;
        if (landed) y += land_t > 10 ? 3 : land_t > 7 ? 2 : land_t > 4 ? 1 : 0; /* it gives a little underfoot */
        if (s > 0) draw_pad(f, x, y, s);
        if (landed && s > 0 && land_t > 6) rect_a(x, y, x + s - 1, y + s - 1, 0xffffff, (land_t - 6) * 18);
        if (hazard.type && f == &fl[hazard_with] && hazard.z >= 0) {
            int hq = 256 + hazard.z, hs = FF * hazard.size * 256 / hq;
            if (hs > 0) draw_pad(&hazard, FCX + FF * hazard.x / hq - hs / 2, FCY + FF * hazard.y / hq - hs / 2, hs);
        }
        if (!target || f->z < target->z) target = f;
    }
    int hx = FCX + FF * player_x / 256, hy = FCY + FF * player_y / 256;
    if (state == S_EATEN) { /* the hero tumbles into the open mouth, which shuts on it */
        int t = imin(counter, 50);
        int e = t * t * 100 / 2500; /* easing in: slow, then quicker */
        int ex = hx + (FCX - hx) * e / 100, ey = hy + (2 * EAT_MOUTH_Y - hy) * e / 100;
        if (counter < 53) draw_hero_at(ex, ey, t < 18 ? 4 : t < 36 ? 3 : 2);
        fine = 0;
        draw_hud();
        return;
    }

    /* the hero, and its shadow on the platform it is over: small while far, growing as it nears */
    int lift = 0;
    if (target) {
        int q = 256 + target->z;
        int over = imax(iabs(target->x - player_x), iabs(target->y - player_y)) < target->size * 128;
        if (over && target->size > 0) {
            int sx = FCX + FF * player_x / q, sy = FCY + FF * player_y / q;
            int r = 34 * 256 / q, a = clampi(240 * 256 / q, 70, 210);
            ellipse_a(sx, sy, r, r * 8 / 10, 0, a);
        }
    }
    (void)lift;
    if (land_t > 0) { /* a puff of dust spreading from the feet */
        int t = 14 - land_t, fy = hy + 30;
        for (int i = 0; i < 10; ++i) {
            int ang = i * 26 + 13, r = 16 + t * 4;
            int px = hx + COS256(ang) * r / 1024, py = fy + sin256[ang] * r / 2048;
            ellipse_a(px, py, 4 + t / 2, 3 + t / 3, 0xf0f0ff, land_t * 17);
        }
    }
    if (land_t > 8) draw_hero_squashed(hx, hy, 4, 100 + (land_t - 8) * 5, 100 - (land_t - 8) * 4);
    else draw_hero_at(hx, hy, 4);
    fine = 0;
    draw_hud();

    if (state == S_START) text("READY?", CX, 52, 3, 0xffffff, 0x780000, 1);
    if (banner > 0 && banner / 6 % 2 == 0) {
        char b[24];
        num(cat(b, "LEVEL "), level + 1);
        text(b, CX, 50, 3, 0xffe650, 0x784600, 1);
    }
    if (state == S_CLEAR) text("LEVEL UP!", CX, 50, 3, 0xffe650, 0x784600, 1);
    if (best_t > 0 && (best_t > 30 || best_t / 4 % 2 == 0)) { /* NEW BEST! with gold sparkles going round */
        int w = text_w("NEW BEST!", 2), cy = 76, r = 8 + (100 - best_t) / 8;
        text("NEW BEST!", CX, cy - 6, 2, 0xffe650, 0x784600, 1);
        for (int i = 0; i < 8; ++i) {
            int ang = (i * 32 + (100 - best_t) * 3) & 255;
            int sx = CX + COS256(ang) * (w / 2 + r) / 1024, sy = cy + sin256[ang] * (r + 2) / 1024;
            px_set(sx, sy, 0xffffff), px_set(sx - 1, sy, 0xffe650), px_set(sx + 1, sy, 0xffe650), px_set(sx, sy - 1, 0xffe650), px_set(sx, sy + 1, 0xffe650);
        }
    }
}

static void panel(int x0, int y0, int x1, int y1) {
    rect_a(x0, y0, x1, y1, 0x000000, 200);
    frame_rect(x0, y0, x1, y1, 0x5a5a78);
}

/* an ARGB picture with soft edges, screen pixels, faded by ga (0..255) */
static void blit_a(const unsigned *img, int w, int h, int x0, int y0, int ga) {
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x) {
            unsigned p = img[y * w + x];
            fblend(x0 + x, y0 + y, p, ga >= 255 ? (int)(p >> 24) : (int)(p >> 24) * ga >> 8);
        }
}

/* the neon GAME OVER sign: box (19,11)-(169,129) in layout pixels, numbers drawn over the bricks */
static void draw_over(void) {
    char b[32];
    rect_a(0, 0, CW - 1, CH - 1, 0x000000, 120);
    /* the tubes catch: a few flickers before the sign settles */
    blit_a(over_px, OVER_W, OVER_H, 38 - OVER_M, 22 - OVER_M, 255);
    num(cat(b, "FLOOR "), score);
    text(b, CX, 90, 1, 0xffffff, 0x1e1446, 1);
    if (new_best && counter / 20 % 2 == 0) text("NEW BEST!", CX, 102, 1, 0xffdc5a, 0, 1);
    else if (!new_best) num(cat(b, "BEST "), (int)sv.best), text(b, CX, 102, 1, 0xffdc5a, 0, 1);
    if (new_hero) text("NEW HERO UNLOCKED!", CX, 114, 1, 0x78ff8c, 0, 1);
    else if (unlocked_for((int)sv.best) < HEROES) {
        num(cat(b, "NEXT HERO AT FLOOR "), UNLOCK_EVERY * unlocked_for((int)sv.best));
        text(b, CX, 114, 1, 0x96c8ff, 0, 1);
    }
    if (counter > 40) {
        const char *m = new_hero ? "CENTRE: MEET YOUR NEW HERO" : "CENTRE: PLAY AGAIN";
        if (counter / 30 % 2 == 0) text(m, CX, CH - 24, 1, 0xffffff, 0x500000, 1);
        if (!new_hero) text("RETURN: TITLE", CX, CH - 13, 1, 0x96c8ff, 0, 1);
    }
}

/* the speaker button by the title: green with waves, amber with one wave (effects only), red with an X (muted) */
static void draw_speaker(void) {
    int m = game_sound_mode();
    const unsigned *img = m == 2 ? spk_off_px : m == 1 ? spk_fx_px : spk_on_px;
    blit_a(img, SPK_D, SPK_D, 2 * 172 - SPK_D / 2, 2 * 37 - SPK_D / 2, 255);
}

static void draw_title(void) {
    if (title_slide) title_slide -= title_slide / 3 + (title_slide > 0) - (title_slide < 0);
    char b[40], *p;
    background(intro_px[(frames / 12) % INTRO_FRAMES], 0);
    blit(title_px, TITLE_W, TITLE_H, CX - TITLE_W / 2, 2, 1, 0);
    text("CHOOSE YOUR HERO", CX, 36, 1, 0x96c8ff, 0, 1);
    draw_speaker();
    int un = unlocked_for((int)sv.best), base = 104;
    static const int off[5] = { -86, -52, 0, 52, 86 };
    for (int j = 0; j < 5; ++j) {
        int i = sel + j - 2;
        if (i < 0 || i >= HEROES) continue;
        int x = CX + off[j] + title_slide, w = hero_wh[i][0], h = hero_wh[i][1], locked = i >= un;
        int k = j == 2 ? 3 : 2;
        if (j == 2) {
            int bx0 = x - w * k / 2 - 5, by0 = base - h * k - 5, bx1 = x + w * k / 2 + 5, by1 = base + 4;
            unsigned fc = locked ? 0x6e6e82 : 0xffe65a;
            for (int g = 1; g <= 2; ++g)
                for (int t = bx0 - g; t <= bx1 + g; ++t) px_add(t, by0 - g, fc, 60 / g), px_add(t, by1 + g, fc, 60 / g);
            rect(bx0 + 1, by0 + 1, bx1 - 1, by1 - 1, 0x141428);
            frame_rect(bx0, by0, bx1, by1, fc);
            if (i >= (int)sv.seen && !locked) {
                int tw = text_w("NEW!", 1);
                rect(bx1 - tw - 1, by0 - 5, bx1 + 3, by0 + 4, 0xff3250);
                text("NEW!", bx1 - tw + 1, by0 - 3, 1, 0xffffff, NO_SHADOW, 0);
            }
            for (int side = -1; side <= 1; side += 2) {
                int ax = x + side * (w * k / 2 + 10), ay = base - h * k / 2;
                for (int t = 0; t <= 4; ++t) line(ax + side * t, ay - (4 - t), ax + side * t, ay + (4 - t), 0xffe65a, 255);
            }
        }
        int hop = j == 2 && !locked ? iabs(sin256[(frames * 3) & 255]) * 6 >> 10 : 0; /* the pick hops in its box */
        blit(hero_px[i], w, h, x - w * k / 2, base - h * k - hop, k, locked ? 0x262634 : 0);
        if (locked) {
            int lx = x, ly = base - h * k / 2;
            rect(lx - 4, ly - 1, lx + 4, ly + 5, 0x9696aa);
            line(lx - 3, ly - 2, lx - 3, ly - 4, 0x9696aa, 255), line(lx + 3, ly - 2, lx + 3, ly - 4, 0x9696aa, 255);
            line(lx - 2, ly - 5, lx + 2, ly - 5, 0x9696aa, 255);
            px_set(lx, ly + 2, 0x282832);
            if (j != 2) num(b, i * UNLOCK_EVERY), text(b, x, base - h * k - 9, 1, 0x78788c, NO_SHADOW, 1);
        }
    }
    { /* the hero's name tag, stuck on by the box's top-left corner; it rides the slide */
        int tw = tag_wh[sel][0], th = tag_wh[sel][1];
        int tx = 2 * (CX - 46 + title_slide) - tw / 2, ty = 2 * 58 - th / 2;
        blit_a(tag_px[sel], tw, th, tx, ty, 255);
    }
    p = num(b, un), p = cat(p, " OF "), num(p, HEROES);
    char b2[24];
    num(cat(b2, "BEST "), (int)sv.best);
    int tw = text_w(b, 1) + 12 + text_w(b2, 1), x0 = CX - tw / 2;
    rect_a(x0 - 4, 110, x0 + tw + 4, 120, 0, 170);
    text(b, x0, 113, 1, 0xc8c8dc, 0, 0);
    text(b2, x0 + text_w(b, 1) + 12, 113, 1, 0xffdc5a, 0, 0);
    const char *msg = "PRESS CENTRE TO JUMP";
    if (sel >= un) {
        num(cat(b, "REACH FLOOR "), sel * UNLOCK_EVERY);
        msg = b;
    }
    int w2 = text_w(msg, 1);
    if (sel >= un || frames / 30 % 2 == 0) rect_a(CX - w2 / 2 - 4, 122, CX + w2 / 2 + 4, 132, 0, 170), text(msg, CX, 125, 1, sel >= un ? 0x9696aa : 0xffffff, 0x500000, 1);
}

const unsigned *game_render(void) {
    if (state == S_TITLE) draw_title();
    else {
        draw_play();
        if (state == S_PAUSE) {
            rect_a(0, 0, CW - 1, CH - 1, 0, 140);
            panel(30, 46, CW - 31, 114);
            text("PAUSED", CX, 54, 3, 0xffffff, 0x500000, 1);
            text("CENTRE: KEEP GOING", CX, 82, 1, 0x96c8ff, 0, 1);
            text("RETURN: GIVE UP", CX, 94, 1, 0xff7864, 0, 1);
            if (rate_fps) { /* how the device keeps up: frames a second, and drawing time a frame */
                char b[40], *p = num(b, rate_fps);
                p = cat(p, " FPS  "), p = num(p, rate_work / 1000), p = cat(p, ".");
                p = num(p, rate_work / 100 % 10), cat(p, " MS");
                text(b, CX, 104, 1, 0x787890, 0, 1);
            }
        }
        if (state == S_OVER) draw_over();
    }
    return canvas;
}

void game_set_rate(int fps, int work_us) { rate_fps = fps, rate_work = work_us; }

/* ---- for the PC preview and tests ---- */
unsigned game_sounds(void) { unsigned e = sound_ev; sound_ev = 0; return e; }
int game_music(void) { return state == S_START || state == S_GAME || state == S_CLEAR ? 1 : state == S_PAUSE ? 2 : 0; }
int game_sound_mode(void) { return sv.sel & SEL_MUTED ? 2 : sv.sel & SEL_NOMUSIC ? 1 : 0; }
int game_state_id(void) { return state; }
int mock_fx(int what) { if (what == 1) lick_t = 40; return what == 0 ? land_t : what == 2 ? pop_t : lick_t; }
int game_hazard_z(void) { return hazard.type ? hazard.z : -1; }
void game_steer_to_hazard(void) { /* tests: aim for the black floor */
    int dx = hazard.x - player_x, dy = hazard.y - player_y;
    held_up = dy < -500, held_down = dy > 500, held_left = dx < -500, held_right = dx > 500;
}
int game_score(void) { return score; }
void game_cheat_score(int s) { score = s, level = s / FLOORS_LEVEL; }
/* a bot's steering: the wheel and the side buttons toward the platform it should land on */
void game_bot(void) {
    if (state != S_GAME && state != S_START) return;
    floor_t *t = &fl[next_idx];
    if (t->type == FL_NONE) t = 0;
    if (!t) return;
    int dx = t->x + t->vx * 8 - player_x, dy = t->y + t->vy * 8 - player_y;
    held_up = dy < -700, held_down = dy > 700, held_left = dx < -700, held_right = dx > 700;
}
