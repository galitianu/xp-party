/* Full-screen scenes. All software, integer-heavy, meant for a Pentium 4. */
#include "show.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PI 3.14159265f
#define RGBX(r,g,b) (((uint32_t)(r)<<16)|((uint32_t)(g)<<8)|(uint32_t)(b))

Cv desk; HICON icons[32]; int nicons; int countdown_test, mark_on;
static Cv tmp;                          /* same size as the scene canvas */
static float T;                         /* seconds since the scene began */
static uint8_t flagtex[256*256];        /* 0 none, 1..4 flag colours */
static const uint32_t flagcol[5]={0,0xF65314,0x7CBB00,0x00A1F1,0xFFBB00};
static int sint[1024];

int cv_make(Cv *c,int w,int h){
    BITMAPINFO b; memset(&b,0,sizeof b);
    b.bmiHeader.biSize=sizeof b.bmiHeader; b.bmiHeader.biWidth=w; b.bmiHeader.biHeight=-h;
    b.bmiHeader.biPlanes=1; b.bmiHeader.biBitCount=32;
    c->w=w; c->h=h; c->dc=CreateCompatibleDC(NULL);
    c->bm=CreateDIBSection(c->dc,&b,DIB_RGB_COLORS,(void**)&c->px,NULL,0);
    if(!c->bm) return 0;
    SelectObject(c->dc,c->bm); memset(c->px,0,w*h*4); return 1;
}
void cv_free(Cv *c){ if(c->dc) DeleteDC(c->dc); if(c->bm) DeleteObject(c->bm); memset(c,0,sizeof *c); }

static inline int clampi(int v,int a,int b){ return v<a?a:v>b?b:v; }
static inline uint32_t scale(uint32_t c,int a){ /* a: 0..256 */
    return ((((c&0xff00ff)*a)>>8)&0xff00ff)|((((c&0x00ff00)*a)>>8)&0x00ff00); }
static inline uint32_t mix(uint32_t a,uint32_t b,int t){ return scale(a,256-t)+scale(b,t); }
static uint32_t hsv(float h,float s,float v){
    float r,g,b,f; int i; h-=floorf(h); h*=6; i=(int)h; f=h-i;
    { float p=v*(1-s),q=v*(1-s*f),t=v*(1-s*(1-f));
      switch(i){case 0:r=v;g=t;b=p;break;case 1:r=q;g=v;b=p;break;case 2:r=p;g=v;b=t;break;
                case 3:r=p;g=q;b=v;break;case 4:r=t;g=p;b=v;break;default:r=v;g=p;b=q;} }
    return RGBX((int)(r*255),(int)(g*255),(int)(b*255));
}
static void fill(Cv *c,uint32_t v){ int i,n=c->w*c->h; for(i=0;i<n;i++) c->px[i]=v; }
static void rect(Cv *c,int x0,int y0,int x1,int y1,uint32_t v){
    int x,y; x0=clampi(x0,0,c->w);x1=clampi(x1,0,c->w);y0=clampi(y0,0,c->h);y1=clampi(y1,0,c->h);
    for(y=y0;y<y1;y++){ uint32_t *p=c->px+y*c->w; for(x=x0;x<x1;x++) p[x]=v; } }
static void dot(Cv *c,int x,int y,int r,uint32_t v){
    int i,j; for(j=-r;j<=r;j++) for(i=-r;i<=r;i++) if(i*i+j*j<=r*r+1){
        int X=x+i,Y=y+j; if(X>=0&&Y>=0&&X<c->w&&Y<c->h) c->px[Y*c->w+X]=v; } }
static void line(Cv *c,float x0,float y0,float x1,float y1,int r,uint32_t v){
    float dx=x1-x0,dy=y1-y0,n=fabsf(dx)>fabsf(dy)?fabsf(dx):fabsf(dy); int i,k;
    if(n>4000) return;
    k=(int)n+1; dx/=k; dy/=k;
    for(i=0;i<=k;i++){ if(r) dot(c,(int)x0,(int)y0,r,v);
        else if(x0>=0&&y0>=0&&x0<c->w&&y0<c->h) c->px[(int)y0*c->w+(int)x0]=v;
        x0+=dx; y0+=dy; } }

/* the four-pane waving flag */
static int flag_at(float u,float v,float wob){   /* u,v in 0..1 */
    v += 0.05f*sinf(u*6.0f+wob); u += 0.02f*sinf(v*5+wob);
    if(u<0.04f||u>0.96f||v<0.08f||v>0.92f) return 0;
    if(fabsf(u-0.5f)<0.025f||fabsf(v-0.5f)<0.03f) return 0;
    return (v<0.5f) ? (u<0.5f?1:2) : (u<0.5f?3:4);
}
void draw_flag(Cv *c,float x,float y,float s,float wob){
    int i,j,x0=clampi((int)(x-s),0,c->w),x1=clampi((int)(x+s),0,c->w),y0=clampi((int)(y-s*0.9f),0,c->h),y1=clampi((int)(y+s*0.9f),0,c->h);
    if(s<1) return;
    for(j=y0;j<y1;j++) for(i=x0;i<x1;i++){
        int k=flag_at((i-x+s)/(2*s),(j-y+s*0.9f)/(1.8f*s),wob); if(k) c->px[j*c->w+i]=flagcol[k]; }
}

