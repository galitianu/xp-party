/* Turns sound into M: spectrum bands, a waveform, and a beat clock.
 * Tempo is the autocorrelation of the bass onset envelope; phase is the best
 * match of that envelope with a pulse train at the tempo found. */
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include "common.h"
#define N 1024
#define ENV 512                       /* onset history, about 6 s */
#define PI 3.14159265f

Music M;
static float hist[N], win[N], re[N], im[N], cs[N/2], sn[N/2];
static float env[ENV]; static int envn, blocks;
static float prevb, peak[NBANDS], pkb, pkm, pkt, pkl, gain = 1;
static float quiet = 99, tgt[NBANDS], tb, tm, tt, tl;
static double taps[8]; static int ntap;
static double clk;                    /* beat position of the sound as it reaches us; M.beat runs M.lead ahead */
#define PAST 160                      /* 1.8 s of levels, replayed one beat later minus the lead */
typedef struct { float b,m,t,l,band[NBANDS],wave[NWAVE]; } Lv;
static Lv past[PAST]; static int pn; static float wv[NWAVE], since, dev=1, mis=1, avg;


static unsigned rs = 2463534242u;
static unsigned rnd(void){ rs ^= rs<<13; rs ^= rs>>17; rs ^= rs<<5; return rs; }
float frnd(void){ return (rnd() & 0xffffff) / 16777216.0f; }
int irnd(int n){ return n > 0 ? (int)(rnd() % (unsigned)n) : 0; }

void an_init(void){
    int i;
    for(i=0;i<N;i++) win[i] = 0.5f - 0.5f*cosf(2*PI*i/N);
    for(i=0;i<N/2;i++){ cs[i]=cosf(2*PI*i/N); sn[i]=-sinf(2*PI*i/N); }
    memset(&M,0,sizeof M); M.bpm = 130; clk=0; pn=0;
}

static void fft(void){
    int i,j=0,k,len;
    for(i=1;i<N;i++){ int b=N>>1; for(;j&b;b>>=1) j^=b; j^=b;
        if(i<j){ float t=re[i];re[i]=re[j];re[j]=t; t=im[i];im[i]=im[j];im[j]=t; } }
    for(len=2;len<=N;len<<=1){ int h=len/2, st=N/len;
        for(i=0;i<N;i+=len) for(k=0;k<h;k++){
            float wr=cs[k*st], wi=sn[k*st], a=re[i+k+h], b=im[i+k+h];
            float xr=a*wr-b*wi, xi=a*wi+b*wr;
            re[i+k+h]=re[i+k]-xr; im[i+k+h]=im[i+k]-xi; re[i+k]+=xr; im[i+k]+=xi; } }
}

/* follow the loudest recent value, forget it slowly: automatic gain */
static float agc(float v, float *pk){
    if(v > *pk) *pk = v; else *pk *= 0.9992f;
    if(*pk < 1e-4f) *pk = 1e-4f;
    v /= *pk; return v > 1 ? 1 : v;
}

static void tempo(void){
    static float e[ENV], ac[4*54+4];
    const float fr = (float)RATE/HOP;
    float mean=0, best=-1, bb=0, a0=0, s; int i, L; float b;
    for(i=0;i<ENV;i++){ e[i]=env[(envn+i)%ENV]; mean+=e[i]; }
    mean/=ENV; for(i=0;i<ENV;i++){ e[i]-=mean; a0+=e[i]*e[i]; }
    if(a0 < 1e-3f){ M.conf=0; return; }
    for(L=0;L<4*54+4;L++){ s=0; for(i=L;i<ENV;i++) s+=e[i]*e[i-L]; ac[L]=s/a0*ENV/(ENV-L); }
    if(!M.manual){
        for(b=100;b<170;b+=0.25f){
            /* every one of the next four beats has to agree, which is what rules
             * out dotted basslines; the prior mildly prefers techno tempos */
            float lo=9; s=0;
            for(i=1;i<=4;i++){ float l=i*60*fr/b, v; int q=(int)l; l-=q; v=ac[q]*(1-l)+ac[q+1]*l; s+=v; if(v<lo) lo=v; }
            s=(s/4+lo)*0.5f*expf(-(b-132)*(b-132)/(2*30*30.0f));
            if(s>best){ best=s; bb=b; }
        }
        M.conf = best;
        if(M.conf > 0.15f && fabsf(bb-M.bpm) > 1) M.bpm += (fabsf(bb-M.bpm) < 3 ? 0.25f : 0.6f)*(bb-M.bpm);
    }
    /* phase: how many blocks ago was the last kick */
    { float lag=60*fr/M.bpm, bp=0; double ph, err; best=-1e9f;
      for(b=0;b<lag;b+=0.5f){ float p; s=0;
        for(p=ENV-1-b;p>=1;p-=lag){ int q=(int)p; float f=p-q; s+=e[q]*(1-f)+(q+1<ENV?e[q+1]*f:0); }
        if(s>best){ best=s; bp=b; } }
      if(best<=0) return;
      /* the FFT window smears an onset; this offset is measured by test/beat.c */
      ph = (bp + 5.5f)/lag;
      err = ph - (clk - floor(clk));
      err -= floor(err+0.5);
      clk += err * (fabs(err)>0.2 ? 0.5 : 0.3);
      if(!M.manual && M.conf>0.15f && fabs(err)<0.1) M.bpm += (float)err*2;   /* a steady error means the tempo is slightly off */
    }
}

