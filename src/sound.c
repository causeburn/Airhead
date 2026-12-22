/* Sound on the Q2, with no libraries: the game's q2app holds audio=1, so the firmware stops the
 * music player and hands over the output, naming it as our first argument (q2-pod docs/librespot.md):
 * "plughw:0,0" the headphone jack, "usb" a USB DAC (with its volume as a second argument), or
 * "plug:bluealsa", which needs libasound's plugin and so stays silent here. The PCM is driven
 * through the kernel's ALSA ioctls (MIPS numbering), 44.1 kHz stereo, 16 or 32 bits as the card
 * takes. The sounds are IMA ADPCM at 22050 Hz mono in sounds.dat (tools/sounds.py), mapped from
 * the card and decoded as they play. Included by q2.c (uses its sc() and helpers). */

#define SYS_munmap 4091
#define O_NONBLOCK 0x80
#define EAGAIN 11
#define EPIPE 32
#define ESTRPIPE 86
#define IOC(dir, nr, size) (int)((unsigned)(dir) << 29 | (unsigned)(size) << 16 | 0x4100u | (nr))
#define PCM_HW_PARAMS IOC(6, 0x11, 604)
#define PCM_PREPARE IOC(1, 0x40, 0)
#define PCM_DROP IOC(1, 0x43, 0)
#define PCM_DELAY IOC(2, 0x21, 4)
#define PCM_WRITEI IOC(4, 0x50, 12)
#define DAC_MUTE 0xc0044d1f
#define DAC_PCM 0xc0044d1b

enum { NSND = 7, SRC_RATE = 22050 };
static const unsigned char *snd_data;
static unsigned snd_off[NSND], snd_len[NSND];

typedef struct { int on, pos, pred, idx, prev, cur, pitch, vol; unsigned phase; } voice_t; /* pitch, vol: /256 */
static voice_t voices[NSND]; /* one per sound: music, bounce, oh no, crunch, chime, bounce 2, bounce 3 */
static int pcm = -1, dac = -1, pcm_bits = 16, pcm_rate = 44100, soft_gain = 256;
static int pcm_wanted, pcm_card = -1;
static long long pcm_retry_until;

static const short ima_step[89] = { 7,8,9,10,11,12,13,14,16,17,19,21,23,25,28,31,34,37,41,45,50,55,60,66,73,80,88,
    97,107,118,130,143,157,173,190,209,230,253,279,307,337,371,408,449,494,544,598,658,724,796,876,963,1060,1166,
    1282,1411,1552,1707,1878,2066,2272,2499,2749,3024,3327,3660,4026,4428,4871,5358,5894,6484,7132,7845,8630,9493,
    10442,11487,12635,13899,15289,16818,18500,20350,22385,24623,27086,29794,32767 };
static const signed char ima_idx[8] = { -1, -1, -1, -1, 2, 4, 6, 8 };

static unsigned seed = 0x9e3779b9u;
static void voice_start(int i) {
    if (!snd_data || !snd_len[i]) return;
    voice_t *v = &voices[i];
    v->on = 1, v->pos = 0, v->pred = 0, v->idx = 0, v->prev = v->cur = 0, v->phase = 0;
    v->pitch = v->vol = 256;
    if (i == 1 || i >= 5) { /* each bounce a little different: pitch within about 8%, loudness within 20% */
        seed = seed * 1664525u + 1013904223u;
        v->pitch = 236 + (int)(seed >> 24) % 41;
        v->vol = 205 + (int)(seed >> 16 & 255) % 52;
    }
}
/* the next source sample; 0 and the voice off at its end (the music starts over instead) */
static int voice_next(voice_t *v, int i) {
    if (v->pos >= (int)snd_len[i]) {
        if (i != 0) { v->on = 0; return 0; }
        v->pos = 0, v->pred = 0, v->idx = 0;
    }
    int b = snd_data[snd_off[i] + (unsigned)(v->pos >> 1)], code = v->pos & 1 ? b >> 4 : b & 15;
    int step = ima_step[v->idx], diff = step >> 3;
    if (code & 4) diff += step;
    if (code & 2) diff += step >> 1;
    if (code & 1) diff += step >> 2;
    v->pred += code & 8 ? -diff : diff;
    v->pred = v->pred > 32767 ? 32767 : v->pred < -32768 ? -32768 : v->pred;
    v->idx += ima_idx[code & 7];
    v->idx = v->idx < 0 ? 0 : v->idx > 88 ? 88 : v->idx;
    ++v->pos;
    return v->pred;
}

