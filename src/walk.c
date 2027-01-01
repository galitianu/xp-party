/* First-person rides, drawn small and blown up so the pixels show: the night shift,
 * the dropper and the guest list. Everything follows the beats since the scene began. */
#include "show.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#define PI 3.14159265f
#define RGBX(r,g,b) (((uint32_t)(r)<<16)|((uint32_t)(g)<<8)|(uint32_t)(b))
#define SOLID 0x01000000u               /* sprite pixels: 0 is a hole, GLOW shines in the dark */
#define GLOW  0x02000000u
static uint32_t lo[320*240]; static int LW,LH; static float zc[320];
static double b0; static float T;

static inline int ci(int v,int a,int b){ return v<a?a:v>b?b:v; }
static inline float cf(float v,float a,float b){ return v<a?a:v>b?b:v; }
static inline float fr(float v){ return v-floorf(v); }
static inline float smooth(float k){ k=cf(k,0,1); return k*k*(3-2*k); }
static inline uint32_t sc(uint32_t c,int a){ return ((((c&0xff00ff)*a)>>8)&0xff00ff)|((((c&0xff00)*a)>>8)&0xff00); }   /* a: 0..256 */
static inline uint32_t lit(uint32_t c,float k){ return sc(c,ci((int)(k*256),0,256)); }
static inline uint32_t mix(uint32_t a,uint32_t b,float k){ int t=ci((int)(k*256),0,256); return sc(a,256-t)+sc(b,t); }
static inline uint32_t add(uint32_t a,uint32_t b){ int r=(a>>16&255)+(b>>16&255),g=(a>>8&255)+(b>>8&255),l=(a&255)+(b&255); return RGBX(r>255?255:r,g>255?255:g,l>255?255:l); }
static uint32_t hue(float h,float v){ float r=fabsf(fr(h)*6-3)-1,g=2-fabsf(fr(h)*6-2),b=2-fabsf(fr(h)*6-4); return RGBX((int)(cf(r,0,1)*v*255),(int)(cf(g,0,1)*v*255),(int)(cf(b,0,1)*v*255)); }
static inline unsigned hs(int a,int b,int c){ unsigned h=(unsigned)a*374761393u+(unsigned)b*668265263u+(unsigned)c*2147483647u; h=(h^(h>>13))*1274126177u; return h^(h>>16); }
static inline float hf(int a,int b,int c){ return (hs(a,b,c)&0xffff)/65536.0f; }

static int zoom;   /* whole canvas pixels to a pixel, so they all come out square and the same */
static void begin(Cv *c,int w){ zoom=(c->w+w/2)/w; if(zoom<1) zoom=1; while((c->w+zoom-1)/zoom>320||(c->h+zoom-1)/zoom>240) zoom++; LW=(c->w+zoom-1)/zoom; LH=(c->h+zoom-1)/zoom; }
static void start(void){ T=0; b0=floor(M.beat); }
static float beats(float dt,int loop){ double b=M.beat-b0; static double last; T+=dt; if(b<0||(b>last+4&&last>0&&b>4)){ b0=floor(M.beat)-floor(last); b=M.beat-b0; } last=b; while(b>=loop){ b0+=loop; b-=loop; last=b; } return (float)b; }
static void show(Cv *c){ int x,y,w=c->w; for(y=0;y<c->h;y++){ uint32_t *o=c->px+y*w; if(y%zoom) memcpy(o,o-w,w*4); else { const uint32_t *s=lo+y/zoom*LW; int k=0; for(x=0;x<w;x++){ o[x]=*s&0xffffff; if(++k==zoom){ k=0; s++; } } } } }

/* ---- 3x5 letters ---- */
static void letters(int x,int y,int z,uint32_t col,const char *s,int mid){ static const char ch[]="0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZ%:!.-?'"; static const uint16_t gl[]={
        075557,026227,071747,071317,055711,074717,074757,071122,075757,075717,025755,065656,034443,065556,074647,074644,034553,055755,072227,011152,055655,044447,077555,065555,025552,065644,025563,065655,034216,072222,055557,055552,055577,055255,055222,071247,051245,002020,022202,000002,000700,061202,022000};
    int n=(int)strlen(s),i,r,k,a,b; if(mid) x-=(n*4-1)*z/2; for(;*s;s++,x+=4*z){ const char *p=*s==' '?NULL:strchr(ch,*s); if(!p) continue; i=gl[p-ch];
        for(r=0;r<5;r++) for(k=0;k<3;k++) if(i>>((4-r)*3+2-k)&1) for(b=0;b<z;b++) for(a=0;a<z;a++){ int X=x+k*z+a,Y=y+r*z+b; if(X>=0&&Y>=0&&X<LW&&Y<LH) lo[Y*LW+X]=col; } } }
static void text(int x,int y,int z,uint32_t col,const char *s,int mid){ int o=(z+1)/2; letters(x+o,y+o,z,0,s,mid); letters(x,y,z,col,s,mid); }
static void box(int x0,int y0,int x1,int y1,uint32_t v){ int x,y; x0=ci(x0,0,LW);x1=ci(x1,0,LW);y0=ci(y0,0,LH);y1=ci(y1,0,LH); for(y=y0;y<y1;y++) for(x=x0;x<x1;x++) lo[y*LW+x]=v; }

/* ---- a maze to walk through ---- */
#define GZ 19
static uint8_t gm[GZ][GZ]; static float px,py,pa,gx,gy,ga; static int pd; static const int DX[4]={1,0,-1,0},DY[4]={0,1,0,-1};
static void dig(int x,int y){ int o=irnd(4),i,s=irnd(2)?1:3; for(i=0;i<4;i++){ int d=(o+i*s)&3,a=x+DX[d]*2,b=y+DY[d]*2; if(a>0&&b>0&&a<GZ-1&&b<GZ-1&&gm[b][a]){ gm[y+DY[d]][x+DX[d]]=0; gm[b][a]=0; dig(a,b); } } }
static void maze(int open){ int x,y; memset(gm,1,sizeof gm); gm[1][1]=0; dig(1,1); for(y=1;y<GZ-1;y++) for(x=1;x<GZ-1;x++) if(((x^y)&1)&&irnd(100)<open) gm[y][x]=0; px=py=gx=gy=1.5f; pd=gm[1][2]?1:0; pa=ga=pd*PI/2; }
static void walk(float dt,float speed){ float d=ga-pa,l,s; if(fabsf(d)>0.02f){ s=dt*M.bpm/60*PI/2*1.3f; pa+=fabsf(d)<s?d:d>0?s:-s; return; } pa=ga; s=speed*dt; l=sqrtf((gx-px)*(gx-px)+(gy-py)*(gy-py));
    if(l>s){ px+=(gx-px)/l*s; py+=(gy-py)/l*s; return; }
    { static const int go[3][4]={{0,1,3,2},{1,0,3,2},{3,0,1,2}}; int k,t=pd,o=irnd(3),X=(int)gx,Y=(int)gy; px=gx; py=gy; for(k=0;k<4;k++){ t=(pd+go[o][k])&3; if(!gm[Y+DY[t]][X+DX[t]]) break; } k=(t-pd)&3; ga+=k==1?PI/2:k==3?-PI/2:k==2?PI:0; pd=t; gx=X+DX[t]+0.5f; gy=Y+DY[t]+0.5f; } }
