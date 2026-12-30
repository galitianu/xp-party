/* How late is the picture? Stands in for ears.exe: sends silence with a marker every
 * 1.2 s, times the show's answer and the white square on this computer's screen.
 *   probe.exe udp|tcp [seconds] */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
static double now(void){ static LARGE_INTEGER f; LARGE_INTEGER t; if(!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart/f.QuadPart; }
#define GW 128
#define GH 72
static HDC sd,md; static unsigned *px; static int vx,vy,vw,vh;
static int whites(void){ int i,n=0; StretchBlt(md,0,0,GW,GH,sd,vx,vy,vw,vh,SRCCOPY); GdiFlush(); for(i=0;i<GW*GH;i++) if((px[i]&0xf0f0f0)==0xf0f0f0) n++; return n; }
static int cmp(const void *a,const void *b){ double d=*(double*)a-*(double*)b; return d<0?-1:d>0; }
static void rep(const char *n,double *v,int k){ if(!k){ printf("%s: never seen\n",n); return; } qsort(v,k,sizeof *v,cmp); printf("%s: median %.0f ms, best %.0f, worst %.0f (%d times)\n",n,v[k/2]*1000,v[0]*1000,v[k-1]*1000,k); }
int main(int ac,char **av){ int udp=ac<2||strcmp(av[1],"tcp"); double secs=ac>2?atof(av[2]):20,t0,sent=0,next,pace,e[99],s[99],grab=0; int ne=0,ns=0,nsent=0,waitE=0,waitS=0,base=0,grabs=0; WSADATA w; SOCKET ls,us,c=INVALID_SOCKET,n; struct sockaddr_in a,ua; int hi=0; u_long nb=1; int one=1; unsigned seq=1u<<30; BITMAPINFO b;
  SetProcessDPIAware(); setvbuf(stdout,NULL,_IONBF,0); timeBeginPeriod(1); WSAStartup(MAKEWORD(2,2),&w); memset(&a,0,sizeof a); a.sin_family=AF_INET; a.sin_port=htons(8012); a.sin_addr.s_addr=inet_addr("127.0.0.1");
  ls=socket(AF_INET,SOCK_STREAM,0); us=socket(AF_INET,SOCK_DGRAM,0); if(bind(ls,(void*)&a,sizeof a)||(udp&&bind(us,(void*)&a,sizeof a))){ puts("port taken"); return 1; } listen(ls,2); ioctlsocket(ls,FIONBIO,&nb); ioctlsocket(us,FIONBIO,&nb);
  vx=GetSystemMetrics(SM_XVIRTUALSCREEN);vy=GetSystemMetrics(SM_YVIRTUALSCREEN);vw=GetSystemMetrics(SM_CXVIRTUALSCREEN);vh=GetSystemMetrics(SM_CYVIRTUALSCREEN); sd=GetDC(NULL); md=CreateCompatibleDC(sd); memset(&b,0,sizeof b); b.bmiHeader.biSize=40;b.bmiHeader.biWidth=GW;b.bmiHeader.biHeight=-GH;b.bmiHeader.biPlanes=1;b.bmiHeader.biBitCount=32; SelectObject(md,CreateDIBSection(md,&b,0,(void**)&px,NULL,0)); SetStretchBltMode(md,COLORONCOLOR);
  printf("%s, screen %dx%d at %d,%d, %d monitors\n",udp?"udp":"tcp",vw,vh,vx,vy,GetSystemMetrics(SM_CMONITORS)); t0=pace=now(); next=t0+6;
  while(now()-t0<secs+6){ short o[2048]; int k,i,mark=0,r; char h[64]; struct sockaddr_in f; int fl=sizeof f; Sleep(1);
    n=accept(ls,NULL,NULL); if(n!=INVALID_SOCKET){ c=n; ioctlsocket(c,FIONBIO,&nb); setsockopt(c,IPPROTO_TCP,TCP_NODELAY,(char*)&one,sizeof one); if(!udp) printf("tcp connected at %.1f s\n",now()-t0); }
    if(udp) while((r=recvfrom(us,h,64,0,(void*)&f,&fl))>0){ if(r==2){ if(!hi) printf("udp hello at %.1f s\n",now()-t0); hi=1; ua=f; } if(r==1&&waitE){ e[ne++]=now()-sent; waitE=0; } }
    if(!udp&&c!=INVALID_SOCKET&&recv(c,h,64,0)>0&&waitE){ e[ne++]=now()-sent; waitE=0; }
    k=(int)((now()-pace)*22050); if(k>=66){ if(k>2048)k=2048; pace+=k/22050.0; memset(o,0,sizeof o);
      static int left; if(now()>next){ next+=1.2; left=512; sent=now(); if(waitS||waitE) printf("  lost one (answer %d screen %d)\n",waitE,waitS); waitE=waitS=1; nsent++; base=whites(); }
      for(i=0;i<k&&left>0;i++,left--) o[i]=(left&1)?-32768:32767;
      if(udp&&hi){ for(i=0;i<k;i+=500){ char d[1004]; int m=k-i>500?500:k-i; seq++; memcpy(d,&seq,4); memcpy(d+4,o+i,m*2); sendto(us,d,4+m*2,0,(void*)&ua,sizeof ua); } }
      if(!udp&&c!=INVALID_SOCKET) send(c,(char*)o,k*2,0); }
    if(waitS&&now()-sent<1.15){ double g=now(); if(whites()>base+100){ s[ns++]=now()-sent; waitS=0; } grab+=now()-g; grabs++; } }
  printf("%d markers sent, one look at the screen takes %.0f ms\n",nsent,grabs?grab/grabs*1000:0); rep("sound reaches the show",e,ne); rep("picture on this screen",s,ns); return 0; }