static void sound_load(const char *app_dir) {
    char path[300];
    join(path, app_dir, "/sounds.dat");
    int fd = (int)sc(SYS_open, (long)path, O_CLOEXEC, 0, 0, 0, 0);
    if (fd < 0) return;
    unsigned head[2 + 2 * NSND];
    long n = sc(SYS_read, fd, (long)head, sizeof head, 0, 0, 0);
    long size = 0;
    if (n == (long)sizeof head && head[0] == 0x31534841u && head[1] == NSND) { /* "AHS1" */
        for (int i = 0; i < NSND; ++i) {
            snd_off[i] = head[2 + 2 * i], snd_len[i] = head[3 + 2 * i];
            long end = (long)snd_off[i] + (long)(snd_len[i] + 1) / 2;
            if (end > size) size = end;
        }
        long m = sc(SYS_mmap, 0, size, 1, 2, fd, 0); /* PROT_READ, MAP_PRIVATE */
        if (m > 0 || m < -4096) snd_data = (const unsigned char *)m;
    }
    sc(SYS_close, fd, 0, 0, 0, 0, 0);
}

/* one try at the PCM: 44.1 kHz (48 if not), stereo, interleaved, 16 bits (32 if not) */
static int pcm_open(void) {
    char path[24] = "/dev/snd/pcmC0D0p";
    path[13] = (char)('0' + pcm_card);
    int fd = (int)sc(SYS_open, (long)path, O_RDWR | O_NONBLOCK | O_CLOEXEC, 0, 0, 0, 0);
    if (fd < 0) return 0;
    static const int fmts[2][2] = { { 2, 16 }, { 10, 32 } }; /* S16_LE, S32_LE */
    static const int rates[2] = { 44100, 48000 };
    for (int r = 0; r < 2; ++r)
        for (int f = 0; f < 2; ++f) {
            unsigned p[151]; /* struct snd_pcm_hw_params, 604 bytes */
            memset(p, 0, sizeof p);
            p[1] = 1u << 3;                    /* access: RW interleaved */
            p[1 + 8 + fmts[f][0] / 32] = 1u << (fmts[f][0] % 32);
            p[1 + 16] = 1u;                    /* subformat: standard */
            for (int k = 0; k < 12; ++k) {     /* intervals, from byte 260: min, max, flags */
                unsigned *iv = p + 65 + k * 3;
                iv[0] = 0, iv[1] = ~0u, iv[2] = 0;
            }
            unsigned *ch = p + 65 + 2 * 3, *rt = p + 65 + 3 * 3, *ps = p + 65 + 5 * 3, *bs = p + 65 + 9 * 3;
            ch[0] = ch[1] = 2;
            rt[0] = rt[1] = (unsigned)rates[r];
            ps[0] = 256, ps[1] = 2048;
            bs[0] = 4096, bs[1] = 16384;
            p[128] = ~0u;                      /* rmask: refine everything */
            if (sc(SYS_ioctl, fd, PCM_HW_PARAMS, (long)p, 0, 0, 0) == 0 &&
                sc(SYS_ioctl, fd, PCM_PREPARE, 0, 0, 0, 0) == 0) {
                pcm_bits = fmts[f][1], pcm_rate = rates[r];
                pcm = fd;
                if (pcm_card == 0) { /* the jack: the DAC comes out of mute and into PCM mode */
                    dac = (int)sc(SYS_open, (long)"/dev/shanling_dac", O_RDWR | O_CLOEXEC, 0, 0, 0, 0);
                    int zero = 0;
                    if (dac >= 0) sc(SYS_ioctl, dac, DAC_MUTE, (long)&zero, 0, 0, 0), sc(SYS_ioctl, dac, DAC_PCM, (long)&zero, 0, 0, 0);
                }
                return 1;
            }
        }
    sc(SYS_close, fd, 0, 0, 0, 0, 0);
    return 0;
}

