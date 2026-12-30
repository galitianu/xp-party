/* the sound of a sync.exe recording through the analyser: time, beat, bpm, conf */
#include <stdio.h>
#include <stdlib.h>
#include "../src/common.h"
int main(int c,char**v){ FILE*f=fopen(v[1],"rb"); int rn,ne; double rat,e; fread(&rn,4,1,f);fread(&ne,4,1,f);fread(&rat,8,1,f); for(int i=0;i<ne;i++)fread(&e,8,1,f);
 int16_t b[HOP]; int n=0; double dc=0,ph=0,acc=0,pk=60; int q=0,k=0; int16_t s; long t=0; an_init();
 while(fread(&s,2,1,f)==1){ double x=s; if(!t)dc=x; t++; dc+=(x-dc)*.002; x-=dc; double a=x<0?-x:x; if(a>pk)pk+=(a-pk)*.02; else pk*=.999998; x*=14000/pk; if(x>32000)x=32000; if(x<-32000)x=-32000; acc+=x;q++; ph+=22050; if(ph>=48000){ ph-=48000; b[n++]=acc/q; acc=0;q=0; if(n==HOP){ n=0; an_block(b); an_frame(HOP/(double)RATE); printf("%.4f %.4f %.2f %.3f\n",t/48000.0+rat,M.beat,M.bpm,M.conf); } } } }
