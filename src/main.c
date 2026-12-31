/* XP party visuals. Alternates between real windows on the desktop and
 * full-screen scenes, all timed to the sound card's line-in.
 *   F6 stay on this one   F7 test midnight   F8 tap tempo (Shift+F8: automatic)
 *   F11 hear what arrives (listening test, 2 minutes at most)
 *   F2 picture later   F3 picture earlier   F4 flash on the beat, to check that
 *   F9 next   F10 hide everything / resume   Ctrl+Alt+Q quit */
#include <winsock2.h>
#include "show.h"
#include <mmsystem.h>
#include <math.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
int SW,SH; HINSTANCE hinst; char party[128]="NYE 2026 - live from the basement";
static char dir[MAX_PATH]; static HWND mainw,full; static int quit;
static LARGE_INTEGER qf; static double now(void){ LARGE_INTEGER t; QueryPerformanceCounter(&t); return (double)t.QuadPart/qf.QuadPart; }
static const char *path(const char *n){ static char p[4][MAX_PATH+40]; static int i; i=(i+1)&3; sprintf(p[i],"%s%s",dir,n); return p[i]; }
void logf_(const char *fmt,...){ SYSTEMTIME t; va_list a; FILE *f=fopen(path("show.log"),"a"); if(!f) return; if(ftell(f)>2000000){ fclose(f); f=fopen(path("show.log"),"w"); if(!f) return; }
    GetLocalTime(&t); fprintf(f,"%02d:%02d:%02d ",t.wHour,t.wMinute,t.wSecond); va_start(a,fmt); vfprintf(f,fmt,a); va_end(a); fputc('\n',f); fclose(f); }
static LONG WINAPI crash(EXCEPTION_POINTERS *e){ logf_("CRASH %08lx at %p (base %p)",e->ExceptionRecord->ExceptionCode,e->ExceptionRecord->ExceptionAddress,(void*)GetModuleHandle(NULL)); ExitProcess(3); return 0; }

/* ---- line-in, polled from the main loop ---- */
#define NB 48
static HWAVEIN wi; static WAVEHDR wh[NB]; static int16_t wb[NB][HOP]; static int wn; static double wlast; static int wdev;
static void audio_close(void){ int i; if(!wi) return; waveInReset(wi); for(i=0;i<NB;i++) waveInUnprepareHeader(wi,&wh[i],sizeof wh[i]); waveInClose(wi); wi=NULL; }
static void audio_open(void){ WAVEFORMATEX f; int i; MMRESULT r; memset(&f,0,sizeof f); f.wFormatTag=WAVE_FORMAT_PCM; f.nChannels=1; f.nSamplesPerSec=RATE; f.wBitsPerSample=16; f.nBlockAlign=2; f.nAvgBytesPerSec=RATE*2;
    wlast=now(); r=waveInOpen(&wi,wdev<0?WAVE_MAPPER:(UINT)wdev,&f,0,0,CALLBACK_NULL); if(r){ static int said; if(!said++) logf_("audio: cannot open recording device %d (error %u)",wdev,r); wi=NULL; return; }
    memset(wh,0,sizeof wh); wn=0; for(i=0;i<NB;i++){ wh[i].lpData=(char*)wb[i]; wh[i].dwBufferLength=HOP*2; waveInPrepareHeader(wi,&wh[i],sizeof wh[i]); waveInAddBuffer(wi,&wh[i],sizeof wh[i]); } waveInStart(wi); logf_("audio: listening"); }
