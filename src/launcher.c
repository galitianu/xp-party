/* Lives in the Startup folder. Keeps show.exe running on the visible desktop and
 * swaps in show.new.exe when it appears. Files beside it: stop.txt pauses it.
 * A second thread talks plain HTTP to link/server.py on the home network: it
 * fetches new builds, returns logs and screenshots, and sets the clock. It
 * knows a fixed list of commands; it cannot be asked to run anything else. */
#define _WIN32_WINNT 0x0501
#include <winsock2.h>
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>
static char dir[MAX_PATH]; static DWORD mainthread; static volatile LONG bounce; static const char *P(const char *n){ static char bb[2][4][MAX_PATH+40]; static int ii[2]; int t=GetCurrentThreadId()!=mainthread, i=ii[t]=(ii[t]+1)&3; sprintf(bb[t][i],"%s%s",dir,n); return bb[t][i]; }
static int have(const char *n){ return GetFileAttributesA(P(n))!=INVALID_FILE_ATTRIBUTES; }
static void lg(const char *f,...){ SYSTEMTIME t; va_list a; FILE *o=fopen(P("launcher.log"),"a"); if(!o) return; GetLocalTime(&t); fprintf(o,"%02d:%02d:%02d ",t.wHour,t.wMinute,t.wSecond); va_start(a,f); vfprintf(o,f,a); va_end(a); fputc('\n',o); fclose(o); }
static HANDLE pr; static DWORD born;
static void start(void){ STARTUPINFOA s; PROCESS_INFORMATION p; memset(&s,0,sizeof s); s.cb=sizeof s; if(!CreateProcessA(P("show.exe"),NULL,NULL,NULL,FALSE,0,NULL,dir,&s,&p)){ lg("cannot start show.exe, error %lu",GetLastError()); Sleep(3000); return; } CloseHandle(p.hThread); pr=p.hProcess; born=GetTickCount(); lg("started"); }
static void stop(void){ HWND h; if(!pr) return; h=FindWindowA("XPPartyMain","XP Party"); if(h) PostMessageA(h,WM_CLOSE,0,0); if(!h||WaitForSingleObject(pr,4000)!=WAIT_OBJECT_0){ TerminateProcess(pr,9); WaitForSingleObject(pr,2000); lg("had to kill it"); } CloseHandle(pr); pr=NULL; }
/* ---- the link ---- */
static char host[64]; static int port, setclock;
/* one HTTP request; returns the body length or -1, body in *out (caller frees) */
static int http(const char *verb,const char *path,const void *body,int blen,char **out,int max){
    SOCKET s=socket(AF_INET,SOCK_STREAM,0); struct sockaddr_in a; int tmo=5000,n,len=0; char h[300],*b,*e; u_long nb=1; fd_set w; struct timeval tv={3,0};
    if(out) *out=NULL; if(s==INVALID_SOCKET) return -1;
    memset(&a,0,sizeof a); a.sin_family=AF_INET; a.sin_port=htons((u_short)port); a.sin_addr.s_addr=inet_addr(host);
    ioctlsocket(s,FIONBIO,&nb); connect(s,(struct sockaddr*)&a,sizeof a); FD_ZERO(&w); FD_SET(s,&w);
    if(select(0,NULL,&w,NULL,&tv)!=1){ closesocket(s); return -1; }
    nb=0; ioctlsocket(s,FIONBIO,&nb); setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&tmo,sizeof tmo); setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(char*)&tmo,sizeof tmo);
    n=sprintf(h,"%s %s HTTP/1.0\r\nHost: %s\r\nContent-Length: %d\r\n\r\n",verb,path,host,blen);
    if(send(s,h,n,0)!=n){ closesocket(s); return -1; }
    { const char *q=body; while(blen>0){ n=send(s,q,blen>16384?16384:blen,0); if(n<=0){ closesocket(s); return -1; } q+=n; blen-=n; } }
    b=malloc(max+1); if(!b){ closesocket(s); return -1; }
    while(len<max&&(n=recv(s,b+len,max-len,0))>0) len+=n;
    closesocket(s); b[len]=0; e=strstr(b,"\r\n\r\n");
    if(len<12||strncmp(b+9,"200",3)||!e){ free(b); return -1; }
    e+=4; len-=(int)(e-b); if(out){ memmove(b,e,len+1); *out=b; } else free(b); return len;
}
static char *slurp(const char *n,long tail,int *len){ FILE *f=fopen(P(n),"rb"); long z; char *b; *len=0; if(!f) return NULL; fseek(f,0,SEEK_END); z=ftell(f); if(tail&&z>tail){ fseek(f,-tail,SEEK_END); z=tail; } else fseek(f,0,SEEK_SET); b=malloc(z+1); if(b){ *len=(int)fread(b,1,z,f); b[*len]=0; } fclose(f); return b; }
static unsigned crc(const char *d,int n){ unsigned c=~0u; int k; while(n--){ c^=(unsigned char)*d++; for(k=0;k<8;k++) c=c&1?(c>>1)^0xEDB88320u:c>>1; } return ~c; }
static void fetch(unsigned want,int size){
    static unsigned known; char *b; int n; FILE *f;
    if(!known){ b=slurp("build.txt",0,&n); if(b){ known=strtoul(b,NULL,16); free(b); } else if((b=slurp("show.exe",0,&n))){ known=crc(b,n); free(b); } }
    if(want==known||size<=0||size>8000000) return;
    n=http("GET","/show.exe",NULL,0,&b,size+4096); if(n<0) return;
    if(n!=size||crc(b,n)!=want){ lg("link: build arrived damaged (%d of %d bytes), trying again",n,size); free(b); return; }
    f=fopen(P("show.up"),"wb"); if(f){ n=(int)fwrite(b,1,size,f); if(fclose(f)==0&&n==size){ DeleteFileA(P("show.new.exe")); if(MoveFileA(P("show.up"),P("show.new.exe"))){ known=want; if((f=fopen(P("build.txt"),"w"))){ fprintf(f,"%08x",want); fclose(f); } lg("link: fetched build %08x",want); } } } free(b);
}
static void clock_(const SYSTEMTIME *w){ SYSTEMTIME t; FILETIME a,b; LARGE_INTEGER x,y; static int said; GetLocalTime(&t); SystemTimeToFileTime(&t,&a); if(!SystemTimeToFileTime(w,&b)) return; x.LowPart=a.dwLowDateTime;x.HighPart=a.dwHighDateTime;y.LowPart=b.dwLowDateTime;y.HighPart=b.dwHighDateTime;
    x.QuadPart-=y.QuadPart; if(x.QuadPart<0) x.QuadPart=-x.QuadPart; if(x.QuadPart<20000000) return;
    if(SetLocalTime(w)){ SetLocalTime(w); lg("link: clock was %ld s off, now set",(long)(x.QuadPart/10000000)); } else if(!said++) lg("link: may not set the clock, error %lu",GetLastError()); }