void gfx_init(void){
    int i,j;
    static const char *dll="shell32.dll"; static const int idx[]={3,4,8,11,15,22,23,31,32,43,21,17,24,27,130,137};
    for(i=0;i<1024;i++) sint[i]=(int)(127*sinf(i*2*PI/1024));
    for(j=0;j<256;j++) for(i=0;i<256;i++) flagtex[j*256+i]=flag_at((i&127)/128.0f,(j&127)/128.0f,0);
    for(i=0;i<(int)(sizeof idx/sizeof *idx);i++){ HICON h=NULL; if(ExtractIconExA(dll,idx[i],&h,NULL,1)>0&&h) icons[nicons++]=h; }
    icons[nicons++]=LoadIcon(NULL,IDI_ERROR); icons[nicons++]=LoadIcon(NULL,IDI_WARNING);
    icons[nicons++]=LoadIcon(NULL,IDI_INFORMATION); icons[nicons++]=LoadIcon(NULL,IDI_QUESTION);
}
static void prep(Cv *c){ T=0; if(tmp.w!=c->w||tmp.h!=c->h){ cv_free(&tmp); cv_make(&tmp,c->w,c->h); } }

/* ---- Media Player: bars ---- */
void vis_bars(Cv *c,float dt){
    static float cap[NBANDS]; int i,y; float bw=c->w/(float)NBANDS;
    fill(c,0);
    for(i=0;i<NBANDS;i++){
        int h=(int)(M.band[i]*c->h*0.88f), x0=(int)(i*bw)+1, x1=(int)((i+1)*bw)-1;
        for(y=c->h-h;y<c->h;y++){ int t=(c->h-y)*256/c->h; uint32_t v = t<128?mix(0x00C000,0xE0E000,t*2):mix(0xE0E000,0xF02000,(t-128)*2);
            if(c->w>200 && y%5==0) v=scale(v,90);
            rect(c,x0,y,x1,y+1,v); }
        if(M.band[i]>cap[i]) cap[i]=M.band[i]; else cap[i]-=dt*0.35f;
        if(cap[i]<0) cap[i]=0;
        y=c->h-1-(int)(cap[i]*c->h*0.88f)-2; rect(c,x0,y,x1,y+1+c->h/160,0xA0C8FF);
    }
}
/* ---- Media Player: ocean mist style scope ---- */
void vis_scope(Cv *c,float dt){
    int i,n=c->w*c->h; float px=0,py=c->h/2.0f; (void)dt;
    for(i=0;i<n;i++) c->px[i]=scale(c->px[i],214);
    for(i=0;i<NWAVE;i+=2){ float x=i*c->w/(float)NWAVE,y=c->h*(0.5f+M.wave[i]*0.42f);
        if(i) line(c,px,py,x,y,c->w>250?1:0,hsv(0.33f+0.25f*M.wave[i]+(float)M.beat/64,0.8f,1)); px=x;py=y; }
}
/* ---- Media Player: alchemy. Each frame is the last one, zoomed and turned ---- */
void vis_feedback(Cv *c,Cv *t,float dt){
    int x,y,w=c->w,h=c->h,i; static float hue; float bt=(float)(M.beat-floor(M.beat));
    int mode=((int)(M.beat/16))%4;
    float k=exp(-3*bt), ang=(mode&1?-1:1)*(0.006f+0.012f*M.mid), z=mode==2?1.012f+0.03f*k:0.985f-0.035f*k*M.bass;
    int ca=(int)(cosf(ang)*z*65536), sa=(int)(sinf(ang)*z*65536);
    memcpy(t->px,c->px,w*h*4);
    for(y=0;y<h;y++){
        int u=(w/2<<16)+(-w/2)*ca-(y-h/2)*sa, v=(h/2<<16)+(-w/2)*sa+(y-h/2)*ca;
        uint32_t *d=c->px+y*w;
        for(x=0;x<w;x++,u+=ca,v+=sa){
            int a=u>>16,b=v>>16; uint32_t s;
            if(a<0||b<0||a>=w-1||b>=h-1){ d[x]=0; continue; }
            { const uint32_t *q=t->px+b*w+a; int fx=(u>>12)&15,fy=(v>>12)&15;
              int w11=fx*fy,w10=(16-fx)*fy,w01=fx*(16-fy),w00=256-w11-w10-w01;
              uint32_t rb=(((q[0]&0xff00ff)*w00+(q[1]&0xff00ff)*w01+(q[w]&0xff00ff)*w10+(q[w+1]&0xff00ff)*w11)>>8)&0xff00ff;
              uint32_t g=(((q[0]&0xff00)*w00+(q[1]&0xff00)*w01+(q[w]&0xff00)*w10+(q[w+1]&0xff00)*w11)>>8)&0xff00;
              s=rb|g; }
            d[x]=scale(s,247);
        }
    }
    hue+=dt*0.07f+0.02f*M.bass*dt;
    { float r0=h*(0.14f+0.16f*M.bass),px=0,py=0; int th=w>250?1:0;
      if(mode==1||mode==2){
        for(i=0;i<=NWAVE/2;i++){ float a=i*4*PI/NWAVE,r=r0+M.wave[(i%(NWAVE/2))*2]*h*0.17f,xx=w/2+cosf(a+hue*3)*r,yy=h/2+sinf(a+hue*3)*r;
            if(i) line(c,px,py,xx,yy,th,hsv(hue+i*0.5f/NWAVE,0.85f,1)); px=xx;py=yy; }
      } else {
        float a=(float)M.beat*PI/16,cx=cosf(a),sx=sinf(a);
        for(i=0;i<NWAVE;i+=2){ float u=(i/(float)NWAVE-0.5f)*w*0.9f,v=M.wave[i]*h*0.3f,xx=w/2+u*cx-v*sx,yy=h/2+u*sx+v*cx;
            if(i) line(c,px,py,xx,yy,th,hsv(hue+(mode?0.5f:0),0.8f,1)); px=xx;py=yy; }
      }
      for(i=0;i<NBANDS;i++){ float a=i*2*PI/NBANDS+hue*5; int r=(int)(M.band[i]*h/36);
        if(r>0) dot(c,(int)(w/2+cosf(a)*h*0.42f),(int)(h/2+sinf(a)*h*0.42f),r,hsv(hue+0.5f+i*0.03f,1,0.9f)); } }
}
static void s_init(Cv *c){ prep(c); fill(c,0); }
static void s_feedback(Cv *c,float dt){ vis_feedback(c,&tmp,dt); }