/* colours one point: of a wall (kind, cell, u, v down) or of the floor and ceiling (kind 0 and -1) */
typedef uint32_t (*Skin)(int kind,int cx,int cy,float u,float v,float dist,int side);
static uint8_t cone[320*240]; static float torch;   /* the torch's beam on the screen, and how bright it is; below 0 the room is lit */
static void world(Skin skin,float bob,float fogk){ float fx=cosf(pa),fy=sinf(pa),hor=LH*0.5f+bob; int x,y; for(x=0;x<LW;x++){
        float k=(2.0f*x/LW-1)*0.62f*LW/LH,rx=fx-fy*k,ry=fy+fx*k,ax,ay,sx,sy,d,u; int ix=(int)px,iy=(int)py,qx=rx<0?-1:1,qy=ry<0?-1:1,side=0,n=0,kind,y0,y1; float top,hh;
        if(fabsf(rx)<1e-5f) rx=1e-5f; if(fabsf(ry)<1e-5f) ry=1e-5f; ax=fabsf(1/rx); ay=fabsf(1/ry); sx=(qx<0?px-ix:ix+1-px)*ax; sy=(qy<0?py-iy:iy+1-py)*ay;
        do{ if(sx<sy){ sx+=ax; ix+=qx; side=0; } else { sy+=ay; iy+=qy; side=1; } }while(ix>0&&iy>0&&ix<GZ-1&&iy<GZ-1&&!gm[iy][ix]&&++n<60);
        ix=ci(ix,0,GZ-1); iy=ci(iy,0,GZ-1); kind=gm[iy][ix]?gm[iy][ix]:1; d=side?sy-ay:sx-ax; if(d<0.08f) d=0.08f; zc[x]=d; u=side?px+d*rx:py+d*ry; u=fr(u); if(side?ry<0:rx>0) u=1-u; u=0.9999f-u*0.9998f;
        hh=LH/d; top=hor-hh/2; y0=ci((int)top,0,LH); y1=ci((int)(top+hh),0,LH);
        for(y=0;y<LH;y++){ uint32_t c; float r,f; if(y>=y0&&y<y1){ r=d; c=skin(kind,ix,iy,u,cf((y-top)/hh,0,0.9999f),d,side); }
            else { float p=y+0.5f-hor; if(fabsf(p)<0.5f) p=p<0?-0.5f:0.5f; r=0.5f*LH/fabsf(p); { float X=px+r*rx,Y=py+r*ry; c=skin(p<0?-1:0,(int)floorf(X),(int)floorf(Y),fr(X),fr(Y),r,0); } }
            f=1/(1+r*r*fogk); if(c&GLOW) f=f*0.5f+0.5f; else if(torch>=0) f*=0.10f+torch*cone[y*LW+x]*(1/160.0f); lo[y*LW+x]=lit(c&0xffffff,f); } } }
/* a picture standing at X,Y; feet: how high above the floor; size in cells */
static void sprite(const uint32_t *t,int tw,int th,float X,float Y,float feet,float size,float bob,float fogk){ float dx=X-px,dy=Y-py,fx=cosf(pa),fy=sinf(pa),d=dx*fx+dy*fy,s=-dx*fy+dy*fx,hor=LH*0.5f+bob,h,w,x0,y0; int x,y,X0,X1,Y0,Y1; if(d<0.25f) return;
    h=LH/d*size; w=h*tw/th; x0=LW*0.5f*(1+s/d/(0.62f*LW/LH))-w/2; y0=hor+LH/d*(0.5f-feet)-h; X0=ci((int)x0,0,LW); X1=ci((int)(x0+w),0,LW); Y0=ci((int)y0,0,LH); Y1=ci((int)(y0+h),0,LH);
    for(x=X0;x<X1;x++){ int tx=ci((int)((x-x0)/w*tw),0,tw-1); if(zc[x]<d) continue; for(y=Y0;y<Y1;y++){ uint32_t c=t[ci((int)((y-y0)/h*th),0,th-1)*tw+tx]; float f; if(!(c>>24)) continue; f=1/(1+d*d*fogk); if(c&GLOW) f=1; else if(torch>=0) f*=0.10f+torch*cone[y*LW+x]*(1/160.0f); lo[y*LW+x]=lit(c&0xffffff,f); } } }

/* ---- the band: robot mascots, drawn from blobs at any size ---- */
static uint32_t *bp; static int bw,bh; static float bs,box_,boy;
static void blob(float x,float y,float rx,float ry,uint32_t c,int flat){ int i,j,x0,x1,y0,y1; x=x*bs+box_; y=y*bs+boy; rx*=bs; ry*=bs; if(rx<0.5f)rx=0.5f; if(ry<0.5f)ry=0.5f; x0=ci((int)(x-rx),0,bw);x1=ci((int)(x+rx)+1,0,bw);y0=ci((int)(y-ry),0,bh);y1=ci((int)(y+ry)+1,0,bh);
    for(j=y0;j<y1;j++) for(i=x0;i<x1;i++){ float a=(i+0.5f-x)/rx,b=(j+0.5f-y)/ry,r=a*a+b*b; if(r>1) continue; if(flat) bp[j*bw+i]=c; else { float l=0.62f+0.38f*sqrtf(1-r)-0.22f*(a*0.5f+b); l=(int)(cf(l,0.25f,1)*7)/7.0f; l-=((hs(i/((int)bs+1),j/((int)bs+1),7)&7)==0)*0.08f; bp[j*bw+i]=lit(c&0xffffff,l)|SOLID; } } }
static void slab(float x0,float y0,float x1,float y1,uint32_t c){ int i,j,a=ci((int)(x0*bs+box_+0.5f),0,bw),b=ci((int)(x1*bs+box_+0.5f),0,bw),d=ci((int)(y0*bs+boy+0.5f),0,bh),e=ci((int)(y1*bs+boy+0.5f),0,bh); for(j=d;j<e;j++) for(i=a;i<b;i++) bp[j*bw+i]=c; }
/* centred on x=0, head around y=0, feet at y=46, about 40 wide. jaw 0..1, arm -1 down..1 up */
static const uint32_t fur[3][2]={{0x7A4FC0,0xC9B0F0},{0xD07A28,0xF6D8A0},{0x2FA08C,0xB8F0DC}};
static void beast(int k,float jaw,float armL,float armR,float eye,int body){ uint32_t a=fur[k][0],b=fur[k][1],dark=0x181418|SOLID,shine=(eye>0?0xFFF4C0:0x302010)|(eye>0?GLOW:SOLID); int s,i;
    if(body){ for(s=-1;s<=1;s+=2){ float up=s<0?armL:armR; blob(s*6.5f,38,3.4f,6,a,0); blob(s*7.5f,45,5,2.6f,b,0); slab(s*6.5f-2,35.5f,s*6.5f+2,36.5f,dark); blob(s*13.0f,22-up*3,3,3.4f,a,0); blob(s*(14.5f+up),24-up*8,2.6f,5.5f,a,0); blob(s*(15+up*1.5f),29-up*19,3.2f,3.2f,b,0); }
        blob(0,27,11,12,a,0); blob(0,29,7.5f,8.5f,b,0); for(i=0;i<3;i++) blob(0,24+i*4.5f,0.9f,0.9f,dark,1);
        slab(-6,14.5f,-1,18.5f,0xD02038|SOLID); slab(1,14.5f,6,18.5f,0xD02038|SOLID); slab(-1.3f,15.2f,1.3f,17.8f,0xF05068|SOLID); }
    if(k==0) for(s=-1;s<=1;s+=2){ blob(s*13.0f,1,4,9.5f,a,0); blob(s*13.2f,3,2.2f,6.5f,b,0); }                                    /* floppy ears */
    else if(k==1) for(s=-1;s<=1;s+=2) for(i=0;i<9;i++) slab(s*9.0f-i*0.55f,-20+i,s*9.0f+i*0.55f,-19+i,((i>3?b:a)&0xffffff)|SOLID);   /* pointed ones */
    else for(s=-1;s<=1;s+=2) blob(s*7.5f,-11,5,5,a,0);                                                                           /* eyes on top */
    blob(0,8+jaw*5,8.5f,4.8f,a,0); blob(0,6.5f+jaw*2.5f,7,2.5f+jaw*3,0x200810|SOLID,1); for(i=-2;i<=2;i++) slab(i*2.6f-0.9f,7.5f+jaw*5,i*2.6f+0.9f,9.4f+jaw*5,0xE8E4D0|SOLID);
    blob(0,-1.5f,13,11.5f,a,0); blob(0,3.5f,8.5f,4.6f,b,0); for(i=-3;i<=3;i++) slab(i*2.2f-0.8f,6.6f,i*2.2f+0.8f,8.4f,0xF0ECD8|SOLID); blob(0,1,2.4f,1.7f,dark,1);
    for(s=-1;s<=1;s+=2){ float ey=k==2?-9:-4; blob(s*5.4f,ey,3.6f,3.6f,dark,1); blob(s*5.4f,ey,2.8f,2.8f,(eye>0?0xF4F0E0:0x201820)|SOLID,1); blob(s*5.4f,ey,1.3f,1.3f,shine,1); if(eye>0) slab(s*5.4f-0.5f,ey-0.5f,s*5.4f+0.5f,ey+0.5f,0xFF3020|GLOW); }
    slab(-14.5f,-6,-12,3,0x303038|SOLID); slab(12,-6,14.5f,3,0x303038|SOLID); for(i=-12;i<=12;i++){ float y=-13.5f+i*i*0.045f; slab(i-0.6f,y-1,i+0.6f,y+0.8f,0x404048|SOLID); } }   /* headphones: they are here for the music */
