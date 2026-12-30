/* Runs a recording through the analyser and prints one line per block:
 * time, beat, bpm, conf, bass, rms */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "../src/common.h"
int main(int c,char**v){ FILE*f=fopen(v[1],"rb"); float g=c>2?atof(v[2]):1; int16_t b[HOP]; double dc=0,pk=0; long n=0; fseek(f,78,0); an_init(); M.lead=c>3?atof(v[3]):0;
 while(fread(b,2,HOP,f)==HOP){ for(int i=0;i<HOP;i++){ double x=b[i]; if(!n&&!i)dc=x; dc+=(x-dc)*0.0043; x=(x-dc)*g; b[i]=x>32000?32000:x<-32000?-32000:x; } n+=HOP; an_block(b); an_frame(HOP/(double)RATE);
  printf("%.4f %.4f %.2f %.3f %.3f %.4f %d\n",n/(double)RATE,M.beat,M.bpm,M.conf,M.bass,M.rms,M.steady);} }