/* ---- tunnel of flags ---- */
static uint16_t *tun; static int tunw,tunh;
static void tunnel_init(Cv *c){
    int x,y; prep(c);
    if(tunw!=c->w||tunh!=c->h){ free(tun); tun=malloc(c->w*c->h*2*sizeof *tun); tunw=c->w;tunh=c->h;
        for(y=0;y<tunh;y++) for(x=0;x<tunw;x++){ float dx=x-tunw/2+0.5f,dy=y-tunh/2+0.5f,r=sqrtf(dx*dx+dy*dy);
            float d=tunh*48.0f/r; tun[(y*tunw+x)*2]=(uint16_t)((int)((atan2f(dy,dx)/PI+1)*256)&511);
            tun[(y*tunw+x)*2+1]=(uint16_t)(d>2000?2000:d); } }
}
static void tunnel_draw(Cv *c,float dt){
    static float z,rot; int i,n=c->w*c->h; uint32_t bg[4];
    z+=dt*(90+260*M.bass); rot+=dt*(20+50*M.mid)*(((int)(M.beat/16)&1)?-1:1);
    for(i=0;i<4;i++) bg[i]=hsv((float)M.beat/64+i*0.02f,0.8f,0.35f);
    for(i=0;i<n;i++){ int a=tun[i*2],d=tun[i*2+1],v=(d+(int)z),f=flagtex[(v&255)*256+((a+(int)rot)&255)];
        int s=300-d*300/(c->h/2+90); if(s<0)s=0; if(s>256)s=256;
        c->px[i]=scale(f?flagcol[f]:bg[(v>>6)&3],s); }
}

/* ---- the maze screensaver ---- */
#define MZ 21
static uint8_t mz[MZ][MZ]; static uint32_t brick[64*64],ceilt[64*64],floort[64*64];
static float mx,my,ma,tx,ty,ta; static int md;
static const int DX[4]={1,0,-1,0},DY[4]={0,1,0,-1};
static void carve(int x,int y){ int o=irnd(4),i,s=irnd(2)?1:3; for(i=0;i<4;i++){ int d=(o+i*s)&3,nx=x+DX[d]*2,ny=y+DY[d]*2;
    if(nx>0&&ny>0&&nx<MZ-1&&ny<MZ-1&&mz[ny][nx]){ mz[y+DY[d]][x+DX[d]]=0; mz[ny][nx]=0; carve(nx,ny); } } }