/* ---- listening test: play what arrives, to judge the delay by ear ---- */
#define NO 24
static HWAVEOUT wo; static WAVEHDR oh[NO]; static int16_t ob[NO][HOP]; static int on_; static double since_listen; static int odrop,ogap;
static int oq(void){ int i,n=0; for(i=0;i<NO;i++) if((oh[i].dwFlags&WHDR_INQUEUE)) n++; return n; }
static void out_put(const void *b){ WAVEHDR *h=&oh[on_]; if(h->dwFlags&WHDR_INQUEUE){ odrop++; return; } if(b) memcpy(ob[on_],b,HOP*2); else memset(ob[on_],0,HOP*2); h->dwFlags&=~WHDR_DONE; waveOutWrite(wo,h,sizeof *h); on_=(on_+1)%NO; }
static void out_block(const void *b){ int q,i; if(!wo) return; q=oq(); if(!q){ ogap++; for(i=0;i<3;i++) out_put(NULL); } if(q>9){ odrop++; return; } out_put(b); }   /* 35 ms in hand, never over 120 */
static void out_close(void){ int i; if(!wo) return; waveOutReset(wo); for(i=0;i<NO;i++) waveOutUnprepareHeader(wo,&oh[i],sizeof oh[i]); waveOutClose(wo); wo=NULL; logf_("listening test over: %d gaps, %d blocks dropped",ogap-1,odrop); }
static int out_open(void){ WAVEFORMATEX f; int i; MMRESULT r; memset(&f,0,sizeof f); f.wFormatTag=WAVE_FORMAT_PCM; f.nChannels=1; f.nSamplesPerSec=RATE; f.wBitsPerSample=16; f.nBlockAlign=2; f.nAvgBytesPerSec=RATE*2;
    if((r=waveOutOpen(&wo,WAVE_MAPPER,&f,0,0,CALLBACK_NULL))){ logf_("listening test: no sound output (error %u)",r); wo=NULL; return 0; } memset(oh,0,sizeof oh); on_=odrop=ogap=0; for(i=0;i<NO;i++){ oh[i].lpData=(char*)ob[i]; oh[i].dwBufferLength=HOP*2; waveOutPrepareHeader(wo,&oh[i],sizeof oh[i]); } return 1; }

/* ---- sound over TCP: ears.exe on the computer that runs the VM. 10.0.2.2 is that
 * computer as VirtualBox NAT shows it. Raw 22050 Hz mono 16-bit. Wins over line-in. */
static SOCKET ns=INVALID_SOCKET; static int nstate; static double nt,ndata; static char nb_[HOP*2]; static int nfill; static char ears[64];
static void net_drop(const char *why){ if(nstate==2) logf_("ears: %s",why); closesocket(ns); ns=INVALID_SOCKET; nstate=0; nt=now(); nfill=0; }
/* a marker no music contains (ears.exe never sends full scale): the delay probe times it */
static double marked=-99; static int probing; static int is_mark(const int16_t *b){ int i,k=0; for(i=0;i+1<HOP;i++) if(b[i]==32767&&b[i+1]==-32768) k++; return k>=8; }
static struct sockaddr_in ea; static void got_block(SOCKET s,int udp){ const int16_t *b=(const int16_t*)nb_; if(is_mark(b)){ if(now()-marked>0.3){ marked=now(); probing=1; if(udp) sendto(s,"k",1,0,(struct sockaddr*)&ea,sizeof ea); else send(s,"k",1,0); } memset(nb_,0,HOP*2); } an_block(b); out_block(nb_); }
/* UDP first: VirtualBox NAT and XP hold small TCP segments back. We say hello every second, sound comes back. */
static int order_lead=-1,order_sync=-1; static SOCKET us=INVALID_SOCKET; static double uhi,udata=-99; static int ulost; static unsigned useq; static char ub[1500];
static int udp_poll(void){ int r,o,n=0; if(us==INVALID_SOCKET){ u_long nb=1; us=socket(AF_INET,SOCK_DGRAM,0); if(us==INVALID_SOCKET) return 0; ioctlsocket(us,FIONBIO,&nb); }
    if(now()-uhi>1){ uhi=now(); sendto(us,"hi",2,0,(struct sockaddr*)&ea,sizeof ea); }
    while(n++<400&&(r=recv(us,ub,sizeof ub,0))!=0){ unsigned q; if(r<0){ if(WSAGetLastError()==WSAECONNRESET) continue; break; } if(r==3){ int v=(unsigned char)ub[1]|(unsigned char)ub[2]<<8; if(ub[0]=='L') order_lead=v; if(ub[0]=='S') order_sync=v; continue; }   /* from ears.exe: set the lead, sync test on or off */
        if(r<4) continue; memcpy(&q,ub,4); if(udata>0&&q>useq+1) ulost+=q-useq-1; useq=q;
        if(now()-udata>2){ logf_("ears: sound over udp from %s",ears); nfill=0; } udata=now();
        for(o=4;o<r;){ int k=HOP*2-nfill; if(k>r-o)k=r-o; memcpy(nb_+nfill,ub+o,k); nfill+=k; o+=k; if(nfill==HOP*2){ got_block(us,1); nfill=0; } } }
    return now()-udata<2; }