static uint32_t mascot[80*104],face[32*32];
static void cast_(uint32_t *t,int w,int h,float s,float x,float y){ bp=t; bw=w; bh=h; bs=s; box_=x; boy=y; }

/* ---- the night shift ---- */
static float sx_,sy_; static int sk,son,swhen;
static uint32_t night_skin(int kind,int cx,int cy,float u,float v,float d,int side){ int a=(int)(u*32),b=(int)(v*32),n=(int)(hs(cx*32+a,cy*32+b,kind)&31); (void)d;
    if(kind==0){ int q=((int)(u*2)^(int)(v*2))&1; n=n*2/3; return q?RGBX(150+n,145+n,140+n):RGBX(34+n,26+n,38+n); }
    if(kind==-1){ if((a&15)==0||(b&15)==0) return 0x141018; return RGBX(46+n/2,42+n/2,52+n/2); }
    if(kind==3&&a>7&&a<24&&b>5){ static const int e[2]={12,19}; int k; if(a==8||a==23||b==6) return 0x585060; for(k=0;k<2;k++) if(b>10&&b<13&&(a==e[k]||a==e[k]+1)&&fr((float)(M.beat*0.25)+cx*0.37f)>0.12f) return 0xFFB040|GLOW; return 0x020104; }   /* a dark doorway with company */
    if(kind==2&&a>5&&a<26&&b>4&&b<20){ if(a==6||a==25||b==5||b==19) return 0xC8B070; { uint32_t f=face[(b-5)*2*32+(a-6)*32/19]; return f>>24?f&0xffffff:RGBX(170,40+n,60); } }          /* a poster of the band */
    if(b>=20&&b<22) return 0x9A2030; if(b>=22&&b<28) return (((a>>1)>>1)+((b-22)/3))&1?RGBX(170+n,166+n,160+n):RGBX(22,20,26); if(b>=28) return RGBX(40+n/2,30+n/2,44+n/2);
    n+=(int)(hs(cx*32+a,cy,3)&15)*(b>8); return side?RGBX(74-n/2,66-n/2,104-n):RGBX(86-n/2,76-n/2,118-n); }
void night_init(Cv *c){ int x,y,k; start(); begin(c,240); maze(16); for(y=0;y<GZ;y++) for(x=0;x<GZ;x++) if(gm[y][x]){ k=irnd(9); gm[y][x]=k==0?2:k==1?3:1; } son=0; swhen=-1;
    memset(face,0,sizeof face); cast_(face,32,32,0.98f,16,17); beast(irnd(3),0.2f,0,0,1,0);
    for(y=0;y<LH;y++) for(x=0;x<LW;x++){ float a=(x-LW*0.5f)/(LH*0.62f),b=(y-LH*0.52f)/(LH*0.62f),r=a*a+b*b; cone[y*LW+x]=(uint8_t)(255*cf(1.15f-r,0,1)); } }
static void snow(float k){ int i,n=LW*LH; unsigned s=(unsigned)irnd(1<<30)|1; int a=(int)(k*256); for(i=0;i<n;i++){ s=s*1664525u+1013904223u; { int g=s>>25; lo[i]=sc(lo[i],256-a)+sc(RGBX(g,g,g),a); } } }
static void hud(float b){ char t[24]; int h=(int)(b/8),bat=(int)(99-b*2.2f); if(h>5) h=5; wsprintfA(t,"%d AM",h?h:12); text(LW-8-(int)strlen(t)*8,8,2,0xD8E0D8,t,0); text(LW-8-8*4,22,1,0x9AA89A,"NIGHT 31",0); wsprintfA(t,"BATTERY %d%%",ci(bat,1,99)); text(8,LH-13,1,bat<30&&fr(b)<0.5f?0xF04030:0xB0C0B0,t,0); if(fr(b/2)<0.6f) box(8,9,12,13,0xE02020); text(15,8,1,0xD8E0D8,"REC",0);
    box(4,4,14,5,0x8A948A);box(4,4,5,14,0x8A948A);box(LW-14,4,LW-4,5,0x8A948A);box(LW-5,4,LW-4,14,0x8A948A);box(4,LH-5,14,LH-4,0x8A948A);box(4,LH-14,5,LH-4,0x8A948A);box(LW-14,LH-5,LW-4,LH-4,0x8A948A);box(LW-5,LH-14,LW-4,LH-4,0x8A948A); }
static void stage(float b,float dt){ int x,y,k,fl=LH*70/100; float kick=expf(-5*fr(b)); (void)dt;
    for(y=0;y<LH;y++) for(x=0;x<LW;x++){ if(y<fl){ float f=0.5f+0.5f*sinf(x*0.33f+sinf(y*0.05f+b*0.4f)); lo[y*LW+x]=RGBX((int)(60+70*f),(int)(8+10*f),(int)(24+18*f)); } else lo[y*LW+x]=((x*8/LW*3+(y-fl)/7)&1)?0x6A4424:0x5A381C; }
    for(k=0;k<5;k++){ float a=sinf(b*0.7f+k*1.7f)*0.7f; uint32_t col=hue(k*0.2f+b/16,0.20f+0.22f*kick); for(y=0;y<LH;y++){ int m=(int)(LW*0.5f+(y+8)*a*1.4f),w=3+y/7; for(x=ci(m-w,0,LW);x<ci(m+w,0,LW);x++) lo[y*LW+x]=add(lo[y*LW+x],col); } }
    for(y=-13;y<=13;y++) for(x=-13;x<=13;x++) if(x*x+y*y<170){ int X=LW/2+x,Y=17+y; if(Y>=0) lo[Y*LW+X]=hf((x+26+(int)(b*4))/3,(y+26)/3,(int)b)>0.7f?0xFFFFFF:RGBX(110+x*4,120+x*4,150+x*4); }
    for(k=0;k<3;k++){ int who=k==1?0:k==0?1:2; float ph=b+(k==1?0:0.5f),hop=4*fr(ph)*(1-fr(ph)),up=((int)floorf(b)+k)&1?1:-0.6f,s=LH/(k==1?64.0f:74.0f); cast_(lo,LW,LH,s,LW*(0.5f+(k-1)*0.31f)+sinf(b*PI/2+k)*3,(k==1?LH*0.36f:LH*0.33f)-hop*LH*0.055f); beast(who,0.25f+0.75f*M.bass*(1-fr(b)),up,-up,1,1); }
    text(LW/2,LH-24,3,((int)b&1)?0xFFFFFF:0xFFE060,b<4?"6 AM":((int)(b/4)&1)?"SHIFT OVER":"EVERYBODY DANCE",1); }