static void maze_init(Cv *c){
    int x,y; prep(c); memset(mz,1,sizeof mz); mz[1][1]=0; carve(1,1);
    for(y=0;y<MZ;y++) for(x=0;x<MZ;x++) if(mz[y][x]){ int r=irnd(12); mz[y][x]= r==0?2:r==1?3:1; }
    for(y=1;y<MZ-1;y++) for(x=1;x<MZ-1;x++) if(irnd(9)==0&&((x^y)&1)) mz[y][x]=0;      /* loops */
    for(y=0;y<64;y++) for(x=0;x<64;x++){ int row=y/8,bx=(x+(row&1)*8)&15,mor=(y&7)==0||bx==0,n=irnd(30);
        brick[y*64+x]=mor?RGBX(150+n/2,150+n/2,145+n/2):RGBX(150+n,48+n/2,32+n/3);
        ceilt[y*64+x]=RGBX(150+n,150+n,140+n); floort[y*64+x]=((x/32)^(y/32))&1?RGBX(120+n,90+n,50):RGBX(90+n,66+n,36); }
    mx=my=tx=ty=1.5f; md=mz[1][2]?1:0; ma=ta=md*PI/2;
}
static void maze_draw(Cv *c,float dt){
    float spd=M.bpm/60*0.9f*(0.75f+0.6f*M.bass),d,fx,fy; int x,y,w=c->w,h=c->h;
    d=ta-ma; if(fabsf(d)>0.02f){ float s=dt*M.bpm/60*PI/2*1.4f; ma+= fabsf(d)<s?d:(d>0?s:-s); }
    else { float dx=tx-mx,dy=ty-my,l=sqrtf(dx*dx+dy*dy),s=spd*dt; ma=ta;
        if(l<=s){ int cx=(int)tx,cy=(int)ty,turn,k; static const int pref[4]={1,0,3,2}; mx=tx;my=ty;
            if(irnd(4)==0){ static const int alt[4]={0,3,1,2}; for(k=0;k<4;k++){ turn=(md+alt[k])&3; if(!mz[cy+DY[turn]][cx+DX[turn]]) break; } }
            else for(k=0;k<4;k++){ turn=(md+pref[k])&3; if(!mz[cy+DY[turn]][cx+DX[turn]]) break; }
            k=(turn-md)&3; ta+= k==1?PI/2:k==3?-PI/2:k==2?PI:0; md=turn; tx=cx+DX[md]+0.5f; ty=cy+DY[md]+0.5f;
        } else { mx+=dx/l*s; my+=dy/l*s; } }
    fx=cosf(ma); fy=sinf(ma);
    for(y=0;y<h;y++){ /* floor and ceiling */
        int p=y-h/2; float r=0.5f*h/(abs(p)+0.5f); int s=clampi((int)(256-r*26),0,256); uint32_t *o=c->px+y*w,*t=p<0?ceilt:floort;
        float k=0.75f*w/h; int u=(int)((mx+r*(fx+fy*k))*65536*2),v=(int)((my+r*(fy-fx*k))*65536*2);
        int du=(int)(-2*r*fy*k/w*65536*2),dv=(int)(2*r*fx*k/w*65536*2);
        if(s<=0){ memset(o,0,w*4); continue; }
        for(x=0;x<w;x++,u+=du,v+=dv) o[x]=scale(t[((v>>10)&63)*64+((u>>10)&63)],s); }
    for(x=0;x<w;x++){
        float k=(2.0f*x/w-1)*0.75f*w/h,rx=fx-fy*k,ry=fy+fx*k,ax=fabsf(1/(rx?rx:1e-6f)),ay=fabsf(1/(ry?ry:1e-6f)),sx,sy,dist,u;
        int ix=(int)mx,iy=(int)my,stx=rx<0?-1:1,sty=ry<0?-1:1,side=0,n=0,y0,y1,hh,s,wt;
        sx=(rx<0?mx-ix:ix+1-mx)*ax; sy=(ry<0?my-iy:iy+1-my)*ay;
        do{ if(sx<sy){ sx+=ax; ix+=stx; side=0; } else { sy+=ay; iy+=sty; side=1; } }while(ix>=0&&iy>=0&&ix<MZ&&iy<MZ&&!mz[iy][ix]&&++n<64);
        dist=side?sy-ay:sx-ax; if(dist<0.05f) dist=0.05f;
        u=side?mx+dist*rx:my+dist*ry; u-=floorf(u); if(side?ry<0:rx>0) u=1-u; if(side) u=1-u; else u=1-u;
        hh=(int)(h/dist); y0=h/2-hh/2; y1=y0+hh; s=clampi((int)((side?210:256)-dist*20),20,256);
        wt=(ix>=0&&iy>=0&&ix<MZ&&iy<MZ)?mz[iy][ix]:1;
        for(y=y0<0?0:y0;y<y1&&y<h;y++){ int v=(int)((y-y0)*1024LL/hh); uint32_t q;
            if(wt==2&&desk.px) q=desk.px[(v*desk.h>>10)*desk.w+(int)(u*(desk.w-1))];   /* a wall showing the desktop */
            else if(wt==3){ int f=flag_at(u,v/1024.0f,(float)M.beat*PI/2); q=f?flagcol[f]:0x101830; }
            else q=brick[((v>>3)&63)*64+((int)(u*128)&63)];
            c->px[y*w+x]=scale(q,s); }
    }
}

/* ---- 3D pipes ---- */
#define PG 14
static uint8_t occ[PG][PG][PG]; static uint16_t *zb; static int zbn;
static struct { int x,y,z,d; float t; uint32_t col; int left; } pp[4]; static int pfill;
static const int D3[6][3]={{1,0,0},{-1,0,0},{0,1,0},{0,-1,0},{0,0,1},{0,0,-1}};
static float prot; static int pdone;
static void pipe_new(int i){ int n=0; static const uint32_t cols[]={0xE03020,0x20B040,0x2060F0,0xF0B010,0xC040D0,0x20C0C0,0xD0D0D0,0xFF7010};
    do{ pp[i].x=irnd(PG);pp[i].y=irnd(PG);pp[i].z=irnd(PG); }while(occ[pp[i].x][pp[i].y][pp[i].z]&&++n<200);
    occ[pp[i].x][pp[i].y][pp[i].z]=1; pp[i].d=irnd(6); pp[i].t=-1; pp[i].col=cols[irnd(8)]; pp[i].left=30+irnd(40); }