static int net_poll(void){ int r,n=0; char *c; if(!ears[0]) return 0;
    if(!ea.sin_port&&(c=strchr(ears,':'))){ char h[64]; strcpy(h,ears); h[c-ears]=0; ea.sin_family=AF_INET; ea.sin_addr.s_addr=inet_addr(h); ea.sin_port=htons((u_short)atoi(c+1)); }
    if(udp_poll()){ if(nstate) net_drop("using udp instead"); nt=now(); return 1; }
    if(nstate==0){ struct sockaddr_in a; u_long nb=1; if(now()-nt<3) return 0; nt=now(); memset(&a,0,sizeof a); a.sin_family=AF_INET; if((c=strchr(ears,':'))){ char h[64]; strcpy(h,ears); h[c-ears]=0; a.sin_addr.s_addr=inet_addr(h); a.sin_port=htons((u_short)atoi(c+1)); }
        ns=socket(AF_INET,SOCK_STREAM,0); if(ns==INVALID_SOCKET) return 0; ioctlsocket(ns,FIONBIO,&nb); connect(ns,(struct sockaddr*)&a,sizeof a); nstate=1; return 0; }
    if(nstate==1){ fd_set w; struct timeval z={0,0}; FD_ZERO(&w); FD_SET(ns,&w); if(select(0,NULL,&w,NULL,&z)==1){ nstate=2; ndata=now(); logf_("ears: connected to %s",ears); } else if(now()-nt>5) net_drop(""); return 0; }
    while(n<200&&(r=recv(ns,nb_+nfill,HOP*2-nfill,0))>0){ nfill+=r; if(nfill==HOP*2){ got_block(ns,0); nfill=0; n++; } ndata=now(); }
    if(r==0||(r<0&&WSAGetLastError()!=WSAEWOULDBLOCK)) net_drop("connection closed"); else if(now()-ndata>4) net_drop("went silent");
    return nstate==2; }
static void audio_poll(void){ int n=0; if(net_poll()){ if(wi) audio_close(); wlast=now(); return; } if(wi) while((wh[wn].dwFlags&WHDR_DONE)&&n++<NB){ an_block(wb[wn]); wh[wn].dwFlags&=~WHDR_DONE; waveInAddBuffer(wi,&wh[wn],sizeof wh[wn]); wn=(wn+1)%NB; }
    if(n) wlast=now(); else if(now()-wlast>5){ M.live=0; audio_close(); audio_open(); } }   /* stalled or unplugged: try again */

/* ---- full-screen canvas ---- */
static Cv cv,back; static float lum,room; static int divi;
static float meanlum(const Cv *c){ int i,n=c->w*c->h; unsigned s=0,k=0; for(i=0;i<n;i+=37){ uint32_t p=c->px[i]; s+=((p>>16&255)*77+(p>>8&255)*151+(p&255)*28)>>8; k++; } return k?(float)s/k:0; }
static void limit(float dt){     /* no strobing: brightness may rise by 60 a second, saved up to at most 24 (under a tenth), so one soft pulse per beat is on time */
    float m=meanlum(&cv),mx; room+=60*dt; if(room>24) room=24; mx=lum+room; if(m>lum) room-=(m<mx?m:mx)-lum; int i,n=cv.w*cv.h,a; if(m<=mx||m<1){ lum=m; return; } a=(int)(256*mx/m); lum=mx;
    for(i=0;i<n;i++){ uint32_t p=cv.px[i]; cv.px[i]=((((p&0xff00ff)*a)>>8)&0xff00ff)|((((p&0xff00)*a)>>8)&0xff00); } }
