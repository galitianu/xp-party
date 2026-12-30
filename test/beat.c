/* Feeds synthetic techno to the analyser and checks tempo and beat phase. */
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
#include "../src/common.h"
int main(void){
    float bpms[]={120,126,128,133,140,150}; int fail=0;
    for(int t=0;t<6;t++){
        an_init(); double bp=60.0/bpms[t]; int16_t b[HOP]; double worst=0,sum=0; int cnt=0;
        long n=0;
        for(int k=0;k<RATE*24/HOP;k++){
            for(int i=0;i<HOP;i++,n++){
                double T=n/(double)RATE+0.137, f=fmod(T,bp), h=fmod(T+bp/2,bp), s16=fmod(T,bp/4);
                double v=0.7*sin(2*M_PI*(48*f+ 9*(1-exp(-f*30))))*exp(-f*9);
                v+=0.25*((rand()/(double)RAND_MAX)*2-1)*exp(-h*30);
                v+=0.22*sin(2*M_PI*55*(1+((int)(T/(bp/4))%3))*T)*exp(-s16*8);
                v+=0.05*((rand()/(double)RAND_MAX)*2-1);
                b[i]=(int16_t)(v*14000);
            }
            an_block(b); an_frame(HOP/(double)RATE);
            double T=n/(double)RATE+0.137;
            if(n>RATE*12){ double e=M.beat-T/bp; e-=floor(e+0.5); sum+=e; cnt++; if(fabs(e)>worst) worst=fabs(e); }
        }
        int ok=fabs(M.bpm-bpms[t])<0.6 && worst<0.12; fail+=!ok;
        printf("%5.1f -> %6.2f bpm conf %.2f  phase mean %+.3f worst %.3f beats  %s\n",bpms[t],M.bpm,M.conf,sum/cnt,worst,ok?"ok":"FAIL");
    }
    return fail;
}
