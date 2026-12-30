#ifndef SCRIPT_H
#define SCRIPT_H
#include <stdint.h>
/* A guest's visual: a small Lua script in a sandbox. No files, no network, no
 * loading of code; memory, instructions and drawn pixels per frame are capped.
 * Portable, so the server can try a script before it goes to the TV. */
int  vis_load(const char *src,int len);                 /* 0 = refused, see vis_err */
int  vis_draw(uint32_t *px,int w,int h,float dt);       /* 0 = the script failed */
void vis_close(void);
void vis_desk(const uint32_t *px,int w,int h);          /* the desktop picture scripts may use */
void vis_icon(int i,const uint32_t *argb);              /* 32x32, i from 0 */
extern char vis_err[300];
extern int vis_over;                                    /* frames that hit the pixel cap */
#endif