static void canvases(int d){ divi=d; cv_free(&cv); cv_free(&desk); cv_make(&cv,SW/d,SH/d); cv_make(&desk,SW/d,SH/d); logf_("canvas %dx%d",cv.w,cv.h); }
/* without CAPTUREBLT, so the QR code and the pop-ups stay out of the picture */
static void grab(void){ HDC s=GetDC(NULL); SetStretchBltMode(desk.dc,HALFTONE); StretchBlt(desk.dc,0,0,desk.w,desk.h,s,0,0,SW,SH,SRCCOPY); ReleaseDC(NULL,s); GdiFlush(); { int i; for(i=0;i<desk.w*desk.h;i++) desk.px[i]&=0xffffff; } lum=meanlum(&desk); }
static uint32_t *keep; /* scenes that feed back must not see the dimmed copy */
static void present(const Scene *s,float dt){ HDC dc=GetDC(full); int n=cv.w*cv.h; GdiFlush(); memcpy(keep,cv.px,n*4); limit(dt); SetStretchBltMode(dc,COLORONCOLOR);
    if(s->overlay){ if(!back.px) cv_make(&back,SW,SH); SetStretchBltMode(back.dc,COLORONCOLOR); StretchBlt(back.dc,0,0,SW,SH,cv.dc,0,0,cv.w,cv.h,SRCCOPY); s->overlay(back.dc,SW,SH); BitBlt(dc,0,0,SW,SH,back.dc,0,0,SRCCOPY); }
    else StretchBlt(dc,0,0,SW,SH,cv.dc,0,0,cv.w,cv.h,SRCCOPY);
    GdiFlush(); memcpy(cv.px,keep,n*4); ReleaseDC(full,dc); }

/* ---- what plays next ---- */
static const Scene *cur; static int inact=-1,paused,locked,only=-1; static double ends; static int bag[2][32],nbag[2];
static int draw_bag(int k,int n){ int i,v; static int last[2]={-1,-1}; if(!nbag[k]){ for(i=0;i<n;i++) bag[k][i]=i; nbag[k]=n; } do{ i=irnd(nbag[k]); v=bag[k][i]; }while(v==last[k]&&nbag[k]>1); bag[k][i]=bag[k][--nbag[k]]; last[k]=v; return v; }
static int soak; static const char *res(void){ static char b[60]; if(soak){ HBRUSH t=CreateSolidBrush(0); HWND w=CreateWindowExA(0,"XPPartyMain","t",WS_POPUP,0,0,1,1,NULL,NULL,hinst,NULL); sprintf(b,"slot gdi %u user %u",LOWORD(t),LOWORD(w)); DestroyWindow(w); DeleteObject(t); return b; }   /* the next free slot climbs if handles leak; works in Wine too */
    sprintf(b,"gdi %lu user %lu",GetGuiResources(GetCurrentProcess(),0),GetGuiResources(GetCurrentProcess(),1)); return b; }   /* soak: test mode, change every beat */
