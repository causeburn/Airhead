/* Airhead! on the Shanling Q2 under Q2 Pod: no libraries, raw MIPS o32 system calls.
 * The start-up and system-call stub, and the framebuffer and input contract, follow
 * Diamond Bond's Buddy (q2-fidget, MIT): /dev/fb0 is the 320 x 375 portrait panel, 32 bpp, two
 * pages, and the 375 x 320 landscape view is stored turned clockwise; input arrives as text
 * datagrams on /tmp/q2-airhead.input.sock (see game.h). */
#include "game.h"

long sc(long n, long a, long b, long c, long d, long e, long f);
__asm__(".text\n.set noreorder\n.globl sc\nsc:\n"
        "move $2, $4\nmove $4, $5\nmove $5, $6\nmove $6, $7\n"
        "lw $7, 16($29)\nlw $8, 20($29)\nlw $9, 24($29)\n"
        "addiu $29, $29, -32\nsw $8, 16($29)\nsw $9, 20($29)\n"
        "syscall\naddiu $29, $29, 32\n"
        "beqz $7, 1f\nnop\nsubu $2, $0, $2\n1: jr $31\nnop\n"
        ".globl __start\n__start:\n"
        "lw $4, 0($29)\naddiu $5, $29, 4\nli $8, -8\nand $29, $29, $8\naddiu $29, $29, -32\n"
        "jal main\nnop\nmove $4, $2\nli $2, 4246\nsyscall\n1: b 1b\nnop\n.set reorder\n");

#define SYS_read 4003
#define SYS_write 4004
#define SYS_open 4005
#define SYS_close 4006
#define SYS_unlink 4010
#define SYS_rename 4038
#define SYS_mkdir 4039
#define SYS_ioctl 4054
#define SYS_mmap 4090
#define SYS_fsync 4118
#define SYS_bind 4169
#define SYS_recv 4175
#define SYS_socket 4183
#define SYS_poll 4188
#define SYS_clock_gettime 4263
#define FBIOGET_VSCREENINFO 0x4600
#define FBIOGET_FSCREENINFO 0x4602
#define FBIOPAN_DISPLAY 0x4606
#define FBIO_WAITFORVSYNC 0x80044620 /* _IOW('F', 0x20, u32) in MIPS numbering */
#define O_RDWR 2
#define O_WRONLY 1
#define O_CREAT 0x100
#define O_TRUNC 0x200
#define O_CLOEXEC 0x80000
#define MSG_DONTWAIT 0x40
#define W 375
#define H 320
#define INPUT_SOCK "/tmp/q2-airhead.input.sock"

void *memset(void *p, int v, __SIZE_TYPE__ n) {
    volatile unsigned char *d = p;
    while (n--) *d++ = (unsigned char)v;
    return p;
}
void *memcpy(void *p, const void *s, __SIZE_TYPE__ n) {
    volatile unsigned char *d = p;
    const unsigned char *q = s;
    if ((((unsigned long)d | (unsigned long)q) & 3) == 0) /* aligned: a word at a time */
        for (; n >= 4; n -= 4, d += 4, q += 4) *(volatile unsigned *)d = *(const unsigned *)q;
    while (n--) *d++ = *q++;
    return p;
}
/* n words, eight at a time: a row of the screen */
static void copy_words(unsigned *d, const unsigned *s, int n) {
    for (; n >= 8; n -= 8, d += 8, s += 8) {
        unsigned a = s[0], b = s[1], c = s[2], e = s[3], f = s[4], g = s[5], h = s[6], i = s[7];
        d[0] = a, d[1] = b, d[2] = c, d[3] = e, d[4] = f, d[5] = g, d[6] = h, d[7] = i;
    }
    while (n--) *d++ = *s++;
}

static long long now_us(void) {
    long ts[2];
    sc(SYS_clock_gettime, 1, (long)ts, 0, 0, 0, 0); /* CLOCK_MONOTONIC */
    return (long long)ts[0] * 1000000 + ts[1] / 1000;
}

/* the app's folder: $Q2_APP_DIR, else the program's own */
static char dir[256], save_path[300], save_tmp[300], user_dir[300];
static void join(char *out, const char *a, const char *b) {
    int n = 0;
    while (*a && n < 280) out[n++] = *a++;
    while (*b && n < 298) out[n++] = *b++;
    out[n] = 0;
}
#include "sound.c"

