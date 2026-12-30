#ifndef COMMON_H
#define COMMON_H
#include <stdint.h>
#define NBANDS 16
#define NWAVE 512

/* What the music is doing right now. Everything visual reads only this. */
typedef struct {
    float level, bass, mid, treb;   /* 0..1, auto-gained */
    float band[NBANDS];             /* 0..1, low to high */
    float wave[NWAVE];              /* -1..1 */
    double beat;                    /* continuous beat position, integers are kicks */
    float bpm, conf, rms;           /* conf: how sure the tempo tracker is */
    float lead;                     /* seconds the picture runs ahead of the sound that reached us, to cancel the delay */
    int steady;                     /* the loop repeats well enough to show levels ahead of time */
    int live, manual;               /* live: real sound is coming in; manual: tapped tempo */
} Music;
extern Music M;

/* analysis.c: portable, no Windows in it so it can be tested on Linux */
#define RATE 22050
#define HOP 256
void an_init(void);
void an_block(const int16_t *s);          /* HOP mono samples */
void an_frame(double dt);                 /* once per drawn frame */
void an_tap(double now);
void an_tap_clear(void);

float frnd(void);                         /* 0..1 */
int irnd(int n);                          /* 0..n-1 */
#endif