static int seen_[64],clock_n; static int order_[64];   /* when each built-in was last on, and the order in which they make room for guests */
static void hide_full(void){ if(IsWindowVisible(full)) ShowWindow(full,SW_HIDE); }
static void scene_on(const Scene *s,int beats){ if(cur==&guest_scene&&s!=cur) guest_stop(); if(s==&guest_scene&&guest_desk()){ act_end(); if(IsWindowVisible(full)){ hide_full(); Sleep(60); } } grab(); act_end(); inact=-1; cur=s; s->init(&cv); SetWindowPos(full,HWND_TOPMOST,0,0,SW,SH,SWP_SHOWWINDOW|SWP_NOACTIVATE); guest_raise(); ends=floor(M.beat)+(soak?1:beats); logf_("scene %s | live %d rms %.4f bpm %.1f conf %.2f %s",s==&guest_scene?guest_name:s->name,M.live,M.rms,M.bpm,M.conf,res()); }
static void act_on(int a){ if(cur==&guest_scene) guest_stop(); act_end(); cur=NULL; if(IsWindowVisible(full)){ hide_full(); Sleep(60); } inact=a; act_start(a); ends=floor(M.beat)+(soak?1:act_beats(a)); logf_("act %s | live %d rms %.4f bpm %.1f conf %.2f %s",act_name(a),M.live,M.rms,M.bpm,M.conf,res()); }
static void next(void){ static int turn; if(only>=0){ if(only<nacts) act_on(only); else scene_on(&scenes[only-nacts],scenes[only-nacts].beats); return; }
    /* a circle of all the built-ins; every guest visual takes the place of one of them */
    { int all=nacts+nscenes,g=guest_count(),i,k,n=0,c[64];
      if(g&&guest_new()&&guest_start(1)){ scene_on(&guest_scene,64); return; }
      if(!g){ if(turn++&1) i=nacts+draw_bag(1,nscenes); else i=draw_bag(0,nacts); }
      else { int b=all-(g*all+21)/22; if(b<0) b=0;   /* 22 guests fill it, whatever the number of built-ins */
        if(irnd(b+g)>=b&&!(g==1&&cur==&guest_scene)&&guest_start(0)){ scene_on(&guest_scene,48); return; }
        if(b<1){ if(guest_start(0)){ scene_on(&guest_scene,48); return; } b=1; }
        for(k=0;k<b;k++) c[n++]=order_[k];
        for(i=1;i<n;i++) for(k=i;k>0&&seen_[c[k]]<seen_[c[k-1]];k--){ int t=c[k];c[k]=c[k-1];c[k-1]=t; }   /* longest unseen first */
        i=c[irnd(n/2+1)]; }
      seen_[i]=++clock_n; if(i<nacts) act_on(i); else scene_on(&scenes[i-nacts],scenes[i-nacts].beats); } }
static void stop_all(void){ if(cur==&guest_scene) guest_stop(); act_end(); inact=-1; cur=NULL; hide_full(); }
static char ini[MAX_PATH+40];
/* buffers and detail for the current screen size; a VM window changes size whenever it likes */
static void fit(void){ HKEY k; DWORD mhz=0,z=4; int i=(SW+639)/640; if(i<2) i=2;
    if(!RegOpenKeyExA(HKEY_LOCAL_MACHINE,"HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0",0,KEY_READ,&k)){ RegQueryValueExA(k,"~MHz",NULL,NULL,(BYTE*)&mhz,&z); RegCloseKey(k); }
    if(mhz&&mhz<1800) i++;
    i=(int)GetPrivateProfileIntA("show","coarse",i,ini); logf_("screen %dx%d, cpu %lu MHz, detail 1/%d",SW,SH,mhz,i);
    if(keep) HeapFree(GetProcessHeap(),0,keep); keep=HeapAlloc(GetProcessHeap(),0,SW*SH*4); cv_free(&back); canvases(i); }
static void watch_size(void){ static int w,h; int nw=GetSystemMetrics(SM_CXSCREEN),nh=GetSystemMetrics(SM_CYSCREEN);
    if((nw!=SW||nh!=SH)&&nw==w&&nh==h&&nw>=320&&nh>=200){ stop_all(); SW=nw; SH=nh; fit(); desk_init(hinst); if(!paused) next(); }   /* same twice in a row: it has settled */
    w=nw; h=nh; }