static void pipes_reset(Cv *c){ int i; memset(occ,0,sizeof occ); for(i=0;i<zbn;i++) zb[i]=0; fill(c,0); prot=frnd()*1.2f-0.6f; pfill=0;pdone=0; for(i=0;i<4;i++) pipe_new(i); }
static void pipes_init(Cv *c){ prep(c); if(zbn!=c->w*c->h){ free(zb); zbn=c->w*c->h; zb=malloc(zbn*2); } pipes_reset(c); }
static void ball(Cv *c,float X,float Y,float Z,float r,uint32_t col){
    float cr=cosf(prot),sr=sinf(prot),x,y,z,p; int i,j,R,cx,cy; X-=PG/2;Y-=PG/2;Z-=PG/2;
    x=X*cr-Z*sr; z=X*sr+Z*cr; y=Y*0.94f-z*0.34f; z=Y*0.34f+z*0.94f; p=c->h*1.35f/(z+26);
    cx=(int)(c->w/2+x*p); cy=(int)(c->h/2+y*p); R=(int)(r*p+0.5f); if(R<1)R=1;
    for(j=-R;j<=R;j++) for(i=-R;i<=R;i++){ int d=R*R-i*i-j*j,xx=cx+i,yy=cy+j; if(d<0||xx<0||yy<0||xx>=c->w||yy>=c->h) continue;
        { float nz=sqrtf((float)d)/R; int zz=(int)((40-z+nz*r)*900); uint16_t *q=zb+yy*c->w+xx; if(zz<=*q) continue; *q=(uint16_t)zz;
          { float l=0.25f+0.75f*(nz*0.7f-(i*0.45f+j*0.55f)/R); float sp=l>0.86f?(l-0.86f)*5:0; if(l<0.15f)l=0.15f; if(l>1)l=1; if(sp>1)sp=1;
            c->px[yy*c->w+xx]=mix(scale(col,(int)(l*256)),0xffffff,(int)(sp*200)); } } }
}
static void pipes_draw(Cv *c,float dt){
    int i,s; float adv=dt*M.bpm/60*(2.2f+5*M.bass);
    if(pdone){ if((T+=dt)>1.5f){ T=0; pipes_reset(c);} else for(i=0;i<c->w*c->h;i++) c->px[i]=scale(c->px[i],240); return; }
    for(i=0;i<4;i++){ float left=adv;
        while(left>0){ float st=left<0.12f?left:0.12f; left-=st;
            if(pp[i].t<0||pp[i].t>=1){
                int ok=0,tr; if(pp[i].t>=1){ pp[i].x+=D3[pp[i].d][0];pp[i].y+=D3[pp[i].d][1];pp[i].z+=D3[pp[i].d][2]; }
                s=pp[i].d;
                for(tr=0;tr<14&&!ok;tr++){ int d=(tr==0&&irnd(3))?s:irnd(6),x=pp[i].x+D3[d][0],y=pp[i].y+D3[d][1],z=pp[i].z+D3[d][2];
                    if(x<0||y<0||z<0||x>=PG||y>=PG||z>=PG||occ[x][y][z]) continue; occ[x][y][z]=1; pfill++; ok=1;
                    if(d!=s||pp[i].t<0) ball(c,pp[i].x,pp[i].y,pp[i].z,0.36f,pp[i].col); pp[i].d=d; }
                if(!ok||--pp[i].left<0){ ball(c,pp[i].x,pp[i].y,pp[i].z,0.36f,pp[i].col); pipe_new(i); }
                pp[i].t=0;
            }
            pp[i].t+=st; ball(c,pp[i].x+D3[pp[i].d][0]*pp[i].t,pp[i].y+D3[pp[i].d][1]*pp[i].t,pp[i].z+D3[pp[i].d][2]*pp[i].t,0.22f,pp[i].col);
        } }
    if(pfill>700){ pdone=1; T=0; }
}

/* ---- flying windows ---- */
static struct { float x,y,z; } st[110];
static void fly_init(Cv *c){ int i; prep(c); for(i=0;i<110;i++){ st[i].x=frnd()*8-4;st[i].y=frnd()*5-2.5f;st[i].z=0.3f+frnd()*7; } }
static void fly_draw(Cv *c,float dt){ int i,j; float sp=dt*(0.7f+4.5f*M.bass*M.bass); fill(c,0);
    for(i=0;i<110;i++){ st[i].z-=sp; if(st[i].z<0.25f){ st[i].z=7.3f; st[i].x=frnd()*8-4; st[i].y=frnd()*5-2.5f; } }
    for(i=1;i<110;i++) for(j=i;j>0&&st[j].z>st[j-1].z;j--){ float a=st[j].x,b=st[j].y,z=st[j].z; st[j]=st[j-1]; st[j-1].x=a;st[j-1].y=b;st[j-1].z=z; }
    for(i=0;i<110;i++) draw_flag(c,c->w/2+st[i].x/st[i].z*c->h*0.5f,c->h/2+st[i].y/st[i].z*c->h*0.5f,c->h*0.055f/st[i].z,(float)M.beat*PI/2+i);
}