static void find_dir(int argc, char **argv) {
    for (char **e = argv + argc + 1; *e; ++e) {
        const char *v = *e, *k = "Q2_APP_DIR=";
        while (*k && *v == *k) ++v, ++k;
        if (!*k && *v) {
            int n = 0;
            while (v[n] && n < 255) dir[n] = v[n], ++n;
            dir[n] = 0;
            return;
        }
    }
    const char *p = argc > 0 ? argv[0] : "";
    int n = 0, cut = -1;
    while (p[n] && n < 255) dir[n] = p[n], cut = p[n] == '/' ? n : cut, ++n;
    dir[cut > 0 ? cut : 0] = 0;
    if (cut <= 0) dir[0] = '.', dir[1] = 0;
}
static void load(game_save_t *s) {
    int fd = (int)sc(SYS_open, (long)save_path, O_CLOEXEC, 0, 0, 0, 0);
    if (fd < 0) return;
    if (sc(SYS_read, fd, (long)s, sizeof *s, 0, 0, 0) != (long)sizeof *s) s->magic = 0;
    sc(SYS_close, fd, 0, 0, 0, 0, 0);
}
static void store(const game_save_t *s) {
    sc(SYS_mkdir, (long)user_dir, 0755, 0, 0, 0, 0);
    int fd = (int)sc(SYS_open, (long)save_tmp, O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0644, 0, 0, 0);
    if (fd < 0) return;
    int ok = sc(SYS_write, fd, (long)s, sizeof *s, 0, 0, 0) == (long)sizeof *s && !sc(SYS_fsync, fd, 0, 0, 0, 0, 0);
    if (sc(SYS_close, fd, 0, 0, 0, 0, 0)) ok = 0;
    if (!ok || sc(SYS_rename, (long)save_tmp, (long)save_path, 0, 0, 0, 0)) sc(SYS_unlink, (long)save_tmp, 0, 0, 0, 0, 0);
}