static void sync_set(int on){ if(on){ if(since_listen) out_close(); since_listen=now(); paused=0; scene_on(&sync_scene,0); } else if(since_listen){ since_listen=0; next(); } }
static void lead_set(int ms){ char b[16]; if(ms<0)ms=0; if(ms>450)ms=450; M.lead=ms/1000.0f; sprintf(b,"%d",ms); WritePrivateProfileStringA("show","lead",b,ini); logf_("lead %d ms",ms); }
static void listen_set(int on){ if(on&&!since_listen){ out_open(); since_listen=now(); paused=0; scene_on(&listen_scene,0); logf_("listening test, sound link %s",nstate==2||now()-udata<2?"up":"DOWN"); } else if(!on&&since_listen){ since_listen=0; out_close(); next(); } }
static LRESULT CALLBACK mproc(HWND h,UINT m,WPARAM a,LPARAM l){
    switch(m){
    case WM_PAINT: ValidateRect(h,NULL); return 0;
    case WM_CLOSE: quit=1; return 0; case WM_QUERYENDSESSION: quit=1; return 1; case WM_ERASEBKGND: return 1;
    case WM_SETCURSOR: if(h==full){ SetCursor(NULL); return 1; } break;
    case WM_SYSCOMMAND: if((a&0xfff0)==SC_SCREENSAVE||(a&0xfff0)==SC_MONITORPOWER) return 0; break;
    case WM_HOTKEY: switch(a){ case 1: locked=!locked; logf_("locked %d",locked); break; case 2: countdown_test=countdown_test?0:1; break; case 3: an_tap(now()); logf_("tap %.1f",M.bpm); break; case 4: an_tap_clear(); break; case 5: locked=0; if(since_listen) listen_set(0); else if(!paused) next(); break; case 6: if(since_listen){ since_listen=0; out_close(); } paused=!paused; if(paused) stop_all(); else next(); break; case 7: quit=2; break; case 8: listen_set(!since_listen); break; case 9: case 10: lead_set((int)(M.lead*1000+0.5f)+(a==10?20:-20)); break; case 11: sync_set(cur!=&sync_scene); break; } return 0;
    }
    return DefWindowProcA(h,m,a,l);
}
static void shot(void){ /* the launcher or an ssh session asks by creating shot.req */
    HDC s; Cv c; BITMAPFILEHEADER f; BITMAPINFOHEADER b; FILE *o; int y; static uint8_t row[4096*3+4]; memset(&c,0,sizeof c); DeleteFileA(path("shot.req")); if(SW>4096||!cv_make(&c,SW,SH)) return;
    s=GetDC(NULL); BitBlt(c.dc,0,0,SW,SH,s,0,0,SRCCOPY|CAPTUREBLT); ReleaseDC(NULL,s); GdiFlush(); memset(&f,0,sizeof f); memset(&b,0,sizeof b); y=(SW*3+3)&~3; f.bfType=0x4D42; f.bfOffBits=54; f.bfSize=54+y*SH; b.biSize=40;b.biWidth=SW;b.biHeight=SH;b.biPlanes=1;b.biBitCount=24;
    if((o=fopen(path("shot.tmp"),"wb"))){ int i,x; fwrite(&f,14,1,o); fwrite(&b,40,1,o); for(i=SH-1;i>=0;i--){ for(x=0;x<SW;x++){ uint32_t p=c.px[i*SW+x]; row[x*3]=p&255;row[x*3+1]=p>>8&255;row[x*3+2]=p>>16&255; } fwrite(row,y,1,o); } fclose(o); DeleteFileA(path("shot.bmp")); MoveFileA(path("shot.tmp"),path("shot.bmp")); } cv_free(&c); }