/* ---- Bliss, where the hill is the spectrum ---- */
static void bliss_draw(Cv *c,float dt){
    static float t; int x,y,w=c->w,h=c->h; t+=dt*(0.5f+M.mid);
    for(x=0;x<w;x++){
        float u=x*(NBANDS-1)/(float)w,f; int k=(int)u,hy; f=u-k; f=f*f*(3-2*f);
        hy=(int)(h*(0.66f+0.05f*sinf(x*4.0f/w+0.6f)-0.36f*(M.band[k]*(1-f)+M.band[k+1]*f)));
        for(y=0;y<h;y++){ uint32_t v;
            if(y<hy){ int a=sint[(x*2+(int)(t*30))&1023]+sint[(y*7+x+(int)(t*14))&1023]+sint[(x*5-y*9+(int)(t*22))&1023]+sint[(y*13+300)&1023]; int cl=clampi(a-60,0,190);
                v=mix(mix(0x2A66D8,0xA8CCF4,y*256/h),0xffffff,cl); }
            else { int d=clampi((y-hy)*3,0,150),n=(sint[(x*9+y*3)&1023]+sint[(x*3-y*11)&1023])/24; v=mix(0x8CCB30,0x2C6A12,clampi(d+n+20,0,256)); if(y-hy<2) v=0xC0F060; }
            c->px[y*w+x]=v; } }
}
/* ---- plasma ---- */
static void plasma_draw(Cv *c,float dt){
    static float t; uint32_t pal[256]; int x,y,i,w=c->w,h=c->h; t+=dt*(60+240*M.bass);
    for(i=0;i<256;i++) pal[i]=hsv((float)M.beat/48+i/420.0f,0.85f,0.3f+0.35f*(1+sinf(i*PI/32)));
    for(y=0;y<h;y++){ int a=sint[(y*4+(int)t)&1023]+sint[(y*2-(int)(t*0.7f))&1023]; for(x=0;x<w;x++){
        int v=a+sint[(x*3+(int)(t*0.6f))&1023]+sint[((x+y)*3+(int)t)&1023]+sint[(((x-w/2)*(x-w/2)+(y-h/2)*(y-h/2))/40-(int)(t*2))&1023];
        c->px[y*w+x]=pal[(v/2)&255]; } }
}

/* ---- things done to the desktop itself ---- */
static float col[2048];
static void melt_init(Cv *c){ int i; prep(c); for(i=0;i<2048;i++) col[i]=0; for(i=0;i<c->w/4+1;i++) col[i]=-frnd()*0.8f; memcpy(tmp.px,desk.px,c->w*c->h*4); }
static void melt_draw(Cv *c,float dt){ int x,y,i,w=c->w,h=c->h; T+=dt;
    fill(c,0x081028);
    for(i=0;i<NWAVE-1;i++) line(c,i*w/(float)NWAVE,h*(0.5f+0.4f*M.wave[i]),(i+1)*w/(float)NWAVE,h*(0.5f+0.4f*M.wave[i+1]),1,0x30FF60);
    for(i=0;i*4<w;i++){ float k; col[i]+=dt*(0.03f+0.30f*M.band[(i*7)%NBANDS]*M.bass); if(col[i]>1.3f) col[i]=-0.4f-frnd()*0.3f; k=col[i]<0?0:col[i];
        { int off=(int)(k*k*h),x1=(i+1)*4<w?(i+1)*4:w; for(y=off;y<h;y++) for(x=i*4;x<x1;x++) c->px[y*w+x]=desk.px[(y-off)*w+x]; } }
}
static void roto_draw(Cv *c,float dt){ int x,y,w=c->w,h=c->h; static float a,z; float ca,sa,s; T+=dt; a+=dt*(0.15f+0.5f*M.mid)*(((int)(M.beat/8)&1)?-1:1); z=1.6f+1.1f*sinf(T*0.5f)-0.55f*M.bass; if(T<2) z=1+(z-1)*T/2;
    if(T<1) a*=T; if(z<0.35f) z=0.35f; ca=cosf(a)*z; sa=sinf(a)*z;
    s=65536; { int du=(int)(ca*s),dv=(int)(sa*s); for(y=0;y<h;y++){ int u=(int)((w/2+(-w/2)*ca-(y-h/2)*sa+w*64)*256),v=(int)((h/2+(-w/2)*sa+(y-h/2)*ca+h*64)*256); int U=(u%(w*256))<<8,V=(v%(h*256))<<8,Wm=w<<16,Hm=h<<16; uint32_t *o=c->px+y*w;
        if(U<0)U+=Wm; if(V<0)V+=Hm;
        for(x=0;x<w;x++){ o[x]=desk.px[(V>>16)*w+(U>>16)]; U+=du; V+=dv; while(U>=Wm)U-=Wm; while(U<0)U+=Wm; while(V>=Hm)V-=Hm; while(V<0)V+=Hm; } } }
}
/* icons rain over the desktop, bounce on the taskbar */
static struct { float x,y,vx,vy; int ic; } ico[70]; static int nico; static int lastb;
static void rain_init(Cv *c){ prep(c); nico=0; lastb=(int)floor(M.beat*2); }
static void rain_draw(Cv *c,float dt){ int i,b=(int)floor(M.beat*2); float fl=c->h-c->h/26.0f-14; T+=dt; memcpy(c->px,desk.px,c->w*c->h*4);
    if(b!=lastb){ int n=2; lastb=b; while(n--){ i= nico<70?nico++:irnd(70); ico[i].x=frnd()*c->w;ico[i].y=-32;ico[i].vx=frnd()*80-40;ico[i].vy=0;ico[i].ic=irnd(nicons); } 
        if(!(b&1)) for(i=0;i<nico;i++) if(ico[i].y>fl-40) ico[i].vy=-(120+frnd()*c->h*1.1f)*(0.4f+0.6f*M.bass); }
    for(i=0;i<nico;i++){ ico[i].vy+=c->h*2.2f*dt; ico[i].x+=ico[i].vx*dt; ico[i].y+=ico[i].vy*dt; if(ico[i].y>fl-16){ ico[i].y=fl-16; ico[i].vy*=-0.45f; } if(ico[i].x<0||ico[i].x>c->w-32) ico[i].vx*=-1;
        DrawIconEx(c->dc,(int)ico[i].x,(int)ico[i].y,icons[ico[i].ic],32,32,0,NULL,DI_NORMAL); }
    GdiFlush();
}
/* the desktop cut into tiles that jump */
static void tiles_draw(Cv *c,float dt){ int i,j,x,y,w=c->w,h=c->h,nx=8,ny=5,tw=w/nx,th=h/ny; T+=dt; fill(c,0x101010);
    for(j=0;j<ny;j++) for(i=0;i<nx;i++){ float b=M.band[(i*2+j*3)%NBANDS],k=T<2?T/2:1; float s=1-0.55f*k*b; int cx=i*tw+tw/2,cy=j*th+th/2+(int)(k*8*sinf((float)M.beat*PI+i)),hw=(int)(tw*s/2),hh=(int)(th*s/2); int si=(i+((int)(M.beat/8)*(j+1))%nx)%nx;
        for(y=-hh;y<hh;y++) for(x=-hw;x<hw;x++){ int X=cx+x,Y=cy+y; if(X<0||Y<0||X>=w||Y>=h) continue; c->px[Y*w+X]=desk.px[clampi(j*th+(int)((y+hh)*th/(2*hh+1)),0,h-1)*w+clampi(si*tw+(x+hw)*tw/(2*hw+1),0,w-1)]; } }
}