/* the firmware's arguments say where the sound goes */
static void sound_init(int argc, char **argv, const char *app_dir) {
    if (argc < 2) return;
    const char *a = argv[1];
    if (a[0] == 'p' && a[1] == 'l' && a[2] == 'u' && a[3] == 'g' && a[4] == 'h' && a[5] == 'w' && a[6] == ':')
        pcm_card = a[7] >= '0' && a[7] <= '9' ? a[7] - '0' : 0;
    else if (a[0] == 'u' && a[1] == 's' && a[2] == 'b' && !a[3]) {
        pcm_card = 1; /* the USB DAC comes after the Q2's own card */
        if (argc > 2 && argv[2][0] >= '0' && argv[2][0] <= '9') { /* a volume we apply ourselves */
            int v = 0;
            for (const char *q = argv[2]; *q >= '0' && *q <= '9'; ++q) v = v * 10 + *q - '0';
            soft_gain = (v > 100 ? 100 : v) * 256 / 100;
        }
    } else return; /* Bluetooth: no sound */
    sound_load(app_dir);
    if (!snd_data) return;
    pcm_wanted = 1;
    pcm_retry_until = now_us() + 5000000; /* the player lets go of the PCM a moment after it stops */
}

static void sound_close(void) {
    if (pcm >= 0) sc(SYS_ioctl, pcm, PCM_DROP, 0, 0, 0, 0), sc(SYS_close, pcm, 0, 0, 0, 0, 0), pcm = -1;
    if (dac >= 0) {
        int one = 1;
        sc(SYS_ioctl, dac, DAC_MUTE, (long)&one, 0, 0, 0);
        sc(SYS_close, dac, 0, 0, 0, 0, 0), dac = -1;
    }
}

/* each pass of the loop: start what the game asked for, then top the PCM up to about 70 ms ahead */
static void sound_pump(unsigned events, int music, int mode) { /* mode: 0 all, 1 effects only, 2 muted */
    if (!pcm_wanted) return;
    if (pcm < 0) {
        if (now_us() > pcm_retry_until || !pcm_open()) return;
    }
    if (music == 1 && !voices[0].on) voice_start(0); /* the track starts once, then each run picks it up where it stopped */
    if (events & 1u) { /* a bounce: one of the three, at random */
        static const int pick[3] = { 1, 5, 6 };
        seed = seed * 1664525u + 1013904223u;
        voice_start(pick[(seed >> 24) % 3]);
    }
    for (int i = 2; i < 5; ++i)
        if (events & 1u << (i - 1)) voice_start(i);
    long delay = 0;
    if (sc(SYS_ioctl, pcm, PCM_DELAY, (long)&delay, 0, 0, 0) < 0) delay = 0;
    int target = pcm_rate * 70 / 1000, want = target - (int)delay;
    if (want <= 0) return;
    static int buf[2 * 4096];
    if (want > 4096) want = 4096;
    unsigned inc = (unsigned)(((long long)SRC_RATE << 16) / pcm_rate);
    /* the music under the effects; the bounces evened out and set about 10 dB under the music's usual level */
    static const int gain[NSND] = { 110, 8, 50, 71, 230, 16, 8 }; /* oh no and the crunch at about the music's loud moments */
    for (int s = 0; s < want; ++s) {
        int mix = 0;
        for (int i = 0; i < NSND; ++i) {
            voice_t *v = &voices[i];
            if (!v->on || (i == 0 && (music != 1 || mode == 1))) continue;
            v->phase += inc * (unsigned)v->pitch >> 8;
            while (v->phase >= 65536) v->phase -= 65536, v->prev = v->cur, v->cur = voice_next(v, i);
            int x = v->prev + (int)(((long long)(v->cur - v->prev) * (int)v->phase) >> 16);
            mix += (x * gain[i] >> 8) * v->vol >> 8;
        }
        mix = mode == 2 ? 0 : mix * soft_gain >> 8;
        mix = mix > 32767 ? 32767 : mix < -32768 ? -32768 : mix;
        if (pcm_bits == 16) ((short *)buf)[2 * s] = ((short *)buf)[2 * s + 1] = (short)mix;
        else buf[2 * s] = buf[2 * s + 1] = mix * 65536;
    }
    struct { long result; void *buf; unsigned long frames; } x = { 0, buf, (unsigned long)want };
    long r = sc(SYS_ioctl, pcm, PCM_WRITEI, (long)&x, 0, 0, 0);
    if (r == -EPIPE || r == -ESTRPIPE) { /* ran dry: start again */
        sc(SYS_ioctl, pcm, PCM_PREPARE, 0, 0, 0, 0);
        sc(SYS_ioctl, pcm, PCM_WRITEI, (long)&x, 0, 0, 0);
    }
}