void night_draw(Cv *c,float dt){ float b=beats(dt,64),k=fr(b),bob,dark; int i,x,y; begin(c,240);
    if(b>=48){ stage(b-48,dt); if(b<49) snow(1-k); }
    else if(b>=45){ float r=(b-45)/3,j=1-r,z=LH/38.0f*(0.55f+0.75f*smooth((b-45)*2.5f)); memset(lo,0,sizeof lo); for(y=0;y<LH;y++) for(x=0;x<LW;x++) lo[y*LW+x]=sc(0x501018,ci(cone[y*LW+x],0,255)); cast_(lo,LW,LH,z,LW*0.5f+(frnd()-0.5f)*12*j,LH*0.42f+(frnd()-0.5f)*10*j); beast(sk,0.75f+0.35f*sinf(T*38)*j,1,1,1,1); snow(0.08f+0.7f*smooth((b-47)*1.2f)); }   /* got you */
    else { int bar=(int)(b/8); float in=b-bar*8; dark=in<1&&bar>0?0.0f:1; if(b>=40) dark=0;        /* at every eighth beat the light goes out for one beat */
        walk(dt*(dark?1:0.35f),M.bpm/60*0.62f*(0.8f+0.4f*M.bass)); bob=sinf(b*PI)*LH*0.014f; torch=dark*(0.8f+0.2f*M.bass)*(hf((int)(T*17),3,1)<0.1f?0.55f:1)*(in>7.4f?0.4f+0.6f*(((int)(T*20))&1):1);
        if(swhen!=bar&&(bar>0)){ int n=0,X=(int)gx,Y=(int)gy,want=6-bar; swhen=bar; while(n<want&&!gm[Y+DY[pd]][X+DX[pd]]){ X+=DX[pd]; Y+=DY[pd]; n++; } sk=irnd(3); sx_=X+0.5f; sy_=Y+0.5f; son=n>0; }   /* and somebody has moved */
        if(b<40) world(night_skin,bob,0.05f); else { memset(lo,0,sizeof lo); for(i=0;i<LW;i++) zc[i]=99; }
        if(son&&b<40){ float d=sqrtf((sx_-px)*(sx_-px)+(sy_-py)*(sy_-py)); if(d<1.35f&&dark) son=0; else { memset(mascot,0,sizeof mascot); cast_(mascot,80,104,1.5f,40,32); beast(sk,0.15f+0.5f*M.bass,-1,-0.8f,1,1); sprite(mascot,80,104,sx_,sy_,0,0.92f,bob,0.05f); } }
        if(b>=40){ float n=(b-40)/5,s=0.25f+0.9f*(floorf(n*5)+smooth(k*3))/5; int e; for(e=-1;e<=1;e+=2){ cast_(lo,LW,LH,LH/38.0f*s,LW*0.5f,LH*0.42f); if(!(k>0.82f&&((int)b&1))){ blob(e*5.4f,-4,2.4f,2.4f,0x503818,1); blob(e*5.4f,-4,1.3f,1.3f,0xFFF4C0,1); slab(e*5.4f-0.5f,-4.5f,e*5.4f+0.5f,-3.5f,0xFF3020); } } if(b>42) text(LW/2,LH-40,2,lit(0xC0C8C0,cf((b-42),0,1)),"IT HEARD THE BASS",1); }   /* only its eyes, a step closer on each kick */
        snow(0.05f+0.35f*(in<0.25f&&bar>0)); hud(b); }
    for(y=0;y<LH;y+=2) for(x=0;x<LW;x++) lo[y*LW+x]=sc(lo[y*LW+x],214); show(c); }

/* ---- the dropper ---- */
enum { STONE,COBBLE,DIRT,GRASS,PLANK,LOG,LEAF,GEM,GOLD,LAMP,HOT,EMBER,COAL,LAVA,SEA,SEAB,LANT,SAND,WOOL,VOID_,STARS,NTEX=STARS+1 };
static uint32_t tx[NTEX][256]; static int texed;
static void textures(void){ int t,x,y; if(texed) return; texed=1; for(t=0;t<NTEX;t++) for(y=0;y<16;y++) for(x=0;x<16;x++){ int n=hs(x,y,t)&31,m=hs(x/2,y/2,t+50)&31,r=0,g=0,b=0; uint32_t q=0;
        switch(t){ case STONE: case GEM: case GOLD: case COAL: r=g=b=104+n/2+m/2; if(t!=STONE&&hf(x/3,y/3,t+9)>0.72f&&x>1&&y>1&&x<14&&y<14){ if(t==GEM){ r=80+n; g=225; b=220; } else if(t==GOLD){ r=245; g=205-n; b=60; } else r=g=b=36+n/2; } break;
            case COBBLE: { int e=((x+(y/5&1)*4)%8)==0||y%5==0; r=g=b=e?66+n/2:110+m; } break;
            case DIRT: r=122+n/2+m/3; g=84+n/2; b=56+n/3; break; case GRASS: r=88+n; g=152+n+m/2; b=54+n/2; break;
            case PLANK: { int e=y%4==3||((x+(y/4)*5)%16==0); r=e?96:164+n/2; g=e?70:128+n/2; b=e?38:74+n/3; } break;
            case LOG: { int e=(x+(m>24))%4==0; r=e?64:100+n/2; g=e?48:78+n/3; b=e?28:46+n/4; } break;
            case LEAF: r=36+n; g=92+n*2; b=28+n/2; if(n>27){ r=230; g=90; b=140; } break;
            case LAMP: q=(x==0||y==0||x==15||y==15)?0x8A6430:RGBX(255,210+n,110+m*2)|GLOW; break;
            case HOT: r=108+n+m/2; g=36+n/2; b=36+n/2; break; case EMBER: r=70+n/2; g=30+n/3; b=34+n/3; if(m>25) q=RGBX(255,120+n*2,30)|GLOW; break;
            case LAVA: q=RGBX(255-n/2,110+m*3,20+n/2)|GLOW; break;
            case SEA: r=70+m; g=140+n+m/2; b=130+n; if(((x+y)%7)==0){ r=50;g=104;b=104; } break; case SEAB: { int e=x%8==0||y%8==0; r=e?40:84+n/2; g=e?86:160+n; b=e?84:148+n; } break;
            case LANT: q=(x==0||y==0||x==15||y==15)?0x88B0A8:RGBX(200+n,240,230+n/2)|GLOW; break; case SAND: r=214+n/2; g=200+n/2; b=150+n/2; break;
            case WOOL: r=g=b=206+n/2+((x+y)&1)*14; break; case VOID_: r=26+n/3; g=16+n/4; b=42+n/2; if((x+y*3)%11==0){ r+=22; b+=36; } break;
            case STARS: r=10; g=8; b=20; if(n>29) q=RGBX(230,220,255)|GLOW; break; }
        tx[t][y*16+x]=q?q:RGBX(ci(r,0,255),ci(g,0,255),ci(b,0,255)); } }
typedef struct { const char *name; uint8_t wall[4],deck[3]; uint32_t fog; int dye; } Shaft;
static const Shaft shafts[]={ {"THE OLD MINE",{STONE,COBBLE,GEM,LAMP},{PLANK,LOG,GRASS},0x10141C,0},{"THE FURNACE",{HOT,HOT,EMBER,LAMP},{COAL,EMBER,LAVA},0x3A0E08,0},{"DEEP SEA",{SEA,SEAB,SAND,LANT},{SEAB,SAND,LANT},0x062C40,0},{"WOOL FACTORY",{WOOL,WOOL,WOOL,LAMP},{WOOL,WOOL,LAMP},0x201030,1},{"NOWHERE",{VOID_,VOID_,STARS,STARS},{WOOL,VOID_,LAMP},0x04020A,1},{"JUNGLE",{LEAF,LOG,DIRT,LEAF},{GRASS,LOG,GOLD},0x0C2410,0} };
#define DECKS 14
#define GAP 12
static uint8_t deck[DECKS+1][9][9]; static float hx[DECKS+2],hy[DECKS+2]; static int shaft,lap; static float roll;
static void level(void){ int i,x,y; shaft=(shaft+1+irnd((int)(sizeof shafts/sizeof *shafts)-1))%(int)(sizeof shafts/sizeof *shafts); memset(deck,0,sizeof deck); hx[0]=hy[0]=0;
    for(i=1;i<=DECKS;i++){ int a,b,kind=irnd(6),s=irnd(9999); do{ a=1+irnd(7); b=1+irnd(7); }while(i>1&&abs(a-4-(int)hx[i-1])+abs(b-4-(int)hy[i-1])<3); if(i==DECKS) a=b=4; hx[i]=(float)(a-4); hy[i]=(float)(b-4);
        if(i<DECKS) for(y=0;y<9;y++) for(x=0;x<9;x++){ int o=0; switch(kind){ case 0: o=1; break; case 1: o=x==(a+3)%9||y==(b+3)%9||x==(a+6)%9||y==(b+6)%9; break; case 2: o=hf(x,y,s)<0.42f; break; case 3: o=(a>4?x<a-1:x>a+1)||(b>4?y<b-2:y>b+2); break; case 4: o=(x+y)&1; break; case 5: o=!(x%3==1&&y%3==1); break; }
            if(abs(x-a)<=1&&abs(y-b)<=1) o=0; if(o) deck[i][y][x]=(uint8_t)(1+(hf(x/2,y/2,s+1)<0.62f?0:hf(x,y,s+2)<0.7f?1:2)); } }
    hx[DECKS+1]=hx[DECKS]; hy[DECKS+1]=hy[DECKS]; }