int main(int argc, char **argv) {
    unsigned var[40], fix[17];
#ifdef FAKE_FB /* the emulator test: a file stands in for the panel */
    int fb = (int)sc(SYS_open, (long)"fakefb.bin", O_RDWR | O_CLOEXEC, 0, 0, 0, 0);
    if (fb < 0) return 1;
    memset(var, 0, sizeof var), memset(fix, 0, sizeof fix);
    var[0] = H, var[1] = W, var[3] = 2 * W, var[6] = 32, var[8] = 16, fix[11] = H * 4, fix[5] = 2 * W * H * 4;
#define ioctl_pan(v) 0
#else
    int fb = (int)sc(SYS_open, (long)"/dev/fb0", O_RDWR | O_CLOEXEC, 0, 0, 0, 0);
    if (fb < 0 || sc(SYS_ioctl, fb, FBIOGET_VSCREENINFO, (long)var, 0, 0, 0) ||
        sc(SYS_ioctl, fb, FBIOGET_FSCREENINFO, (long)fix, 0, 0, 0))
        return 1;
#define ioctl_pan(v) sc(SYS_ioctl, fb, FBIOPAN_DISPLAY, (long)(v), 0, 0, 0)
#endif
    unsigned line = fix[11] / 4, y0 = var[5], back = y0 ? 0 : W; /* the page not on show */
    /* the Q2's panel only: 320 x 375 portrait, 32 bpp, red at 16, two pages */
    if (var[0] != H || var[1] != W || var[3] < 2 * W || var[6] != 32 || var[8] != 16 || line < H ||
        2 * W * line * 4 > fix[5])
        return 1;
    unsigned *mem = (unsigned *)sc(SYS_mmap, 0, (long)fix[5], 3, 1, fb, 0); /* RW, MAP_SHARED */
    if ((long)mem < 0 && (long)mem > -4096) return 1;

    struct { unsigned short family; char path[108]; } addr = { 1, INPUT_SOCK }; /* AF_UNIX */
    int sock = (int)sc(SYS_socket, 1, 1, 0, 0, 0, 0); /* SOCK_DGRAM, MIPS numbering */
    sc(SYS_unlink, (long)INPUT_SOCK, 0, 0, 0, 0, 0);
    if (sock >= 0) sc(SYS_bind, sock, (long)&addr, sizeof addr, 0, 0, 0);

    find_dir(argc, argv);
    join(user_dir, dir, "/userdata");
    join(save_path, dir, "/userdata/airhead.sav");
    join(save_tmp, dir, "/userdata/airhead.tmp");
    game_save_t loaded = { 0, 0, 0, 0, 0 };
    load(&loaded);
    game_init(&loaded, (unsigned)now_us());
    sound_init(argc, argv, dir);
    long long last_input = now_us();

    /* Pacing. The Q2's driver makes the page flip (FBIOPAN_DISPLAY) wait for the screen's next
     * refresh, 60 a second; FBIO_WAITFORVSYNC returns at once (q2-pod docs/boot.md). So the loop is
     * locked to the screen by the flip itself: one game step per refresh, and a refresh that was
     * missed (the drawing ran long) is caught up by counting the refreshes that passed. If drawing
     * keeps running long, the loop drops to a steady 30 frames a second, two steps each, which looks
     * smoother than a mix of 60 and 30. If the flip turns out not to wait, a 60 Hz timer paces it. */
    const int period = 16667;
    int synced = 1, half = 0, probe = 0, waited = 0, slow = 0, quick = 0;
    int fps_frames = 0, work_sum = 0;
    long long last = now_us(), next = last, fps_start = last;
    int leave = 0;
    while (!leave) {
        long long t0 = now_us();
        int wait = synced ? 0 : next > t0 ? (int)(next - t0) / 1000 : 0;
        struct { int fd; short events, revents; } p = { sock, 1, 0 };
        sc(SYS_poll, (long)&p, sock >= 0, wait, 0, 0, 0);
        char msg[64];
        for (long n; sock >= 0 && (n = sc(SYS_recv, sock, (long)msg, sizeof msg - 1, MSG_DONTWAIT, 0, 0)) > 0;)
            msg[n] = 0, game_input(msg), last_input = now_us();
        long long t = now_us();
        int steps;
        if (synced) {
            /* refreshes since the last flip came back, rounded: 1 at 60 a second, 2 at 30 */
            int gap = (int)(t - last);
            steps = gap > 10 * period ? 4 : (gap + period / 2) / period;
            steps = steps < 1 ? 1 : steps > 4 ? 4 : steps;
            last = t;
        } else {
            if (t < next) continue;
            steps = 0;
            while (t >= next && steps < 4) ++steps, next += period;
            if (t >= next) next = t + period;
        }
        while (steps--) leave |= game_step();
        sound_pump(game_sounds(), game_music(), game_sound_mode());
        /* with the sound the firmware's idle close is ours: 5 minutes untouched ends the game */
        if (pcm_wanted && t - last_input > 300000000LL) leave = 1;
        const unsigned *c = game_render();
        unsigned *page = mem + back * line;
        for (int vx = 0; vx < W; ++vx) copy_words(page + vx * line, c + vx * H, H);
        int work = (int)(now_us() - t);
        var[5] = back;
        long long f0 = now_us();
        ioctl_pan(var);
        if (half) ioctl_pan(var); /* the same page again: one more refresh */
        long long f1 = now_us();
        back = back ? 0 : W;
        if (synced && probe < 30) { /* does the flip wait for the screen? */
            if (f1 - f0 > 2000) ++waited;
            if (++probe == 30 && waited < 3) synced = 0, next = now_us() + period;
        }
        /* a frame needing most of a refresh to draw risks missing it: half rate after a few */
        if (synced) {
            /* leaky: a long frame adds 4, a short one takes 1, so one hiccup now and then is let be */
            if (work > period - 2500) slow += 4;
            else if (slow > 0) --slow;
            quick = work < period / 2 ? quick + 1 : 0;
            if (!half && slow >= 16) half = 1, slow = 0, quick = 0;
            if (half && quick >= 600) half = 0, slow = 0; /* 20 s of easy frames: try 60 again */
        }
        ++fps_frames, work_sum += work;
        if (f1 - fps_start >= 1000000) {
            int span = (int)(f1 - fps_start) / 1000; /* ms */
            game_set_rate((fps_frames * 1000 + span / 2) / span, work_sum / fps_frames);
            fps_frames = 0, work_sum = 0, fps_start = f1;
        }
        int dirty;
        const game_save_t *s = game_save(&dirty);
        if (dirty) store(s);
    }
    int dirty;
    const game_save_t *s = game_save(&dirty);
    if (dirty) store(s);
    sound_close();
    if (var[5] != y0) var[5] = y0, ioctl_pan(var);
    sc(SYS_unlink, (long)INPUT_SOCK, 0, 0, 0, 0, 0);
    return 0;
}