void an_block(const int16_t *s){
    int i,k; float e=0, sum=0;
    memmove(hist,hist+HOP,(N-HOP)*sizeof(float));
    for(i=0;i<HOP;i++){ float v=s[i]/32768.0f; hist[N-HOP+i]=v; e+=v*v; }
    M.rms = sqrtf(e/HOP);
    if(M.rms > 0.002f) quiet=0; else quiet += (float)HOP/RATE;
    if(quiet > 3){ M.live=0; return; }
    M.live=1;
    for(i=0;i<N;i++){ re[i]=hist[i]*win[i]; im[i]=0; }
    fft();
    for(i=0;i<N/2;i++) re[i]=sqrtf(re[i]*re[i]+im[i]*im[i])/N;
    for(k=0;k<NBANDS;k++){
        int a=(int)(2*powf(200,k/(float)NBANDS)), b=(int)(2*powf(200,(k+1)/(float)NBANDS));
        if(b<=a) b=a+1;
        for(sum=0,i=a;i<b;i++) sum+=re[i];
        tgt[k]=powf(agc(sum/(b-a),&peak[k]),0.8f);
    }
    for(sum=0,i=2;i<7;i++) sum+=re[i];
    tb=agc(sum,&pkb);
    env[envn] = tb>prevb ? tb-prevb : 0; envn=(envn+1)%ENV; prevb=tb;
    for(sum=0,i=12;i<90;i++) sum+=re[i];
    tm=agc(sum,&pkm);
    for(sum=0,i=150;i<450;i++) sum+=re[i];
    tt=agc(sum,&pkt);
    tl=agc(M.rms,&pkl);
    { float m=0; for(i=0;i<N;i++) if(fabsf(hist[i])>m) m=fabsf(hist[i]);
      m = m>0.001f ? 0.9f/m : 0; gain += 0.1f*(m-gain);
      for(i=0;i<NWAVE;i++){ float v=hist[N-NWAVE+i]*gain; wv[i]=v>1?1:v<-1?-1:v; } }
    { Lv *p=&past[pn%PAST]; float fr=(float)RATE/HOP; int lag=(int)(60*fr/M.bpm+0.5f);
      p->b=tb;p->m=tm;p->t=tt;p->l=tl; memcpy(p->band,tgt,sizeof tgt); memcpy(p->wave,wv,sizeof wv); pn++; since=0;
      /* does this beat look like the one before? */
      if(pn>PAST&&lag<PAST){ float o=past[(pn-1-lag)%PAST].b; avg+=0.01f*(tb-avg); dev+=0.008f*(fabsf(tb-avg)-dev); mis+=0.008f*(fabsf(tb-o)-mis); }
      M.steady = pn>PAST && M.conf>0.12f && mis < dev*(M.steady?0.85f:0.7f); }
    if(++blocks%32==0) tempo();
}

static void ease(float *v, float t, float dt){
    if(t>*v) *v=t; else { *v -= dt*3.2f; if(*v<t) *v=t; }
}

void an_frame(double dt){
    int i; double f;
    if(dt>0.25) dt=0.25;
    clk += dt*M.bpm/60; since+=(float)dt; M.beat = clk + M.lead*M.bpm/60;
    if(!M.live){                      /* nothing plugged in: pretend, so the show never stops */
        static double t; t+=dt; f=M.beat-floor(M.beat);
        tb=(float)exp(-4*f); tl=0.5f+0.4f*tb; tm=0.35f+0.3f*(float)sin(t*0.9);
        f=M.beat*2-floor(M.beat*2); tt=0.6f*(float)exp(-6*f);
        for(i=0;i<NBANDS;i++){ float u=i/(float)NBANDS;
            tgt[i]=tb*(1-u)*(1-u)+tt*u*0.8f+0.25f*(1+(float)sin(t*(1.3+u*3)+i*1.7))*(0.6f-0.3f*u);
            if(tgt[i]>1) tgt[i]=1; }
        for(i=0;i<NWAVE;i++) M.wave[i]=(float)(tb*0.7*sin(i*0.05+t*9)+0.2*sin(i*0.21+t*5)+tt*0.3*sin(i*1.3+t*40));
    }
    if(M.live && M.steady && M.lead>0){       /* show the same moment of the previous beat, the lead early; 23 ms is half the FFT window */
        int ago=(int)((60/M.bpm-M.lead-0.023f-since)*RATE/HOP+0.5f); const Lv *p;
        if(ago<0) ago=0; if(ago>PAST-2) ago=PAST-2; p=&past[(pn-1-ago)%PAST];
        ease(&M.bass,p->b,(float)dt); ease(&M.mid,p->m,(float)dt); ease(&M.treb,p->t,(float)dt); ease(&M.level,p->l,(float)dt);
        for(i=0;i<NBANDS;i++) ease(&M.band[i],p->band[i],(float)dt);
        memcpy(M.wave,p->wave,sizeof M.wave); return;
    }
    if(M.live) memcpy(M.wave,wv,sizeof wv);
    ease(&M.bass,tb,(float)dt); ease(&M.mid,tm,(float)dt); ease(&M.treb,tt,(float)dt); ease(&M.level,tl,(float)dt);
    for(i=0;i<NBANDS;i++) ease(&M.band[i],tgt[i],(float)dt);
}

void an_tap(double now){
    double d;
    if(ntap && now-taps[ntap-1]>2) ntap=0;
    if(ntap==8){ memmove(taps,taps+1,7*sizeof(double)); ntap=7; }
    taps[ntap++]=now;
    if(ntap<4) return;
    d=(taps[ntap-1]-taps[0])/(ntap-1);
    if(d<0.25||d>1) return;
    M.bpm=(float)(60/d); M.manual=1;
    { double a=0.11*M.bpm/60; clk=floor(clk+a+0.5)-a; }   /* a tap is heard live; the sound gets here 110 ms later */
}
void an_tap_clear(void){ M.manual=0; ntap=0; }