static inline uint32_t dye(uint32_t c,int k,int on){ return on&&!(c&GLOW)?lit(mix(hue(k*0.0833f,0.95f),0xD0D0D0,0.24f),(c&255)/255.0f):c; }
void drop_init(Cv *c){ start(); begin(c,320); textures(); lap=-1; roll=frnd()*6; (void)c; }
static void hearts(int y){ static const uint8_t h[7]={0x36,0x7F,0x7F,0x7F,0x3E,0x1C,0x08}; int i,a,b,j=y-(int)(3*expf(-6*fr((float)M.beat))); for(i=0;i<10;i++) for(b=0;b<7;b++) for(a=0;a<7;a++) if(h[b]>>(6-a)&1){ int X=LW/2-45+i*9+a,Y=j+b+(i&1); if(Y>=0&&Y<LH) lo[Y*LW+X]=a==1&&b==1?0xFFC0C0:0xE02828; } }
void drop_draw(Cv *c,float dt){ float b=beats(dt,64),cx,cy,z,k,f,cr,sr,q; int l=(int)(b/32),x,y,i,seg; const Shaft *s; char t[24]; begin(c,320); if(l!=lap){ lap=l; level(); } s=&shafts[shaft]; b-=l*32; f=LH*0.62f;
    if(b>=28){ /* in the water */ float u=(b-28)/4; for(y=0;y<LH;y++) for(x=0;x<LW;x++){ float w=sinf(x*0.07f+T*2+sinf(y*0.06f-T)*2)+sinf(y*0.09f-x*0.03f+T*1.6f); float g=cf(1-(float)y/LH,0,1); w=w>1.2f?(w-1.2f)*0.6f:0; lo[y*LW+x]=mix(RGBX(8,40+(int)(70*g),110+(int)(90*g)),0xC0F0FF,w*g); }
        for(i=0;i<70;i++){ float a=hf(i,1,lap)*6.283f,r=smooth(u*1.5f)*(0.2f+hf(i,2,lap))*LW*0.6f; int X=(int)(LW/2+cosf(a)*r),Y=(int)(LH*0.6f+sinf(a)*r*0.5f-u*LH*(0.3f+hf(i,3,lap))),n=1+(int)(hf(i,4,lap)*4); box(X,Y,X+n,Y+n,0xE8FAFF); }
        text(LW/2,LH/2-14,5,0xFFFFFF,"SPLASH!",1); text(LW/2,LH/2+20,2,0xFFE060,"NOTHING BROKEN",1); hearts(LH-16); show(c); return; }
    z=GAP/2.0f*(b+0.55f*sinf(2*PI*b)/(2*PI)); q=b/2; seg=ci((int)q,0,DECKS); k=smooth((q-seg-0.12f)/0.74f); cx=hx[seg]+(hx[seg+1]-hx[seg])*k; cy=hy[seg]+(hy[seg+1]-hy[seg])*k; cx=cf(cx,-3.4f,3.4f); cy=cf(cy,-3.4f,3.4f);   /* through the middle of every gap, on the kick */
    { float a=roll+sinf(b*0.11f+lap)*1.3f; cr=cosf(a); sr=sinf(a); }
    for(y=0;y<LH;y++) for(x=0;x<LW;x++){ float U=(x+0.5f-LW*0.5f)/f,V=(y+0.5f-LH*0.5f)/f,u=U*cr-V*sr,v=U*sr+V*cr,ax,ay,tw,hit=0,shade=1; uint32_t col=0; int d,done=0; if(fabsf(u)<1e-4f)u=1e-4f; if(fabsf(v)<1e-4f)v=1e-4f; ax=((u>0?4.5f:-4.5f)-cx)/u; ay=((v>0?4.5f:-4.5f)-cy)/v; tw=ax<ay?ax:ay;
        for(d=seg;d<=DECKS&&!done;d++){ float t0=d*GAP-z,t1=t0+1,X,Y,nx,ny; int gx_,gy_,e; if(d<1||t1<0.02f) continue; if(t0>=tw||t0>80) break; if(d==DECKS){ float w; X=cx+u*t0; Y=cy+v*t0; w=sinf(X*2+T*3)+sinf(Y*2.3f-T*2.4f); col=mix(0x1850C0,0x80D0FF,0.25f+0.2f*(int)(w*2)*0.5f)|GLOW; hit=t0; done=1; break; }
            if(t0<0.02f) t0=0.02f; X=cx+u*t0+4.5f; Y=cy+v*t0+4.5f; gx_=ci((int)X,0,8); gy_=ci((int)Y,0,8);
            if((e=deck[d][gy_][gx_])!=0){ if(d*GAP-z>0){ col=dye(tx[s->deck[e-1]][((int)(fr(Y)*16))*16+(int)(fr(X)*16)],d*5+(gx_+gy_)/2,s->dye&&s->deck[e-1]==WOOL); hit=t0; } else { col=0; hit=t0; } done=1; break; }
            nx=((u>0?gx_+1:gx_)-X)/u; ny=((v>0?gy_+1:gy_)-Y)/v;                                     /* and along the sides of its blocks */
            while(1){ float st=nx<ny?nx:ny,tt=t0+st,g; int sd=nx<ny; if(tt>=t1||tt>=tw) break; if(sd){ gx_+=u>0?1:-1; nx+=fabsf(1/u); } else { gy_+=v>0?1:-1; ny+=fabsf(1/v); } if(gx_<0||gy_<0||gx_>8||gy_>8) break;
                if((e=deck[d][gy_][gx_])!=0){ g=fr(sd?Y+v*st:X+u*st); col=dye(tx[s->deck[e-1]][ci((int)((tt-(d*GAP-z))*16),0,15)*16+(int)(g*15.99f)],d*5+(gx_+gy_)/2,s->dye&&s->deck[e-1]==WOOL); hit=tt; shade=sd?0.62f:0.75f; done=1; break; } } }
        if(!done){ int sd=ax<ay,face_=sd?(u>0):(v>0)+2,bz,bl,w,r; float Z=z+tw,L=(sd?cy+v*tw:cx+u*tw)+4.5f; bz=(int)floorf(Z); bl=ci((int)L,0,8); hit=tw; if(tw<80){ r=hs(bz,bl,face_*7+shaft)&255; w=s->wall[r<150?0:r<215?1:r<240?2:3]; if(bz%GAP==0) w=s->wall[1]; col=dye(tx[w][(int)(fr(Z)*16)*16+ci((int)(fr(L)*16),0,15)],bz/3+face_*3,s->dye&&w==WOOL); shade=sd?0.8f:0.95f; } }
        { float g=hit>70?0:1/(1+hit*hit*0.0016f+hit*0.012f); uint32_t o=col&0xffffff; if(col&GLOW) g=g*0.6f+0.4f*(0.6f+0.4f*M.bass)*(hit<70); lo[y*LW+x]=mix(s->fog,lit(o,shade),g); } }
    for(i=0;i<46;i++){ float X=hf(i,7,1)*9-4.5f-cx,Y=hf(i,8,1)*9-4.5f-cy,Z=fr(hf(i,9,1)-z/30)*30,a,e; int m; if(Z<0.6f) continue; a=(X*cr+Y*sr)*f/Z+LW*0.5f; e=(-X*sr+Y*cr)*f/Z+LH*0.5f; m=1+(Z<6); if(a>=0&&e>=0&&a<LW-2&&e<LH-2) box((int)a,(int)e,(int)a+m,(int)e+m,mix(s->fog,0xFFFFFF,cf(1-Z/30,0,0.8f))); }
    if(b<4){ text(LW/2,LH/2-16,2,0xFFFFFF,l?"LEVEL 2":"LEVEL 1",1); text(LW/2,LH/2,4,0xFFE060,s->name,1); }
    wsprintfA(t,"%d BLOCKS TO GO",ci(GAP*DECKS-(int)z,0,999)); text(LW/2,LH-7,1,0xE8E8E8,t,1); hearts(LH-17); show(c); }

