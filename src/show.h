#ifndef SHOW_H
#define SHOW_H
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0501
#endif
#include <windows.h>
#include "common.h"

/* A 32-bit canvas that GDI can also draw on */
typedef struct { uint32_t *px; int w,h; HDC dc; HBITMAP bm; } Cv;
int  cv_make(Cv *c,int w,int h);
void cv_free(Cv *c);

/* gfx.c: full-screen scenes */
typedef struct {
    const char *name;
    void (*init)(Cv*);
    void (*draw)(Cv*,float dt);
    void (*overlay)(HDC,int w,int h);   /* full-resolution text on top, may be NULL */
    int beats;
} Scene;
extern const Scene scenes[]; extern const int nscenes;
void night_init(Cv*); void night_draw(Cv*,float dt); void drop_init(Cv*); void drop_draw(Cv*,float dt); void guests_init(Cv*); void guests_draw(Cv*,float dt);   /* walk.c */
extern Cv desk;                         /* the desktop as it looked when the scene began */
extern HICON icons[]; extern int nicons;
void gfx_init(void);
void vis_bars(Cv*,float dt);            /* small ones, also used inside windows */
void vis_scope(Cv*,float dt);
void vis_feedback(Cv*,Cv *tmp,float dt);
void draw_flag(Cv*,float x,float y,float s,float wob);
int  countdown_left(void);              /* seconds to midnight, negative after; 9999 = not now */
extern int countdown_test, mark_on;
extern const Scene countdown_scene, listen_scene, sync_scene;

/* desk.c: the real windows */
void desk_init(HINSTANCE);
void act_start(int id); void act_tick(float dt); void act_end(void);
extern const int nacts; const char *act_name(int id);
int act_beats(int id);

/* guest.c: what people send from their phones */
void guest_init(const char *host,int port,const char *dir);
void guest_tick(double t,int visible);  /* QR code, pop-ups; visible: 0 hides them all */
void guest_raise(void);                 /* back on top after a full-screen window appeared */
int  guest_count(void);                 /* visuals in the circle, never played ones included */
int  guest_new(void);                   /* 1 if one has not been on screen yet */
int  guest_start(int fresh);            /* load one: the oldest unplayed, or the longest unseen; 0 = none */
int  guest_over(void);                  /* the one on screen failed, was removed or ran out */
int  guest_desk(void);                  /* the next one wants to see the desktop */
void guest_slow(void); void guest_stop(void); void guest_close(void);
extern const Scene guest_scene; extern char guest_name[80];

extern int SW,SH;                       /* screen size */
extern HINSTANCE hinst;
void logf_(const char *fmt,...);
extern char party[128];                 /* the name shown on screen */
#endif