/* ---- text scenes ---- */
static HFONT font(int px,const char *face,int bold){ return CreateFontA(-px,0,0,0,bold?700:400,0,0,0,DEFAULT_CHARSET,0,0,ANTIALIASED_QUALITY,0,face); }
static const char *stops[]={"BASS_LEVEL_NOT_LESS_OR_EQUAL","KICK_DRUM_NOT_HANDLED","PAGE_FAULT_IN_NONPAGED_DANCEFLOOR","IRQL_NOT_LESS_OR_TECHNO","UNEXPECTED_DROP_IN_BASSLINE"};
static int stopi;
static void bsod_init(Cv *c){ prep(c); stopi=irnd(5); fill(c,0x0000AA); }
static void bsod_draw(Cv *c,float dt){ T+=dt; fill(c,0x0000AA); }
static void bsod_over(HDC dc,int w,int h){ char b[1400]; HFONT f=font(h/34,"Lucida Console",0),o; RECT r; int pct=clampi((int)(T*28),0,100);
    r.left=w/24;r.top=h/14;r.right=w-w/24;r.bottom=h;
    sprintf(b,"A problem has been detected and Windows has been shut down to prevent damage\nto your dancefloor.\n\n%s\n\nIf this is the first time you've seen this Stop error screen,\nkeep dancing. If this screen appears again, follow these steps:\n\nCheck to make sure any new drinks are properly installed.\nIf this is a new installation, ask your DJ for any updates you might need.\n\nIf problems continue, disable or remove any newly installed neighbours.\nPress F8 to select Advanced Techno Options.\n\nTechnical information:\n\n*** STOP: 0x%08X (0x00000909, 0x00000808, 0x%08X, 0x00000303)\n\nBeginning dump of physical memory: %d%%",stops[stopi],(int)M.bpm,0x20261231,pct);
    o=SelectObject(dc,f); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,0xffffff); DrawTextA(dc,b,-1,&r,DT_LEFT|DT_NOPREFIX); SelectObject(dc,o); DeleteObject(f); }

static void shadow_text(HDC dc,const char *s,int w,int y,int px,COLORREF col_){ HFONT f=font(px,"Tahoma",1),o=SelectObject(dc,f); RECT r; int d=px/16+1; SetBkMode(dc,TRANSPARENT);
    r.left=d;r.right=w+d;r.top=y+d;r.bottom=y+px*2; SetTextColor(dc,0); DrawTextA(dc,s,-1,&r,DT_CENTER|DT_SINGLELINE|DT_NOPREFIX); OffsetRect(&r,-d,-d); SetTextColor(dc,col_); DrawTextA(dc,s,-1,&r,DT_CENTER|DT_SINGLELINE|DT_NOPREFIX); SelectObject(dc,o); DeleteObject(f); }

/* bouncing logo */
static float bx,by,bvx,bvy; static int bc;
static void bounce_init(Cv *c){ s_init(c); bx=0.3f;by=0.4f;bvx=0.16f;bvy=0.21f; }
static void bounce_draw(Cv *c,float dt){ int i,n=c->w*c->h; float s=0.13f+0.05f*M.bass,k=0.5f+1.8f*M.bass; for(i=0;i<n;i++) c->px[i]=scale(c->px[i],236);
    bx+=bvx*dt*k; by+=bvy*dt*k; if(bx<s*0.6f||bx>1-s*0.6f){ bvx=bx<0.5f?fabsf(bvx):-fabsf(bvx); bc++; } if(by<s||by>1-s){ bvy=by<0.5f?fabsf(bvy):-fabsf(bvy); bc++; }
    draw_flag(c,bx*c->w,by*c->h,s*c->h,(float)M.beat*PI); }
static void bounce_over(HDC dc,int w,int h){ OSVERSIONINFOA v; char b[96]; v.dwOSVersionInfoSize=sizeof v; GetVersionExA(&v); sprintf(b,"Microsoft Windows XP  [Version %lu.%lu.%lu]",v.dwMajorVersion,v.dwMinorVersion,v.dwBuildNumber&0xffff); shadow_text(dc,b,w,h-h/11,h/24,0xffffff); }