/* ---- the worst guest list in history ---- 
 * A satire: heads of state and tyrants as pixel puppets who can't dance, each with a joke at their
 * own expense. No insignia, no salutes, no flags; keep it that way. */
enum { TRUMP,PUTIN,XI,BIBI,ADOLF,CEAU,STALIN,KIM,MAO,DUCE,GADDAFI,NAPOLEON,LENIN,SADDAM,NP };
typedef struct { const char *name,*joke; uint32_t skin,hair,suit,tie; float wide; int collar; } Guest;
static const Guest who[NP]={
    {"TRUMP","BEST DANCER. EVERYBODY SAYS SO",0xEE9A58,0xF2CE62,0x1C2A54,0xD81C24,1.06f,0},{"PUTIN","SAID HE'D ONLY STAY 3 DAYS",0xEBC6A6,0xA8844E,0x20222C,0x7A1830,0.95f,0},
    {"XI JINPING","DO NOT MENTION THE BEAR",0xE8BC8C,0x34323E,0x1E2C4A,0x3868C0,1.14f,0},{"NETANYAHU","REFUSES TO LEAVE THE FLOOR",0xE2B48E,0xD0D2D6,0x26303E,0x3E78D8,1.04f,0},
    {"HITLER","WORST GUEST IN HISTORY",0xE6C2A4,0x1C1612,0x6E5638,0x18181A,0.94f,0},{"CEAUSESCU","TURNED THE HEATING OFF",0xE0B490,0x9A9898,0x343030,0x8C2430,1.0f,0},
    {"STALIN","DELETED YOU FROM THE PHOTO",0xDAAE88,0x2A2220,0x6A7058,0,1.0f,1},{"KIM JONG UN","WON WITH 100% OF THE VOTES",0xEEC49A,0x32323E,0x34343E,0,1.22f,1},
    {"MAO","A GREAT LEAP SIDEWAYS",0xE6B886,0x36323A,0x74806E,0,1.12f,1},{"MUSSOLINI","THE BASS RUNS ON TIME",0xDCAA80,0x4A3C34,0x5A5C60,0x1E1E22,1.08f,0},
    {"GADDAFI","BROUGHT HIS OWN TENT",0xB47C50,0x1A1412,0xA06A2C,0,1.0f,2},{"NAPOLEON","NOT EVEN THAT SHORT",0xF0CCAE,0x3A2A20,0x20346E,0xF0ECE0,0.98f,3},
    {"LENIN","HASN'T MOVED SINCE 1924",0xE6BA94,0x8A5A34,0x34323A,0x4A5470,0.96f,0},{"SADDAM","FOUND UNDER THE DJ BOOTH",0xC48E60,0x302824,0x4E5638,0,1.02f,1} };
