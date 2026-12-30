/* Tries a guest's visual without a TV: vtest SCRIPT FRAMES.raw. Plays it 8 seconds of
 * invented house, then the same in silence, and says how it looked, as JSON. Exit 0 = it ran. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "../src/common.h"
#include "../src/script.h"
#define CW 640
#define CH 360
#define N 240
#define SHOTS 12
Music M; static uint32_t px[CW*CH],dk[CW*CH]; static unsigned char keep[N/8][CW*CH/64];
static double now(void){ struct timespec t; clock_gettime(CLOCK_PROCESS_CPUTIME_ID,&t); return t.tv_sec+t.tv_nsec/1e9; }
static int lum(uint32_t p){ return ((p>>16&255)*77+(p>>8&255)*151+(p&255)*28)>>8; }
static void music(int i,int on){ double t=i/30.0,f; int k; M.bpm=125; M.beat=8+t*125/60; f=M.beat-floor(M.beat); M.live=1; if(!on){ M.bass=M.mid=M.treb=M.level=0; memset(M.band,0,sizeof M.band); memset(M.wave,0,sizeof M.wave); return; }
  M.bass=(float)exp(-4*f); f=M.beat+0.5; f-=floor(f); M.treb=(float)(0.8*exp(-6*f)); M.mid=(float)(0.45+0.3*sin(t*2.1)); M.level=0.45f+0.45f*M.bass; for(k=0;k<NBANDS;k++){ double u=k/15.0; M.band[k]=(float)fmin(1,M.bass*(1-u)*(1-u)+M.treb*u+0.25*(1+sin(t*(1.3+u*3)+k*1.7))*0.6); } for(k=0;k<NWAVE;k++) M.wave[k]=(float)(M.bass*0.7*sin(k*0.05+t*9)+0.2*sin(k*0.21+t*5)+M.treb*0.3*sin(k*1.3+t*40)); }
static void esc(const char *s){ putchar('"'); for(;*s;s++) if(*s=='"'||*s=='\\') printf("\\%c",*s); else if((unsigned char)*s<32) putchar(' '); else putchar(*s); putchar('"'); }
int main(int c,char **v){ static char src[65536]; FILE *f; int n,i,j,x,y,pass,ok=1; double worst=0,sum=0,lit=0,move=0,react=0,mean=0; if(c<3) return 2; f=fopen(v[1],"rb"); if(!f) return 2; n=(int)fread(src,1,sizeof src,f); fclose(f); f=fopen(v[2],"wb"); if(!f) return 2;
  for(y=0;y<CH;y++) for(x=0;x<CW;x++) dk[y*CW+x]=y>330?0x245EDC:y>230+30*sin(x/120.0)?0x5A9A2A+(y&31)*256:0x3A78E0+(y/3)*0x010100; for(y=20;y<200;y+=60) for(j=0;j<26;j++) for(i=0;i<26;i++) dk[(y+j)*CW+14+i]=0xF0E090; vis_desk(dk,CW,CH);
  for(i=0;i<20;i++){ static uint32_t ic[1024]; static const uint32_t q[5]={0xFFF0C040,0xFF90B0D0,0xFFE04030,0xFF40A040,0xFF4060D0}; for(j=0;j<1024;j++){ int a=j%32-16,b=j/32-16; ic[j]=i%2?(a*a+b*b<200?q[i%5]:0):(abs(a)<13&&abs(b)<11?q[i%5]:0); } vis_icon(i,ic); }
  for(pass=0;pass<2&&ok;pass++){ static uint32_t prev[CW*CH]; memcpy(px,dk,sizeof px); if(!vis_load(src,n)){ ok=0; break; }
    for(i=0;i<N;i++){ double a; music(i,!pass); a=now(); if(!vis_draw(px,CW,CH,1/30.0f)){ ok=0; break; } a=now()-a; if(i>2){ sum+=a; if(a>worst)worst=a; }
      if(!pass&&i>=30&&(i-30)%17==0&&(i-30)/17<SHOTS){ for(y=0;y<CH;y+=2) for(x=0;x<CW;x+=2){ uint32_t p=px[y*CW+x]; fputc(p>>16&255,f);fputc(p>>8&255,f);fputc(p&255,f); } }
      if(i%8==0) for(y=0,j=0;y<CH;y+=8) for(x=0;x<CW;x+=8,j++){ int l=lum(px[(y+3)*CW+x+3]); if(!pass){ keep[i/8][j]=l; if(i>24){ lit+=l>20; mean+=l; } } else if(i>24) react+=abs(l-keep[i/8][j]); }
      if(!pass&&i>30&&i%8==1) for(j=0;j<CW*CH;j+=61) move+=abs(lum(px[j])-lum(prev[j])); if(i%8==0) memcpy(prev,px,sizeof px); } }
  fclose(f); { double k=(N/8-4)*(double)(CW*CH/64); printf("{\"ok\":%s,\"error\":",ok?"true":"false"); esc(ok?"":vis_err); printf(",\"ms\":%.1f,\"worst\":%.1f,\"lit\":%.3f,\"mean\":%.1f,\"move\":%.2f,\"react\":%.2f,\"over\":%d}\n",sum/(2*N-6)*1000,worst*1000,lit/k,mean/k,move/((N/8-4)*(CW*CH/61.0)),react/k,vis_over); }
  return !ok; }