/* ---- midnight ---- */
int countdown_left(void){ SYSTEMTIME t; int s; static DWORD t0; if(countdown_test){ if(countdown_test==1){ t0=GetTickCount(); countdown_test=2; } s=12-(int)((GetTickCount()-t0)/1000); if(s<-25) countdown_test=0; return s; }
    GetLocalTime(&t); s=t.wHour*3600+t.wMinute*60+t.wSecond;
    if(t.wMonth==12&&t.wDay==31) return 86400-s<=60?86400-s:9999;
    if(t.wMonth==1&&t.wDay==1&&s<180) return -s;
    return 9999; }
static struct { float x,y,vx,vy,l; uint32_t c; } fw[600]; static int fwi;
static void cd_draw(Cv *c,float dt){ int i,n=c->w*c->h,left=countdown_left(); static float nx; for(i=0;i<n;i++) c->px[i]=scale(c->px[i],232); T+=dt; nx-=dt;
    if(left<=0&&nx<0){ float x=c->w*(0.15f+0.7f*frnd()),y=c->h*(0.12f+0.4f*frnd()),h0=frnd(); nx=0.22f+0.4f*frnd(); for(i=0;i<70;i++){ float a=frnd()*2*PI,v=c->h*(0.1f+0.35f*frnd()); fw[fwi].x=x;fw[fwi].y=y;fw[fwi].vx=cosf(a)*v;fw[fwi].vy=sinf(a)*v;fw[fwi].l=1+frnd()*0.7f;fw[fwi].c=hsv(h0+frnd()*0.12f,0.8f,1);fwi=(fwi+1)%600; } }
    if(left>0){ float a=(float)M.beat*PI/8; for(i=0;i<60;i++){ float q=a+i*2*PI/60; dot(c,(int)(c->w/2+cosf(q)*c->h*0.44f),(int)(c->h/2+sinf(q)*c->h*0.44f),i<left?2+(int)(2*M.bass):0,hsv(i/60.0f,0.8f,1)); } }
    for(i=0;i<600;i++) if(fw[i].l>0){ fw[i].l-=dt; fw[i].vy+=c->h*0.35f*dt; fw[i].x+=fw[i].vx*dt; fw[i].y+=fw[i].vy*dt; dot(c,(int)fw[i].x,(int)fw[i].y,fw[i].l>0.6f?1:0,fw[i].c); } }
static void cd_over(HDC dc,int w,int h){ int l=countdown_left(); char b[64]; if(l>0){ sprintf(b,"%d",l); shadow_text(dc,b,w,h/2-h/3,h/2,0xffffff); shadow_text(dc,"Windows is shutting down 2026...",w,h-h/9,h/22,0xffffff); }
    else { SYSTEMTIME t; GetLocalTime(&t); sprintf(b,"HAPPY NEW YEAR"); shadow_text(dc,b,w,h/2-h/6,h/8,0xffffff); sprintf(b,"%d has been installed successfully",t.wMonth==12?t.wYear+1:t.wYear); shadow_text(dc,b,w,h/2+h/12,h/20,0x80ffff); } }

static void li_over(HDC dc,int w,int h){ if(mark_on){ RECT r; r.left=0;r.right=w/7;r.bottom=h;r.top=h-h/4; FillRect(dc,&r,GetStockObject(WHITE_BRUSH)); } shadow_text(dc,"Listening test: this is what XP hears.  F11 to stop",w,h/30,h/26,0xffffff); }
const Scene listen_scene={"listen",s_init,vis_bars,li_over,0};
/* a square that flashes on every predicted beat: to line the picture up with the kick, by eye or by ears.exe's sync tool */
static void sy_over(HDC dc,int w,int h){ RECT r; char b[160]; r.left=w*2/5;r.right=w*3/5;r.top=h*3/10;r.bottom=h*13/20; FillRect(dc,&r,GetStockObject(M.beat-floor(M.beat)<0.25?WHITE_BRUSH:BLACK_BRUSH));
    sprintf(b,"The square should flash exactly on the kick.  F2 later, F3 earlier, F4 done.  Now %d ms ahead",(int)(M.lead*1000+0.5f)); shadow_text(dc,b,w,h/30,h/26,0xffffff); }
const Scene sync_scene={"sync",s_init,vis_bars,sy_over,0};
const Scene countdown_scene={"countdown",s_init,cd_draw,cd_over,0};
const Scene scenes[]={
    {"alchemy",s_init,s_feedback,NULL,64},{"bars",s_init,vis_bars,NULL,32},{"scope",s_init,vis_scope,NULL,32},
    {"tunnel",tunnel_init,tunnel_draw,NULL,32},{"maze",maze_init,maze_draw,NULL,64},{"pipes",pipes_init,pipes_draw,NULL,48},
    {"flying",fly_init,fly_draw,NULL,32},{"bliss",s_init,bliss_draw,NULL,32},{"plasma",s_init,plasma_draw,NULL,32},
    {"melt",melt_init,melt_draw,NULL,32},{"rotozoom",s_init,roto_draw,NULL,32},{"rain",rain_init,rain_draw,NULL,48},
    {"tiles",s_init,tiles_draw,NULL,32},{"logo",bounce_init,bounce_draw,bounce_over,32},{"bsod",bsod_init,bsod_draw,bsod_over,12},
    {"night",night_init,night_draw,NULL,64},{"dropper",drop_init,drop_draw,NULL,64},{"guestlist",guests_init,guests_draw,NULL,96},
};
const int nscenes=sizeof scenes/sizeof *scenes;
