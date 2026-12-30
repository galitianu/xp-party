/* Runs on the Windows 10 laptop. Takes the sound at the line input of the "AV TO
 * USB2.0" capture card, never from a microphone, and serves it as raw 22050 Hz mono
 * 16-bit on 127.0.0.1:8012 for the show inside the VM.
 *
 *   ears.exe           keep a worker running      ears.exe run     one worker
 *   ears.exe tone      a synthetic 137 BPM beat, with the card's offset, instead of the card
 *   ears.exe test N    N seconds, levels on the console */
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <math.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
static int testing; static char dir[MAX_PATH];
static void lg(const char *f,...){ char b[700]; va_list a; SYSTEMTIME t; char p[MAX_PATH+20]; FILE *o; va_start(a,f); vsnprintf(b,sizeof b,f,a); va_end(a); GetLocalTime(&t); if(testing){ printf("%02d:%02d %s\n",t.wMinute,t.wSecond,b); fflush(stdout); return; } sprintf(p,"%sears.log",dir); o=fopen(p,"a"); if(!o) return; if(ftell(o)>1000000){ fclose(o); o=fopen(p,"w"); if(!o) return; } fprintf(o,"%02d:%02d:%02d %s\n",t.wHour,t.wMinute,t.wSecond,b); fclose(o); }
static double now(void){ static LARGE_INTEGER f; LARGE_INTEGER t; if(!f.QuadPart) QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t); return (double)t.QuadPart/f.QuadPart; }

/* the capture card, an ordinary Windows recording device; Windows converts to 48 kHz stereo */
static HWAVEIN wi; static WAVEHDR wh[32]; static int16_t wb[32][480*2]; static int wn;
static int card_open(void){ WAVEFORMATEX w={WAVE_FORMAT_PCM,2,48000,192000,4,16,0}; int i,n=waveInGetNumDevs(),id=-1; MMRESULT r; for(i=0;i<n;i++){ WAVEINCAPSA c; if(!waveInGetDevCapsA(i,&c,sizeof c)&&strstr(c.szPname,"AV TO USB")){ id=i; lg("card: %s",c.szPname); } }
  if(id<0){ lg("the AV TO USB2.0 card is not there"); return 0; } if((r=waveInOpen(&wi,id,&w,0,0,CALLBACK_NULL))){ lg("cannot open the card, error %u",r); return 0; }
  for(i=0;i<32;i++){ wh[i].lpData=(char*)wb[i]; wh[i].dwBufferLength=sizeof wb[i]; waveInPrepareHeader(wi,&wh[i],sizeof wh[i]); waveInAddBuffer(wi,&wh[i],sizeof wh[i]); } waveInStart(wi); return 1; }
static int card_read(int16_t *o,int n){ int k=0,m; while(n-k>=480&&(wh[wn].dwFlags&WHDR_DONE)){ m=wh[wn].dwBytesRecorded/4; memcpy(o+k*2,wb[wn],m*4); k+=m; wh[wn].dwFlags&=~WHDR_DONE; if(waveInAddBuffer(wi,&wh[wn],sizeof wh[wn])) return -1; wn=(wn+1)&31; } return k; }
/* a recording, 48 kHz stereo raw, at real-time pace: for tests */
static FILE *ff; static int file_read(int16_t *o,int n){ static double t0; static __int64 k; int m,r; if(!t0) t0=now(); m=(int)((now()-t0)*48000-k); if(m>n)m=n; if(m<=0) return 0; r=(int)fread(o,4,m,ff); if(r<m){ rewind(ff); r+=(int)fread(o+r*2,4,m-r,ff); } k+=r; return r; }
enum { CARD, TONE, REC };
static int tone(int16_t *o,int n){ static double t0; static __int64 k; int i,m; if(!t0) t0=now(); m=(int)((now()-t0)*48000-k); if(m>n)m=n; for(i=0;i<m;i++,k++){ double T=k/48000.0,bp=60/137.0,f=fmod(T,bp),h=fmod(T+bp/2,bp),v=0.7*sin(6.28318*(48*f+9*(1-exp(-f*30))))*exp(-f*9)+0.25*(rand()/16384.0-1)*exp(-h*30); o[i*2]=o[i*2+1]=(int16_t)(16400+v*7000); } return m; }