static void order(const char *c){ HWND h=FindWindowA("XPPartyMain","XP Party"); int k; lg("link: %s",c);
    if(!strcmp(c,"shot")){ FILE *f; DeleteFileA(P("shot.bmp")); if((f=fopen(P("shot.req"),"w"))) fclose(f); }
    else if(!strcmp(c,"stop")){ FILE *f=fopen(P("stop.txt"),"w"); if(f) fclose(f); }
    else if(!strcmp(c,"go")) DeleteFileA(P("stop.txt"));
    else if(!strcmp(c,"restart")) InterlockedExchange(&bounce,1);
    else if(sscanf(c,"key %d",&k)==1&&k>=1&&k<=6&&h) PostMessageA(h,WM_HOTKEY,k,0); }
static DWORD WINAPI link_(LPVOID u){ WSADATA wd; int tick=0,up=-1; unsigned last=0; int seen=0; (void)u; WSAStartup(MAKEWORD(2,2),&wd);
    for(;;Sleep(2000),tick++){ char *b,*q; int n=http("GET","/state",NULL,0,&b,4096),l1,l2; unsigned c,id; int z; SYSTEMTIME t; char cmd[40];
        if((n>=0)!=up){ up=n>=0; lg(up?"link: connected to %s:%d":"link: no answer from %s:%d",host,port); } if(n<0) continue;
        memset(&t,0,sizeof t);
        if(setclock&&(q=strstr(b,"time "))&&sscanf(q,"time %hu %hu %hu %hu %hu %hu",&t.wYear,&t.wMonth,&t.wDay,&t.wHour,&t.wMinute,&t.wSecond)==6&&t.wYear>2025) clock_(&t);
        if((q=strstr(b,"want "))&&sscanf(q,"want %u %39[a-z0-9 ]",&id,cmd)==2){ if(seen&&id!=last) order(cmd); last=id; } seen=1;
        if((q=strstr(b,"build "))&&sscanf(q,"build %x %d",&c,&z)==2) fetch(c,z);
        free(b);
        if(have("shot.bmp")&&(b=slurp("shot.bmp",0,&n))){ if(http("POST","/shot",b,n,NULL,4096)>=0) DeleteFileA(P("shot.bmp")); free(b); }
        if(tick%5==0){ char *a=slurp("show.log",8000,&l1),*d=slurp("launcher.log",4000,&l2),*m=malloc(l1+l2+64); if(m){ n=sprintf(m,"== show\n"); if(a){ memcpy(m+n,a,l1); n+=l1; } n+=sprintf(m+n,"== launcher\n"); if(d){ memcpy(m+n,d,l2); n+=l2; } http("POST","/report",m,n,NULL,4096); free(m); } free(a); free(d); }
    }
    return 0; }