int WINAPI WinMain(HINSTANCE hi,HINSTANCE p,LPSTR cmd,int sc){
    WNDCLASSA c; MSG m; double t0,t,chk=0,perf=0; char *s; int i,frames=0,slow=0; (void)p;(void)sc;
    hinst=hi; GetModuleFileNameA(NULL,dir,MAX_PATH); if((s=strrchr(dir,'\\'))) s[1]=0; SetUnhandledExceptionFilter(crash);
    CreateMutexA(NULL,TRUE,"XPPartyShow"); if(GetLastError()==ERROR_ALREADY_EXISTS) return 0;
    QueryPerformanceFrequency(&qf); timeBeginPeriod(1);
    SetPriorityClass(GetCurrentProcess(),BELOW_NORMAL_PRIORITY_CLASS);   /* Explorer must win the CPU, or the desktop behind our windows stays black */ SystemParametersInfo(SPI_SETFOREGROUNDLOCKTIMEOUT,0,NULL,0); SetThreadExecutionState(ES_CONTINUOUS|ES_DISPLAY_REQUIRED|ES_SYSTEM_REQUIRED);
    for(i=0;i<(int)(GetTickCount()&255);i++) frnd();
    strcpy(ini,path("show.ini")); GetPrivateProfileStringA("show","name",party,party,sizeof party-20,ini); wdev=(int)GetPrivateProfileIntA("show","device",-1,ini); soak=(int)GetPrivateProfileIntA("show","soak",0,ini);
    GetPrivateProfileStringA("show","ears","10.0.2.2:8012",ears,sizeof ears,ini); { WSADATA w; if(WSAStartup(MAKEWORD(2,2),&w)) ears[0]=0; }
    SW=GetSystemMetrics(SM_CXSCREEN); SH=GetSystemMetrics(SM_CYSCREEN); an_init(); M.lead=GetPrivateProfileIntA("show","lead",90,ini)/1000.0f; gfx_init(); desk_init(hi);
    memset(&c,0,sizeof c); c.lpfnWndProc=mproc; c.hInstance=hi; c.lpszClassName="XPPartyMain"; c.hCursor=NULL; RegisterClassA(&c);
    mainw=CreateWindowExA(WS_EX_TOOLWINDOW,"XPPartyMain","XP Party",WS_POPUP,0,0,1,1,NULL,NULL,hi,NULL);
    full=CreateWindowExA(WS_EX_TOPMOST|WS_EX_TOOLWINDOW,"XPPartyMain","XP Party screen",WS_POPUP,0,0,SW,SH,NULL,NULL,hi,NULL);
    RegisterHotKey(mainw,9,0,VK_F2);RegisterHotKey(mainw,10,0,VK_F3);RegisterHotKey(mainw,11,0,VK_F4);RegisterHotKey(mainw,1,0,VK_F6);RegisterHotKey(mainw,2,0,VK_F7);RegisterHotKey(mainw,3,0,VK_F8);RegisterHotKey(mainw,4,MOD_SHIFT,VK_F8);RegisterHotKey(mainw,5,0,VK_F9);RegisterHotKey(mainw,6,0,VK_F10);RegisterHotKey(mainw,8,0,VK_F11);RegisterHotKey(mainw,7,MOD_CONTROL|MOD_ALT,'Q');
    fit();
    for(i=0;i<(int)waveInGetNumDevs();i++){ WAVEINCAPSA w; if(!waveInGetDevCapsA(i,&w,sizeof w)) logf_("audio: device %d is %s",i,w.szPname); } if(!waveInGetNumDevs()) logf_("audio: no recording device, running on the built-in beat");
    audio_open(); SetCursorPos(SW-1,SH/2);
    if(cmd&&*cmd){ for(i=0;i<nacts;i++) if(!strcmp(cmd,act_name(i))) only=i; for(i=0;i<nscenes;i++) if(!strcmp(cmd,scenes[i].name)) only=nacts+i; if(!strcmp(cmd,"countdown")) countdown_test=1; }
    if(GetPrivateProfileIntA("show","bench",0,ini)){ int d,k; double a; for(d=2;d<=4;d++){ canvases(d); for(i=0;i<nscenes;i++){ grab(); scenes[i].init(&cv); a=now(); for(k=0;k<60;k++){ an_frame(0.033); scenes[i].draw(&cv,0.033f); limit(0.033f); } logf_("bench /%d %-9s %.2f ms",d,scenes[i].name,(now()-a)*1000/60); } } return 0; }
    for(i=0;i<nacts+nscenes;i++) order_[i]=i; for(i=nacts+nscenes-1;i>0;i--){ int k=irnd(i+1),v=order_[i]; order_[i]=order_[k]; order_[k]=v; }
    { char h[64]; GetPrivateProfileStringA("link","host","",h,sizeof h,ini); guest_init(h,(int)GetPrivateProfileIntA("link","port",8011,ini),dir); }
    t0=now(); next();
    while(!quit){
        float dt; int l,k=0; while(k++<200&&PeekMessage(&m,NULL,0,0,PM_REMOVE)){ TranslateMessage(&m); DispatchMessage(&m); }   /* capped: a flood of messages must not stop the picture */
        if(k>200){ static int said; if(said++<5) logf_("message flood: %04x for %p (main %p full %p)",m.message,m.hwnd,mainw,full); }
        t=now(); if(t-t0<(cur?0.0165:0.031)){ Sleep(1); audio_poll(); continue; } dt=(float)(t-t0); t0=t; if(dt>0.1f) dt=0.1f;
        audio_poll(); an_frame(dt);
        if(t>chk){ chk=t+0.5; watch_size(); if(GetFileAttributesA(path("shot.req"))!=INVALID_FILE_ATTRIBUTES) shot(); }
        if(order_lead>=0){ lead_set(order_lead); order_lead=-1; } if(order_sync>=0){ sync_set(order_sync); order_sync=-1; }
        if(since_listen&&t-since_listen>120) listen_set(0);
        if(probing==1){ probing=2; if(!since_listen){ since_listen=t; paused=0; scene_on(&listen_scene,0); } } else if(probing==2&&t-marked>5){ probing=0; listen_set(0); }
        mark_on=t-marked<0.15; guest_tick(t,!paused&&!since_listen&&countdown_left()==9999);
        if(!paused){
            l=countdown_left(); if(l!=9999){ if(cur!=&countdown_scene) scene_on(&countdown_scene,0); ends=M.beat+1; } else if(cur==&countdown_scene) next();
            else if(cur==&guest_scene&&guest_over()) next();
            else if((M.beat>=ends||(guest_new()&&cur!=&guest_scene&&M.beat>=ends-24&&M.beat-floor(M.beat/4)*4<0.2))&&!locked&&!since_listen) next();   /* a new request does not wait for the whole visual */
            if(cur){ double a=now(),e; cur->draw(&cv,dt); present(cur,dt); e=now()-a; perf+=e; if(++frames==60){ static int nl; perf/=60; if(nl++%4==0) logf_("%s: %.1f ms a frame",cur==&guest_scene?guest_name:cur->name,perf*1000); if(cur==&guest_scene){ if(perf>0.05) guest_slow(); slow=0; } else if(perf>0.036) slow++; else slow=0; if(slow>=2&&divi<6&&SW/(divi+1)>=240){ logf_("slow: %.0f ms a frame, going coarser",perf*1000); canvases(divi+1); if(cur!=&countdown_scene) next(); else cur->init(&cv); slow=0; } frames=0; perf=0; } }
            else if(inact>=0){ static double w; static int k; double a=now(),e; act_tick(dt); GdiFlush(); e=now()-a; w+=e;
                if(++k==90){ logf_("%s: %.1f ms a frame",act_name(inact),w/90*1000); k=0; w=0; }
                Sleep(e>0.040?40:(DWORD)(e*1000)+2); }   /* rest as long as we worked, so others can paint */
        }
    }
    stop_all(); guest_close(); audio_close(); out_close(); timeEndPeriod(1); logf_("quit %d",quit); return quit==2?42:0;   /* 42: a person quit, the launcher stops too */
}