#define GATE 12.0   /* the card alone hisses at about 5; quiet music measured 57 */
static int worker(int secs,int src){ double raw=0,gain=0;
  WSADATA wd; SOCKET ls,us,c=INVALID_SOCKET,n; struct sockaddr_in ua; double uhi=-99; unsigned seq=0; struct sockaddr_in a; u_long nb=1; int one=1; double t0,last,rep,sq=0,ph=0,acc=0; int cnt=0,total=0,peak=0,f=0;
  static int16_t in[4800*2],out[4800];
  WSAStartup(MAKEWORD(2,2),&wd); ls=socket(AF_INET,SOCK_STREAM,0); memset(&a,0,sizeof a); a.sin_family=AF_INET; a.sin_port=htons(testing?8014:8012); a.sin_addr.s_addr=inet_addr("127.0.0.1"); if(bind(ls,(void*)&a,sizeof a)){ lg("port taken: already running?"); return 1; } listen(ls,2); ioctlsocket(ls,FIONBIO,&nb); timeBeginPeriod(1);
  us=socket(AF_INET,SOCK_DGRAM,0); if(bind(us,(void*)&a,sizeof a)) lg("udp port taken"); ioctlsocket(us,FIONBIO,&nb);
  if(src==CARD&&!card_open()) return 1;
  t0=last=rep=now();
  for(;;){ int i,k=0,r; Sleep(3);
    { char hb[16]; struct sockaddr_in f; int fl=sizeof f; while((r=recvfrom(us,hb,sizeof hb,0,(void*)&f,&fl))!=0){ if(r<0){ if(WSAGetLastError()==WSAECONNRESET) continue; break; } if(r==4&&hb[0]=='!'){ if(now()-uhi<3) sendto(us,hb+1,3,0,(void*)&ua,sizeof ua); }   /* sync.exe on this computer: an order for the show */
      if(r==2&&hb[0]=='h'){ if(now()-uhi>3) lg("the show says hello over udp"); uhi=now(); ua=f; } fl=sizeof f; } }
    n=accept(ls,NULL,NULL); if(n!=INVALID_SOCKET){ if(c!=INVALID_SOCKET) closesocket(c); c=n; ioctlsocket(c,FIONBIO,&nb); setsockopt(c,IPPROTO_TCP,TCP_NODELAY,(char*)&one,sizeof one); lg("the show connected"); }
    r=src==TONE?tone(in,4800):src==REC?file_read(in,4800):card_read(in,4800);
    if(r<0){ return 1; }
    for(i=0;i<r;i++){ double m=in[i*2]+in[i*2+1],v; static double dc,pk=400,g=1,e,hold; static int on;   /* the sum: a pre-out cable may carry one side only */
      if(!on){ dc=m; on=1; } dc+=(m-dc)*0.002; v=m-dc;      /* the card adds a constant half of full scale; this passes 15 Hz and up */
      raw+=v*v; e+=(v*v-e)*0.0002;                          /* loudness over 0.1 s */
      if(e>GATE*GATE) hold=48000*2.0; else if(hold>0) hold--;
      if(hold>0){ double w=fabs(v)>30000?30000:fabs(v); if(w>pk) pk+=(w-pk)*0.02; else pk*=0.9999980; if(pk<60) pk=60; }   /* follows the peaks, forgets over 10 s */
      g+=((hold>0?14000/pk:0)-g)*0.001; gain=g; v*=g; if(v>32000)v=32000; if(v<-32000)v=-32000;
      acc+=v; f++; ph+=22050; if(ph>=48000){ ph-=48000; out[k++]=(int16_t)(acc/f); acc=0; f=0; } sq+=(double)v*v; if(fabs(v)>peak)peak=(int)fabs(v); cnt++; }
    if(r) last=now(); total+=r;
    if(now()-uhi<3) for(i=0;i<k;i+=500){ char d[4+1000]; int m=k-i>500?500:k-i; seq++; memcpy(d,&seq,4); memcpy(d+4,out+i,m*2); sendto(us,d,4+m*2,0,(void*)&ua,sizeof ua); }
    if(c!=INVALID_SOCKET&&k){ int q=send(c,(char*)out,k*2,0); if(q!=k*2&&!(q<0&&WSAGetLastError()==WSAEWOULDBLOCK)){ lg("the show left"); closesocket(c); c=INVALID_SOCKET; } }
    if(now()-last>(total?6:45)){ lg("no sound data, starting over"); return 1; }
    if(now()-rep>=(testing?1:10)){ lg("in %.0f, gain %.0f, out %.3f peak %.2f, %.0f samples/s%s",cnt?sqrt(raw/cnt):0,gain,cnt?sqrt(sq/cnt)/32768:0,peak/32768.0,cnt/(now()-rep),now()-uhi<3?", show listening (udp)":c!=INVALID_SOCKET?", show listening (tcp)":""); rep=now(); sq=0;raw=0;peak=0;cnt=0; }
    if(secs&&now()-t0>secs){ return 0; } } }
int main(int n,char **v){ char *s; const char *m=n>1?v[1]:""; GetModuleFileNameA(NULL,dir,MAX_PATH); if((s=strrchr(dir,'\\'))) s[1]=0;
  if(!strcmp(m,"test")){ testing=1; return worker(n>2?atoi(v[2]):15,CARD); }
  if(!strcmp(m,"run")) return worker(0,CARD);
  if(!strcmp(m,"runfile")&&n>3){ ff=fopen(v[3],"rb"); return ff?worker(atoi(v[2]),REC):1; }
  if(!strcmp(m,"runtone")) return worker(n>2?atoi(v[2]):0,TONE);
  CreateMutexA(NULL,TRUE,"XPPartyEars"); if(GetLastError()==ERROR_ALREADY_EXISTS) return 0;
  for(;;){ STARTUPINFOA si; PROCESS_INFORMATION p; char c[MAX_PATH+20]; memset(&si,0,sizeof si); si.cb=sizeof si; sprintf(c,"\"%sears.exe\" %s",dir,!strcmp(m,"tone")?"runtone":"run"); if(CreateProcessA(NULL,c,NULL,NULL,FALSE,CREATE_NO_WINDOW,NULL,dir,&si,&p)){ WaitForSingleObject(p.hProcess,INFINITE); CloseHandle(p.hProcess); CloseHandle(p.hThread); } Sleep(2000); } }
