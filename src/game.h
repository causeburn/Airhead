/* Airhead!: the game, apart from the device (q2.c) and the PC preview (host.c). */
#ifndef AIRHEAD_GAME_H
#define AIRHEAD_GAME_H
#define CW 188 /* the canvas, shown doubled on the 375 x 320 view */
#define CH 160
#define FW 376 /* the drawn canvas: the screen's pixels, one column more */
#define FH 320
/* the Q2's keys as its input socket names them */
#define KEY_RETURN 170
#define KEY_PLAY 171
#define KEY_CENTRE 218
#define KEY_PREV 222
#define KEY_NEXT 223
#define SAVE_MAGIC 0x41495231u /* "AIR1" */
typedef struct { unsigned magic, best, seen, sel, check; } game_save_t;
#define SEL_HERO 0xffu    /* sel: the picked hero in the low byte */
#define SEL_MUTED 0x100u  /* and this bit: sound muted (the title's speaker button) */
#define SEL_NOMUSIC 0x200u /* or this one: effects only, no music */
int game_sound_mode(void);                   /* 0: all sound, 1: effects only, 2: muted */
enum { SND_BOUNCE = 1, SND_OHNO = 2, SND_CRUNCH = 4, SND_CHIME = 8 };
unsigned game_sounds(void);                  /* the sounds asked for since the last call (SND_*) */
int game_music(void);                        /* 1: the run's music plays, 2: held (paused), 0: off */
void game_init(const game_save_t *loaded, unsigned seed);
void game_input(const char *message);        /* one datagram: "k d 218", "w -12", "t m 100 80" */
int game_step(void);                         /* one 1/60 s frame; non-zero: the player asked to leave */
const unsigned *game_render(void);           /* the FW x FH canvas, 0xFFRRGGBB, stored turned clockwise: */
#define GAME_PX(c, x, y) ((c)[(x) * FH + (FH - 1 - (y))]) /* view (x, y) */
void game_set_rate(int fps, int work_us);    /* the device's frame rate and drawing time, shown when paused */
const game_save_t *game_save(int *dirty);    /* the save, and whether it changed since last asked */
/* the preview's helpers */
int game_state_id(void);
void game_steer_to_hazard(void);
int game_hazard_z(void);                     /* the black floor's depth, -1: none */
int game_score(void);
void game_cheat_score(int score);
void game_bot(void);
#endif