static uint32_t puppet[NP][96*128],djp[96*128]; static uint8_t drawn[NP]; static int order[NP]; static float hw_;
static float headw(float y,float grow){ float q=y/(11+grow); q=1-q*q; return q>0?(9.5f*hw_+grow)*sqrtf(q):0; }
static uint32_t strand(uint32_t c,float a,int k){ return lit(c,0.78f+0.22f*hf((int)(a*3),k,5))|SOLID; }
static void hair(float y0,float y1,float grow,uint32_t c){ float y; for(y=y0;y<y1;y+=0.55f){ float w=headw(y,grow); slab(-w,y,w,y+0.6f,strand(c,y,1)); } }
static void sides(float y0,float y1,float in,uint32_t c){ float y; for(y=y0;y<y1;y+=0.55f){ float w=headw(y,0.9f); slab(-w,y,-w+in,y+0.6f,strand(c,y,2)); slab(w-in,y,w,y+0.6f,strand(c,y,3)); } }
static void arm(int s,float a,uint32_t c,uint32_t skin,uint32_t stick){ float ex=16+fabsf(a),ey=27-7*a,hx_=15.5f+2*a,hy_=34-16*(a+1); int i; for(i=0;i<=4;i++){ float k=i/4.0f; blob(s*(10.5f+(ex-10.5f)*k),19+(ey-19)*k,2.7f,2.7f,c,0); } for(i=1;i<=4;i++){ float k=i/4.0f; blob(s*(ex+(hx_-ex)*k),ey+(hy_-ey)*k,2.4f,2.4f,c,0); } if(stick) slab(s*hx_-0.7f,hy_-8,s*hx_+0.7f,hy_-1,stick|GLOW); blob(s*hx_,hy_,2.3f,2.3f,skin,0); }
static void person(int k,float jaw,float aL,float aR,float nod,float step){ const Guest *g=&who[k]; uint32_t skin=g->skin,dark=0x141218|SOLID,h=g->hair,shade=lit(skin,0.84f),white=0xF0EEE6|SOLID; int s,i; float w,y; hw_=g->wide; w=hw_;
    for(s=-1;s<=1;s+=2){ float up=cf(s*step,0,1); blob(s*4.6f,37-up*2,3.4f,6.5f,k==NAPOLEON?0xE8E4D8:lit(g->suit,0.8f),0); blob(s*5.6f,44.5f-up*4,4.2f,2,0x1A1614,0); }
    blob(0,27,10.5f*(0.6f+0.4f*w),10.5f,g->suit,0); blob(0,19,11.5f,4.6f,g->suit,0);
    if(g->collar==0){ for(i=0;i<9;i++) slab(-(9-i)*0.55f,14+i*1.1f,(9-i)*0.55f,15.2f+i*1.1f,white); { float len=k==TRUMP?35:26; for(y=15;y<len;y+=0.8f) slab(-0.8f-(y-15)*0.07f,y,0.8f+(y-15)*0.07f,y+0.9f,lit(g->tie,((int)y&3)?1:0.85f)|SOLID); } }
    else if(g->collar==1){ slab(-4.5f,12.5f,4.5f,15.5f,lit(g->suit,1.0f)|SOLID); slab(-0.4f,12.5f,0.4f,36,lit(g->suit,0.6f)|SOLID); for(i=0;i<4;i++) blob(1.4f,18+i*4.6f,0.7f,0.7f,0xC8B070|SOLID,1); for(s=-1;s<=1;s+=2) slab(s*5.5f-2.2f,21,s*5.5f+2.2f,22,lit(g->suit,0.65f)|SOLID); }
    else if(g->collar==2){ for(y=14;y<37;y+=1.6f) slab(-9+(y-14)*0.45f,y,-4+(y-14)*0.55f,y+1.0f,0xE8C468|SOLID); blob(0,38,9,5,g->suit,0); }
    else { for(i=0;i<20;i++) slab(-3.8f,14+i,3.8f,15.1f+i,white); for(i=0;i<4;i++) for(s=-1;s<=1;s+=2) blob(s*5.2f,18+i*4,0.8f,0.8f,0xE8C040|SOLID,1); for(s=-1;s<=1;s+=2) blob(s*10.5f,16,3.6f,1.8f,0xE8C040,0); }
    { static const uint32_t st[4]={0x40FF70,0xFF40C0,0x40D0FF,0xFFE040}; arm(-1,aL,g->suit,skin,k==ADOLF?0:st[k&3]); arm(1,aR,g->suit,skin,k==ADOLF?0:st[(k+1)&3]); }
    boy+=nod*bs; blob(0,12,4,4,shade,0); if(k==CEAU) slab(-6,12.5f,6,15.5f,0x7A2A34|SOLID);
    if(k==GADDAFI){ blob(0,-3,13,12.5f,h,0); blob(-9,5,4.5f,6,h,0); blob(9,5,4.5f,6,h,0); }
    if(k==KIM) for(y=-17;y<-3;y+=0.55f){ float q=9.4f+(-3-y)*0.16f; slab(-q,y,q,y+0.6f,strand(h,y,4)); }
    for(s=-1;s<=1;s+=2) blob(s*9.7f*w,0.5f,1.8f,2.8f,shade,0);
    blob(0,0,9.5f*w,11,skin,0); if(k==KIM||k==XI||k==MAO||k==BIBI||k==TRUMP) blob(0,5.5f,8.6f*w,6,skin,0); if(k==DUCE) blob(0,7.5f,8.4f,5.2f,skin,0);
    for(s=-1;s<=1;s+=2){ float ex=3.9f*w; if(k==TRUMP) blob(s*ex,-1.4f,3,2.2f,0xF8CFA4|SOLID,1); if(k==GADDAFI){ blob(s*3.9f,-1.3f,3.5f,2.7f,0x100C10|SOLID,1); slab(s*3.9f-2,-2.6f,s*3.9f-0.6f,-1.8f,0x6A6078|SOLID); continue; }
        blob(s*ex,-1.4f,2.1f,k==XI||k==KIM||k==MAO||k==TRUMP?1.1f:1.6f,white,1); blob(s*ex,-1.3f,0.95f,1.0f,k==PUTIN?0x4870A0|SOLID:dark,1); slab(s*ex-2.3f,-4.7f-(k==DUCE||k==STALIN?0.4f:0),s*ex+2.3f,-3.7f,lit(k==BIBI||k==CEAU?0x787878:k==LENIN?0x6A4428:k==TRUMP?0xD8B050:h,0.9f)|SOLID); }
    if(k==GADDAFI) slab(-1,-2,1,-1.2f,dark); blob(0,2.2f,k==STALIN||k==SADDAM||k==CEAU?2.1f:1.6f*(0.6f+0.4f*w),2.1f,shade,0);
    { float m=k==TRUMP?1.9f:k==DUCE?3.6f:3.0f; blob(0,6.6f+jaw*0.8f,m,0.5f+jaw*2.3f,0x40141A|SOLID,1); if(jaw>0.3f) slab(-m*0.6f,6.6f-jaw*1.1f,m*0.6f,7.4f-jaw*1.1f,white); }
    switch(k){
        case TRUMP: for(y=-15;y<-6;y+=0.55f){ float q=(y+15)/9; slab(-10.5f-2*sinf(q*3),y,6+5.0f*q,y+0.6f,strand(h,y,6)); } blob(8.5f,-11,5,3.6f,h,0); blob(1,-13,9,3.4f,h,0); sides(-6,1,1.6f,h); break;
        case PUTIN: hair(-12,-7.6f,0.7f,h); sides(-8,1,2.0f,h); break;
        case XI: hair(-13,-6.6f,1.5f,h); sides(-7,0,1.7f,h); blob(3,-11.5f,7,2.6f,h,0); break;
        case BIBI: hair(-12.8f,-7.4f,1.3f,h); sides(-8,1.5f,1.9f,h); blob(4.5f,-10.6f,6,2.6f,h,0); break;
        case ADOLF: hair(-12.2f,-6.4f,1,h); sides(-7,0,1.4f,h); for(i=0;i<9;i++) slab(-1-i*0.95f,-8+i*0.62f,2.5f-i*0.75f,-7.2f+i*0.62f,strand(h,(float)i,7)); slab(-1.4f,4.2f,1.4f,5.9f,dark);
            for(y=-23;y<-10;y+=0.55f){ float q=(y+23)*0.42f; slab(-q,y,q,y+0.6f,(((int)((y+23)*0.5f)&1)?0xFF58B0:0xFFE048)|SOLID); } blob(0,-23.0f,1.8f,1.5f,0x50E0FF|SOLID,1); break;
        case CEAU: sides(-6,2,2.2f,h); blob(0,-10.5f,11,4.6f,0x3A3634,0); blob(0,-14,9,4,0x4A4442,0); for(i=0;i<16;i++) blob(-9+i*1.2f,-10+3*sinf(i*2.3f),0.9f,0.9f,0x6A6260|SOLID,1); break;
        case STALIN: hair(-14.5f,-6.8f,1.6f,h); sides(-7,0,1.7f,h); blob(-2.6f,4.9f,3.4f,1.5f,h,0); blob(2.6f,4.9f,3.4f,1.5f,h,0); break;
        case KIM: for(y=-9.5f;y<-6.5f;y+=0.55f){ float q=headw(y,0.4f); slab(-q,y,q,y+0.6f,strand(h,y,8)); } break;
        case MAO: sides(-10,2,3.0f,h); hair(-12,-10.4f,0.8f,h); blob(1.6f,10,0.8f,0.8f,0x5A3020|SOLID,1); break;
        case DUCE: slab(-3,10.4f,3,11,shade|SOLID); break;
        case GADDAFI: blob(0,-11.5f,9.5f,3.6f,0x7A4A1C,0); slab(-9,-10,9,-9,0xE8C468|SOLID); for(i=-3;i<=3;i++) blob(i*1.1f,10.6f,0.9f,1.2f,h|SOLID,1); break;
        case NAPOLEON: sides(-7,2,1.8f,h); for(y=-19;y<-7;y+=0.55f){ float q=16.5f*sqrtf(cf((y+19.5f)/12.5f,0,1)); slab(-q,y,q,y+0.6f,strand(0x3A3850,y,9)); } slab(-16,-8,16,-7,0xD8B040|SOLID); blob(4,-12,2.4f,2.4f,0xD02838|SOLID,1); blob(4,-12,1.6f,1.6f,white,1); blob(4,-12,0.8f,0.8f,0x3058C0|SOLID,1); break;
        case LENIN: sides(-5,1.5f,1.6f,h); for(i=0;i<8;i++) slab(-3.4f+i*0.3f,8.6f+i*0.7f,3.4f-i*0.3f,9.4f+i*0.7f,strand(h,(float)i,3)); slab(-3,4.4f,3,5.4f,h|SOLID); break;
        case SADDAM: hair(-12,-7,1,h); sides(-7,1,1.6f,h); slab(-3.8f,4.2f,3.8f,5.8f,dark); blob(1.5f,-12,11,3.4f,0x3A3A46,0); blob(-7,-10,4.5f,3,0x3A3A46,0); break; } }
/* everybody has their own way of getting it wrong */
static const uint32_t *dancer(int k,float b){ if(!drawn[k]){ float p=b+(k%3)*0.0f,f=fr(p),kick=expf(-5*f),l,r; int n=(int)floorf(p),e=n&1; drawn[k]=1; memset(puppet[k],0,sizeof puppet[k]); cast_(puppet[k],96,128,1.72f,48,42);
        switch(k==ADOLF?9:k%5){ case 0: l=e?0.9f:-0.5f; r=e?-0.5f:0.9f; break; case 1: l=r=-0.7f+1.5f*(1-f)*(1-f); break; case 2: l=0.55f+0.35f*sinf(p*PI); r=0.55f-0.35f*sinf(p*PI); break; case 3: l=(n&3)<2?0.95f:-0.8f; r=(n&3)<2?-0.8f:0.95f; break; case 4: l=-0.2f+0.4f*sinf(p*2*PI); r=-l-0.4f; break; default: l=r=-0.72f+0.22f*fabsf(sinf(p*2*PI)); }   /* 9: both elbows, like a chicken */
        person(k,cf(0.15f+0.75f*M.bass*kick,0,1),l,r,1.8f*kick,e?1-f:-(1-f)); } return puppet[k]; }