int WINAPI WinMain(HINSTANCE a,HINSTANCE b,LPSTR c,int d){
    char *s; int fast=0,hung=0,fresh=0; DWORD r,code; (void)a;(void)b;(void)c;(void)d; mainthread=GetCurrentThreadId();
    GetModuleFileNameA(NULL,dir,MAX_PATH); if((s=strrchr(dir,'\\'))) s[1]=0; SetCurrentDirectoryA(dir);
    CreateMutexA(NULL,TRUE,"XPPartyLauncher"); if(GetLastError()==ERROR_ALREADY_EXISTS) return 0;
    SetErrorMode(SEM_FAILCRITICALERRORS|SEM_NOGPFAULTERRORBOX|SEM_NOOPENFILEERRORBOX); lg("launcher up");
    GetPrivateProfileStringA("link","host","",host,sizeof host,P("show.ini")); port=GetPrivateProfileIntA("link","port",8011,P("show.ini")); setclock=GetPrivateProfileIntA("link","clock",1,P("show.ini"));
    if(host[0]) CloseHandle(CreateThread(NULL,0,link_,NULL,0,NULL));
    for(;;){
        if(have("show.new.exe")){ stop(); DeleteFileA(P("show.prev.exe")); MoveFileA(P("show.exe"),P("show.prev.exe")); if(MoveFileA(P("show.new.exe"),P("show.exe"))) lg("new build in place"); else { lg("cannot swap builds, error %lu",GetLastError()); MoveFileA(P("show.prev.exe"),P("show.exe")); Sleep(3000); } fast=0; fresh=1; }
        if(have("stop.txt")){ if(pr){ stop(); lg("stopped by stop.txt"); } Sleep(1000); continue; }
        if(InterlockedExchange(&bounce,0)&&pr) stop();
        if(!pr){ start(); hung=0; if(!pr) continue; }
        r=WaitForSingleObject(pr,1000);
        if(r==WAIT_OBJECT_0){ GetExitCodeProcess(pr,&code); CloseHandle(pr); pr=NULL; lg("show ended with %lu after %lu s",code,(GetTickCount()-born)/1000); if(code==42) return 0;
            if(GetTickCount()-born<20000) fast++; else fast=0;
            if(fast>=3&&fresh&&have("show.prev.exe")){ lg("new build keeps dying, back to the previous one"); DeleteFileA(P("show.bad.exe")); MoveFileA(P("show.exe"),P("show.bad.exe")); MoveFileA(P("show.prev.exe"),P("show.exe")); fresh=0; fast=0; }
            Sleep(fast>5?10000:700);
        } else { HWND h=FindWindowA("XPPartyMain","XP Party"); DWORD_PTR x; if(h&&!SendMessageTimeoutA(h,WM_NULL,0,0,SMTO_ABORTIFHUNG,3000,&x)) hung++; else hung=0; if(hung>=3){ lg("not responding"); stop(); } }
    }
}
