/* Is the show on the beat? Runs on the computer that runs the VM, next to ears.exe.
 *   sync.exe lead MS     how far the picture runs ahead     sync.exe on|off   the flashing square
 *   sync.exe measure [S] square on, then compares the kick from the capture card with the flash on this screen */
#include <winsock2.h>
#include <windows.h>
#include <mmsystem.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <math.h>
static double now(void){ static LARGE_INTEGER f; LARGE_INTEGER t; if(!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart/f.QuadPart; }
static void order(char c,int v){ char b[4]; struct sockaddr_in a; SOCKET s=socket(AF_INET,SOCK_DGRAM,0); b[0]='!';b[1]=c;b[2]=v&255;b[3]=v>>8; memset(&a,0,sizeof a); a.sin_family=AF_INET; a.sin_port=htons(8012); a.sin_addr.s_addr=inet_addr("127.0.0.1"); sendto(s,b,4,0,(void*)&a,sizeof a); }
#define MS 70000
static short raw[48000*62]; static double rat; static int rn; static float en[MS]; static double ed[400]; static int ne;
int main(int ac,char **av){ WSADATA w; const char *m=ac>1?av[1]:"measure"; WSAStartup(MAKEWORD(2,2),&w); timeBeginPeriod(1); SetProcessDPIAware(); setvbuf(stdout,NULL,_IONBF,0);
  if(!strcmp(m,"lead")&&ac>2){ order('L',atoi(av[2])); return 0; } if(!strcmp(m,"on")){ order('S',1); return 0; } if(!strcmp(m,"off")){ order('S',0); return 0; }
  { double secs=ac>2?atof(av[2]):25,t0,t; HWAVEIN wi; static WAVEHDR h[32]; static short b[32][960]; WAVEFORMATEX f={WAVE_FORMAT_PCM,2,48000,192000,4,16,0}; int i,k,id=-1,wn=0,last=1,lo=0,hi=0; double x1=0,x2=0; HDC sd=GetDC(NULL); int X=GetSystemMetrics(SM_CXSCREEN)/2,Y=GetSystemMetrics(SM_CYSCREEN)*19/40;
    if(secs>60) secs=60;
    for(i=0;i<(int)waveInGetNumDevs();i++){ WAVEINCAPSA c; waveInGetDevCapsA(i,&c,sizeof c); if(strstr(c.szPname,"AV TO USB")) id=i; } if(id<0||waveInOpen(&wi,id,&f,0,0,CALLBACK_NULL)){ puts("no card"); return 1; }
    for(i=0;i<32;i++){ h[i].lpData=(char*)b[i]; h[i].dwBufferLength=1920; waveInPrepareHeader(wi,&h[i],sizeof h[i]); waveInAddBuffer(wi,&h[i],sizeof h[i]); }
    order('S',1); Sleep(1500); t0=now(); waveInStart(wi);
    while((t=now()-t0)<secs){ while(h[wn].dwFlags&WHDR_DONE){ int n=h[wn].dwBytesRecorded/4; double ta=now()-t0; for(k=0;k<n;k++){ double v=h[wn].lpData?(double)b[wn][k*2]+b[wn][k*2+1]:0; int q=(int)((ta-(n-1-k)/48000.0)*1000); if(rn<48000*62){ raw[rn++]=(short)(v-32768); rat=ta-(n-1-k)/48000.0-rn/48000.0; } x1+=(v-x1)*0.18; x2+=(x1-x2)*0.026; if(q>=0&&q<MS) en[q]+=(float)fabs(x1-x2); } /* 200 to 1500 Hz */ h[wn].dwFlags&=~WHDR_DONE; waveInAddBuffer(wi,&h[wn],sizeof h[wn]); wn=(wn+1)&31; }
      { COLORREF c=GetPixel(sd,X,Y); int g=GetGValue(c); if(g>200) hi++; if(g<40) lo++; if(g>200&&!last){ if(ne<400) ed[ne++]=now()-t0; last=1; } if(g<40) last=0; } Sleep(1); }
    order('S',0); waveInStop(wi); if(ac>3){ FILE *o=fopen(av[3],"wb"); int z=ne; fwrite(&rn,4,1,o); fwrite(&z,4,1,o); fwrite(&rat,8,1,o); fwrite(ed,8,ne,o); fwrite(raw,2,rn,o); fclose(o); } printf("%d flashes in %.0f s; looks at the screen: %d white %d black\n",ne,secs,hi,lo); if(ne<8) return 1;
    { static double av_[600]; double mx=0,med=0; int pk=0,j,c=0; for(i=0;i<ne;i++){ int q=(int)(ed[i]*1000); if(q<350||q>secs*1000-350||ed[i]<1) continue; c++; for(j=0;j<600;j++) av_[j]+=(en[q+j-300]+en[q+j-301]+en[q+j-299])/3; }
      for(j=60;j<540;j++){ med+=av_[j]/480; if(av_[j]>mx){ mx=av_[j]; pk=j; } } j=pk; while(j>60&&av_[j-1]>med+(mx-med)*0.2) j--;
      printf("kick heard at %+d ms from the flash (loudest %+d, contrast %.1f, %d beats)\n=> the picture on this screen is %d ms %s\n",j-300-5,pk-300-5,mx/med,c,abs(j-305),j-305<0?"LATE":"early"); }
    return 0; } }