static uint32_t club_skin(int kind,int cx,int cy,float u,float v,float d,int side){ float kick=expf(-4*fr((float)M.beat)); int bt=(int)floor(M.beat); (void)d;
    if(kind==0){ int a=cx*2+(int)(u*2),b=cy*2+(int)(v*2); float e=fr(u*2),g=fr(v*2),h=hf(a,b,bt); if(e<0.07f||g<0.07f) return 0x101018; if(h<0.5f) return hue(hf(a,b,3)+bt*0.07f,0.16f); return hue(h*2.2f+bt*0.13f,0.28f+0.5f*kick)|GLOW; }
    if(kind==-1){ float e=fr(u*2)-0.5f,g=fr(v*2)-0.5f; if(e*e+g*g<0.02f) return hue(hf((int)(u*2)+cx*2,(int)(v*2)+cy*2,bt/2),0.4f+0.6f*kick)|GLOW; return ((int)(u*8)==0||(int)(v*8)==0)?0x1A1624:0x0A0810; }
    if(kind==2){ int n=ci((int)(u*16),0,15),r=(int)((1-v)*14); float e=fr(u*16),g=fr((1-v)*14); if(e<0.18f||g<0.2f||r<1||r>12) return 0x08080C; return r<=1+M.band[n]*11?(r>10?0xFF3020:r>7?0xFFC020:0x30E050)|GLOW:0x142018; }         /* equaliser */
    if(kind==3){ int i; for(i=0;i<2;i++){ float a=(u-0.5f)*(i?1:1.35f),b=(v-(i?0.68f:0.24f))*(i?1:1.35f),r=sqrtf(a*a+b*b)/0.27f; if(r<1){ if(r>0.92f) return 0x909098; if(r<0.30f+0.14f*M.bass*kick) return 0x707078; return (int)(r*9+4*kick*M.bass)&1?0x26262C:0x34343C; } } if(u<0.05f||u>0.95f||v<0.03f||v>0.97f) return hue(cx*0.13f+(float)M.beat/8,0.8f)|GLOW; return 0x18161C; }   /* loudspeakers */
    { float a=fabsf(v-0.16f),b=fabsf(v-0.80f); int n; if(a<0.025f||b<0.025f) return hue(cx*0.11f+cy*0.07f+(b<0.025f)*0.5f+(float)M.beat/16,0.75f+0.25f*kick)|GLOW; n=(((int)(v*16)+(int)(u*8+((int)(v*16)&1)*0.5f))&1)*10; return side?RGBX(44+n,26+n,72+n):RGBX(56+n,32+n,88+n); } }
void guests_init(Cv *c){ int x,y,i,k,t; start(); begin(c,320); for(y=0;y<GZ;y++) for(x=0;x<GZ;x++){ int a=x-9,b=y-9; k=(x*3+y*5)%7; gm[y][x]=a*a+b*b<44?0:k<3?2:k<5?3:1; }
    for(i=0;i<NP;i++) order[i]=i; for(i=5;i>0;i--){ k=irnd(i+1); t=order[i];order[i]=order[k];order[k]=t; } for(i=NP-1;i>6;i--){ k=6+irnd(i-5); t=order[i];order[i]=order[k];order[k]=t; } }
static void beam(float x0,float y0,float x1,float y1,uint32_t c){ int i,n=LW; for(i=0;i<n;i++){ float k=(float)i/n; int x=(int)(x0+(x1-x0)*k),y=(int)(y0+(y1-y0)*k); if(x>=0&&y>=0&&x<LW-1&&y<LH){ lo[y*LW+x]=add(lo[y*LW+x],c); lo[y*LW+x+1]=add(lo[y*LW+x+1],sc(c,120)); } } }
void guests_draw(Cv *c,float dt){ enum { EACH=6,SHOTS=4+NP*EACH,ALL=SHOTS+8 }; float b=beats(dt,ALL),kick=expf(-5*fr(b)),bob,sl=2*PI/NP; int i,j,n=0,wide_=b<4||b>=SHOTS,now=0; static struct { float x,y,d,size,hop; int k; } q[64]; begin(c,320); memset(drawn,0,sizeof drawn); torch=-1;
    if(wide_){ float u=b<4?b/4:(b-SHOTS)/8,a=b<4?0.5f+u*0.5f:3.4f+u*1.1f,R=5.9f-0.5f*u; px=9.5f+cosf(a)*R; py=9.5f+sinf(a)*R; pa=a+PI; }          /* the whole floor, from the edge */
    else { float s=(b-4)/EACH,r,a; now=ci((int)s,0,NP-1); a=(now-1+smooth(fr(s)*EACH/1.1f))*sl; if(now==0) a=0; r=1.98f+0.27f*smooth((fr(s)*EACH-1)/3)+0.04f*kick; a+=0.05f*sinf(b*PI/2); px=9.5f+cosf(a)*r; py=9.5f+sinf(a)*r; pa=a; }   /* from face to face */
    bob=sinf(b*PI)*LH*0.012f; world(club_skin,bob,0.02f);
    for(i=0;i<NP*2+23;i++){ int ring=i<NP?0:i<NP*2?1:2,m=i<NP?i:i<NP*2?i-NP:i-NP*2; float a=ring==0?m*sl:ring==1?(m+0.5f)*sl:m*2*PI/22,r=ring==0?3.3f:ring==1?4.5f:5.6f,f=fr(b+(i%4==3)*0.5f),e,x,y; int k=order[ring==0?m:(m*5+ring*3+2)%NP];
        if(ring&&k==ADOLF) continue;   /* one is too many already */
        if(i==NP*2+22){ r=0; k=-1; } x=9.5f+cosf(a)*r+0.10f*sinf(b*PI/2+i); y=9.5f+sinf(a)*r+0.10f*cosf(b*PI/2+i); e=(x-px)*cosf(pa)+(y-py)*sinf(pa); if(e<(wide_?0.9f:0.4f)) continue;
        for(j=n++;j>0&&q[j-1].d<e;j--) q[j]=q[j-1]; q[j].x=x; q[j].y=y; q[j].d=e; q[j].k=k; q[j].hop=0.16f*f*(1-f)*(b>=SHOTS?2:1); q[j].size=0.90f; }   /* far ones first */
    for(j=0;j<n;j++) if(q[j].k>=0) sprite(dancer(q[j].k,b),96,128,q[j].x,q[j].y,q[j].hop,q[j].size,bob,0.02f);
        else { memset(djp,0,sizeof djp); cast_(djp,96,128,1.72f,48,42); beast(0,0.3f+0.6f*M.bass*kick,((int)b&1)?0.8f:-0.2f,((int)b&1)?-0.2f:0.8f,1,1); slab(-26,28,26,47,0x20202A|SOLID); slab(-26,28,26,29.5f,hue(b/8,1)|GLOW); blob(-14,36,6,6,0x505058|SOLID,1); blob(14,36,6,6,0x505058|SOLID,1); blob(-14,36,1.5f,1.5f,0xFF4040|GLOW,1); blob(14,36,1.5f,1.5f,0x40FFFF|GLOW,1); sprite(djp,96,128,q[j].x,q[j].y,0.10f,0.86f,bob,0.02f); }   /* the DJ came over from the night shift */
    for(i=0;i<6;i++) beam(LW*(i&1?0.98f:0.02f),0,LW*(0.5f+0.75f*sinf(b*0.5f+i*1.9f)),LH*(0.75f+0.25f*cosf(b*0.35f+i)),hue(i*0.17f+b/12,0.10f+0.26f*kick));
    if(b>=SHOTS) for(i=0;i<130;i++){ float t=b-SHOTS,Y=fr(hf(i,2,1)+t*(0.10f+0.12f*hf(i,3,1)))*LH; int X=(int)(hf(i,1,1)*LW+6*sinf(t*2+i)); box(X,(int)Y,X+2+(i&1),(int)Y+2,hue(hf(i,4,1),1)); }
    if(b<4){ text(LW/2,LH/2-30,5,0xFFFFFF,"THE WORST",1); text(LW/2,LH/2+2,5,0xFFE040,"GUEST LIST EVER",1); }
    else if(b>=SHOTS){ text(LW/2,LH-52,3,0xFFFFFF,((int)(b/4)&1)?"WHO INVITED THEM?":"NOBODY CHECKED THE LIST",1); }
    else { const Guest *g=&who[order[now]]; float in=fr((b-4)/EACH)*EACH; if(in>0.5f){ text(LW/2,LH-40+(int)(3*kick),4,hue(now*0.13f+0.05f,1)|0x505050,g->name,1); if(in>1) text(LW/2,LH-16,2,0xFFFFFF,g->joke,1); } }
    show(c); }
