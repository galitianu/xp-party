/* What people send from their phones. A thread asks link/server.py every two seconds for
 * the QR code, the visuals now in the circle and new messages; the rest happens on the
 * main thread. Scripts run in script.c's sandbox. */
#include <winsock2.h>
#include "show.h"
#include "script.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define MG 32
#define MM 48
typedef struct { int id,left,len,plays,bad,here; DWORD got; int seen; WCHAR title[64],by[40]; char *lua; } Gv;
typedef struct { int id,here; WCHAR by[40],text[320]; } Ms;
static Gv g[MG]; static Ms ms[MM]; static int ng,nm,lastm,on_id,serial; static CRITICAL_SECTION cs;
static char host[64],dir_[MAX_PATH],bits[64*64]; static int port,qn,qrev,ended;
char guest_name[80]="guest";

static void wide(WCHAR *o,int n,const char *s,int len){ int k=MultiByteToWideChar(CP_UTF8,0,s,len,o,n-1); if(k<=0&&len>0) k=0; o[k]=0; }
/* ---- the thread ---- */
static char *fetch(const char *path,int *len){ SOCKET s=socket(AF_INET,SOCK_STREAM,0); struct sockaddr_in a; int n,k=0,cap=65536,tmo=4000; char h[1200],*b,*e; u_long nb=1; fd_set w; struct timeval tv={3,0}; if(s==INVALID_SOCKET) return NULL;
    memset(&a,0,sizeof a); a.sin_family=AF_INET; a.sin_port=htons((u_short)port); a.sin_addr.s_addr=inet_addr(host); ioctlsocket(s,FIONBIO,&nb); connect(s,(struct sockaddr*)&a,sizeof a); FD_ZERO(&w); FD_SET(s,&w); if(select(0,NULL,&w,NULL,&tv)!=1){ closesocket(s); return NULL; }
    nb=0; ioctlsocket(s,FIONBIO,&nb); setsockopt(s,SOL_SOCKET,SO_RCVTIMEO,(char*)&tmo,sizeof tmo); setsockopt(s,SOL_SOCKET,SO_SNDTIMEO,(char*)&tmo,sizeof tmo); n=sprintf(h,"GET %s HTTP/1.0\r\nHost: %s\r\n\r\n",path,host); if(send(s,h,n,0)!=n){ closesocket(s); return NULL; }
    b=malloc(cap+1); while(b&&(n=recv(s,b+k,cap-k,0))>0){ k+=n; if(k==cap){ char *q; if(cap>=4000000) break; q=realloc(b,(cap*=2)+1); if(!q){ free(b); b=NULL; break; } b=q; } } closesocket(s); if(!b) return NULL; b[k]=0;
    e=strstr(b,"\r\n\r\n"); if(k<12||strncmp(b+9,"200",3)||!e){ free(b); return NULL; } e+=4; *len=k-(int)(e-b); memmove(b,e,*len+1); return b; }
static void take(char *b,int len){ char *p=b,*end=b+len; int i,ok=0; if(len<2||memcmp(end-2,"E\n",2)) return;   /* cut short: wait for the next one */
    EnterCriticalSection(&cs); for(i=0;i<ng;i++) g[i].here=0; for(i=0;i<nm;i++) ms[i].here=0;
    while(p<end){ int id,l,a,c,d; char *nl=memchr(p,'\n',end-p); if(!nl) break; *nl=0;
        if(*p=='E'){ ok=1; break; }
        else if(sscanf(p,"Q %d",&a)==1){ p=nl+1; if(a<21||a>64||end-p<a*a) break; if(a!=qn||memcmp(bits,p,a*a)){ memcpy(bits,p,a*a); qn=a; qrev++; } p+=a*a+1; }
        else if(sscanf(p,"V %d %d %d %d %d",&id,&l,&a,&c,&d)==5){ p=nl+1; if(a<0||c<0||d<0||d>65536||end-p<(long)a+c+d) break; for(i=0;i<ng&&g[i].id!=id;i++);
            if(i==ng&&d&&ng<MG){ Gv *q=&g[ng]; memset(q,0,sizeof *q); q->lua=malloc(d); if(q->lua){ memcpy(q->lua,p+a+c,d); q->len=d; q->id=id; wide(q->title,64,p,a); wide(q->by,40,p+a,c); ng++; } else i=MG; }
            if(i<ng){ g[i].here=1; g[i].left=l; g[i].got=GetTickCount(); } p+=a+c+d+1; }
        else if(sscanf(p,"M %d %d %d",&id,&a,&c)==3){ p=nl+1; if(a<0||c<0||end-p<(long)a+c) break; for(i=0;i<nm&&ms[i].id!=id;i++); if(i==nm&&id>lastm&&nm<MM){ memset(&ms[nm],0,sizeof *ms); ms[nm].id=id; wide(ms[nm].by,40,p,a); wide(ms[nm].text,320,p+a,c); nm++; } if(i<nm) ms[i].here=1; p+=a+c+1; }
        else break; }
    if(ok){ for(i=0;i<ng;) if(!g[i].here){ free(g[i].lua); g[i]=g[--ng]; } else i++; for(i=0;i<nm;) if(!ms[i].here){ memmove(ms+i,ms+i+1,(nm-i-1)*sizeof *ms); nm--; } else i++; }
    LeaveCriticalSection(&cs); }
static DWORD WINAPI run(LPVOID u){ int up=-1; (void)u; while(!ended){ char q[1100],*b; int i,n,len; EnterCriticalSection(&cs); n=sprintf(q,"/guest?now=%d&m=%d&v=",on_id,lastm); for(i=0;i<ng;i++) n+=sprintf(q+n,"%d,",g[i].id); n+=sprintf(q+n,"&bad="); for(i=0;i<ng;i++) if(g[i].bad) n+=sprintf(q+n,"%d,",g[i].id); LeaveCriticalSection(&cs);
    b=fetch(q,&len); if((b!=NULL)!=up){ up=b!=NULL; logf_(up?"requests: connected":"requests: no answer, carrying on without"); } if(b){ take(b,len); free(b); } Sleep(2000); } return 0; }

/* ---- the circle ---- */
static int alive(const Gv *q){ return !q->bad&&(int)((GetTickCount()-q->got)/1000)<q->left; }
int guest_count(void){ int i,n=0; EnterCriticalSection(&cs); for(i=0;i<ng;i++) n+=alive(&g[i]); LeaveCriticalSection(&cs); return n; }
int guest_new(void){ int i,n=0; EnterCriticalSection(&cs); for(i=0;i<ng;i++) n|=alive(&g[i])&&!g[i].plays; LeaveCriticalSection(&cs); return n; }
static const char *mark(void){ static char p[MAX_PATH+20]; sprintf(p,"%sguest.now",dir_); return p; }
static int wants; int guest_desk(void){ return wants; }
static WCHAR bal[2][100]; static double balt=-99; static double tnow; static int isnew;
int guest_start(int fresh){ int tries; for(tries=0;tries<4;tries++){ int i,k=-1,r=0; EnterCriticalSection(&cs); for(i=0;i<ng;i++) if(alive(&g[i])&&(!fresh||!g[i].plays)&&(k<0||(fresh?g[i].id<g[k].id:g[i].seen<g[k].seen))) k=i;
    if(k>=0){ Gv *q=&g[k]; FILE *f; r=vis_load(q->lua,q->len); q->seen=++serial; isnew=!q->plays; q->plays++; if(!r){ q->bad=1; logf_("guest %d refused: %s",q->id,vis_err); }
        else { char *z=malloc(q->len+1); wants=0; if(z){ memcpy(z,q->lua,q->len); z[q->len]=0; wants=strstr(z,"desk")!=NULL; free(z); } on_id=q->id; sprintf(guest_name,"guest %d",q->id); lstrcpynW(bal[0],q->title[0]?q->title:L"A guest's visual",64); if(q->by[0]){ lstrcpyW(bal[1],L"requested by "); lstrcatW(bal[1],q->by); } else lstrcpyW(bal[1],L"requested by a guest"); balt=tnow;
            if((f=fopen(mark(),"w"))){ fprintf(f,"%d",q->id); fclose(f); } } }   /* if this script takes the show down with it, the next start knows which one it was */
    LeaveCriticalSection(&cs); if(k<0) return 0; if(r) return 1; } return 0; }
static void spoil(const char *why){ int i; EnterCriticalSection(&cs); for(i=0;i<ng;i++) if(g[i].id==on_id){ g[i].bad=1; logf_("guest %d taken out: %s",on_id,why); } LeaveCriticalSection(&cs); }
void guest_slow(void){ static int id,n; if(id!=on_id){ id=on_id; n=0; } if(++n>=2) spoil("too slow"); }
int guest_over(void){ int i,r=1; EnterCriticalSection(&cs); for(i=0;i<ng;i++) if(g[i].id==on_id) r=!alive(&g[i]); LeaveCriticalSection(&cs); return r; }
void guest_stop(void){ vis_close(); on_id=0; balt=-99; DeleteFileA(mark()); }
static void gs_init(Cv *c){ vis_desk(desk.px,desk.w,desk.h); memset(c->px,0,c->w*c->h*4); }
static void gs_draw(Cv *c,float dt){ vis_desk(desk.px,desk.w,desk.h); if(!guest_over()&&!vis_draw(c->px,c->w,c->h,dt)) spoil(vis_err); }
const Scene guest_scene={"guest",gs_init,gs_draw,NULL,48};

/* ---- the windows on top of everything ---- */
enum { P_QR,P_BAL,P_MSG };
typedef struct { HWND h; int kind,id,ic; double born; float x,y; int w,hh; WCHAR text[320]; } Pw;
static Pw pw[5]; static HFONT big,bold; static int px_; static double bigt; static float grow; static int shown_rev=-1;
static LRESULT CALLBACK pproc(HWND h,UINT m,WPARAM a,LPARAM l){ Pw *w=(Pw*)GetWindowLongPtr(h,GWLP_USERDATA); switch(m){
    case WM_MOUSEACTIVATE: return MA_NOACTIVATE; case WM_ERASEBKGND: return 1; case WM_CLOSE: return 0;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize.x=60; ((MINMAXINFO*)l)->ptMinTrackSize.y=20; ((MINMAXINFO*)l)->ptMaxTrackSize.y=SH*2; return 0;
    case WM_PAINT: { PAINTSTRUCT p; RECT r,q; HDC sc=BeginPaint(h,&p),dc; HBITMAP bm; HGDIOBJ o; GetClientRect(h,&r); if(!w||r.right<1||r.bottom<1){ EndPaint(h,&p); return 0; } dc=CreateCompatibleDC(sc); bm=CreateCompatibleBitmap(sc,r.right,r.bottom); o=SelectObject(dc,bm); SetBkMode(dc,TRANSPARENT); SetTextColor(dc,0);
        if(w->kind==P_QR){ int n,i,j,z,x0,y0; HBRUSH k=GetStockObject(BLACK_BRUSH); FillRect(dc,&r,GetStockObject(WHITE_BRUSH)); EnterCriticalSection(&cs); n=qn; z=n?(r.right<r.bottom?r.right:r.bottom)/(n+6):0; x0=(r.right-z*n)/2; y0=(r.bottom-z*n)/2; for(j=0;j<n;j++) for(i=0;i<n;i++) if(bits[j*n+i]=='1'){ q.left=x0+i*z;q.top=y0+j*z;q.right=q.left+z;q.bottom=q.top+z; FillRect(dc,&q,k); } LeaveCriticalSection(&cs); }
        else if(w->kind==P_BAL){ HBRUSH y=CreateSolidBrush(RGB(255,255,225)); HGDIOBJ f=SelectObject(dc,bold),ob=SelectObject(dc,y),op=SelectObject(dc,GetStockObject(BLACK_PEN)); RoundRect(dc,0,0,r.right-1,r.bottom-1,px_,px_); SelectObject(dc,op); SelectObject(dc,ob); DeleteObject(y); DrawIconEx(dc,px_*2/3,px_*2/3,LoadIcon(NULL,IDI_INFORMATION),px_*5/4,px_*5/4,0,NULL,DI_NORMAL); q.left=px_*5/2;q.top=px_*2/3;q.right=r.right-px_/2;q.bottom=r.bottom; DrawTextW(dc,bal[0],-1,&q,DT_NOPREFIX|DT_SINGLELINE|DT_END_ELLIPSIS); SelectObject(dc,big); q.left=px_*2/3; q.top=px_*9/4; DrawTextW(dc,bal[1],-1,&q,DT_NOPREFIX|DT_SINGLELINE|DT_END_ELLIPSIS); SelectObject(dc,f); }
        else { HBRUSH y=CreateSolidBrush(RGB(236,233,216)); HGDIOBJ f=SelectObject(dc,big); int ic=px_*2; FillRect(dc,&r,y); DeleteObject(y); DrawIconEx(dc,px_,px_,LoadIcon(NULL,w->ic==0?IDI_INFORMATION:w->ic==1?IDI_WARNING:IDI_ERROR),ic,ic,0,NULL,DI_NORMAL); q.left=px_*4;q.top=px_;q.right=r.right-px_;q.bottom=r.bottom; DrawTextW(dc,w->text,-1,&q,DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL); SelectObject(dc,f); }
        BitBlt(sc,0,0,r.right,r.bottom,dc,0,0,SRCCOPY); SelectObject(dc,o); DeleteObject(bm); DeleteDC(dc); EndPaint(h,&p); return 0; }
    } return DefWindowProcW(h,m,a,l); }
static void kill(Pw *w){ HWND h=w->h; w->h=NULL; if(h){ SetWindowLongPtr(h,GWLP_USERDATA,0); DestroyWindow(h); } }
static void make(Pw *w,int kind,const WCHAR *title,int x,int y,int cw,int ch){ DWORD st=kind==P_BAL?WS_POPUP:WS_POPUP|WS_CAPTION|WS_SYSMENU,ex=WS_EX_TOPMOST|WS_EX_TOOLWINDOW*(kind==P_BAL)|0x08000000/*NOACTIVATE*/; RECT r={0,0,cw,ch}; if(kind==P_MSG) ex|=WS_EX_DLGMODALFRAME; AdjustWindowRectEx(&r,st,0,ex); w->kind=kind; w->x=(float)x; w->y=(float)y; w->w=r.right-r.left; w->hh=r.bottom-r.top; w->born=tnow;
    w->h=CreateWindowExW(ex,L"XPPartyPop",title,st|WS_CLIPCHILDREN,x,y,w->w,w->hh,NULL,NULL,hinst,NULL); if(!w->h) return; SetWindowLongPtr(w->h,GWLP_USERDATA,(LONG_PTR)w); if(kind==P_BAL) SetWindowRgn(w->h,CreateRoundRectRgn(0,0,w->w,w->hh,px_,px_),FALSE); SetWindowPos(w->h,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE|SWP_SHOWWINDOW); }
static void qr(int z,int *cw){ *cw=z*(qn+6); }
static void message(Pw *w,const Ms *m){ HDC dc=GetDC(NULL); HGDIOBJ f=SelectObject(dc,big); RECT r={0,0,SW*32/100,0}; WCHAR t[80]=L"Message from "; int cw,ch,x,y,bw=px_*4,bh=px_*3/2; HWND b; static const WCHAR *an[]={L"Windows Messenger",L"Incoming message",L"New message"}; lstrcpynW(w->text,m->text,320); DrawTextW(dc,w->text,-1,&r,DT_CALCRECT|DT_WORDBREAK|DT_NOPREFIX|DT_EDITCONTROL); SelectObject(dc,f); ReleaseDC(NULL,dc); if(r.right<px_*9) r.right=px_*9; if(r.bottom<px_*2) r.bottom=px_*2; if(r.bottom>SH/2) r.bottom=SH/2;
    cw=r.right+px_*5; ch=r.bottom+px_*3+bh; if(m->by[0]) lstrcatW(t,m->by); else lstrcpyW(t,an[irnd(3)]); x=SW/16+irnd(SW*7/10-cw>0?SW*7/10-cw:1); y=SH/12+irnd(SH*7/10-ch>0?SH*7/10-ch:1); w->ic=irnd(4)%3; w->id=m->id; make(w,P_MSG,t,x,y,cw,ch);
    if(w->h&&(b=CreateWindowExW(0,L"BUTTON",L"OK",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,(cw-bw)/2,ch-bh-px_*3/4,bw,bh,w->h,NULL,hinst,NULL))) SendMessage(b,WM_SETFONT,(WPARAM)big,0); }
void guest_raise(void){ int i; for(i=4;i>=0;i--) if(pw[i].h) SetWindowPos(pw[i].h,HWND_TOPMOST,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE); }
/* the QR code sits in the corner, and every five minutes it comes to the middle for 15 s */
void guest_tick(double t,int vis){ static double lt; static int sw,sh; int i,z,cw; float want,dt=(float)(t-lt); lt=tnow=t; if(dt>0.1f) dt=0.1f; if(!host[0]) return;
    if(sw!=SW||sh!=SH){ sw=SW; sh=SH; for(i=0;i<5;i++) kill(&pw[i]); px_=SH/36; if(px_<14) px_=14; if(big) DeleteObject(big); if(bold) DeleteObject(bold); big=CreateFontW(-px_,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Tahoma"); bold=CreateFontW(-px_,0,0,0,700,0,0,0,DEFAULT_CHARSET,0,0,0,0,L"Tahoma"); }
    if(!vis||!qn){ for(i=0;i<5;i++) kill(&pw[i]); grow=0; bigt=t+20; return; }
    if(t>bigt+15) bigt=t+285; want=t>=bigt&&t<bigt+15;
    { float o=grow; int small_=SH*21/100/(qn+6),large=SH*74/100/(qn+6),x,y; if(small_<2) small_=2; if(large<4) large=4; grow+=(want-grow)*(1-(float)exp(-9*dt)); if(fabsf(want-grow)<0.004f) grow=want;
      if(shown_rev!=qrev){ shown_rev=qrev; if(pw[0].h) InvalidateRect(pw[0].h,NULL,FALSE); }
      if(!pw[0].h||o!=grow){ RECT wa,r; int W,H; z=(int)(small_+(large-small_)*grow+0.5f); qr(z,&cw); r.left=r.top=0; r.right=r.bottom=cw; AdjustWindowRectEx(&r,WS_POPUP|WS_CAPTION|WS_SYSMENU,0,WS_EX_TOPMOST); W=r.right-r.left; H=r.bottom-r.top; if(!SystemParametersInfo(SPI_GETWORKAREA,0,&wa,0)){ wa.left=wa.top=0; wa.right=SW; wa.bottom=SH; }
        x=(int)((wa.right-W-SW/100)*(1-grow)+(SW-W)/2*grow); y=(int)((wa.bottom-H-SW/100)*(1-grow)+(SH-H)/2*grow); if(!pw[0].h) make(&pw[0],P_QR,L"Scan to change me",x,y,cw,cw); if(pw[0].h){ SetWindowPos(pw[0].h,HWND_TOPMOST,x,y,W,H,SWP_NOACTIVATE); pw[0].x=(float)x; pw[0].y=(float)y; InvalidateRect(pw[0].h,NULL,FALSE); } } }
    if(pw[1].h&&(t-balt>9||pw[1].born<balt)) kill(&pw[1]);
    if(!pw[1].h&&t-balt<8.9){ HDC dc=GetDC(NULL); HGDIOBJ f=SelectObject(dc,bold); SIZE a,b; int w,h=px_*15/4; RECT q; GetTextExtentPoint32W(dc,bal[0],lstrlenW(bal[0]),&a); SelectObject(dc,big); GetTextExtentPoint32W(dc,bal[1],lstrlenW(bal[1]),&b); SelectObject(dc,f); ReleaseDC(NULL,dc); w=a.cx+px_*7/2; if(b.cx+px_*3/2>w) w=b.cx+px_*3/2; if(w>SW/2) w=SW/2; GetWindowRect(pw[0].h,&q); i=q.top-h-px_/2; if(grow>0.01f) i=SH-h-SH/12; make(&pw[1],P_BAL,L"",SW-SW/100-w,i,w,h); }
    for(i=2;i<5;i++) if(pw[i].h){ int k,here=t-pw[i].born<4; EnterCriticalSection(&cs); for(k=0;k<nm;k++) here|=ms[k].id==pw[i].id; LeaveCriticalSection(&cs); if(!here||t-pw[i].born>12) kill(&pw[i]); else { float a=M.live?M.bass:0; SetWindowPos(pw[i].h,NULL,(int)pw[i].x,(int)(pw[i].y-a*SH/90),0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE); } }
    { static double next_; Ms m; int k=0; for(i=2;i<5&&pw[i].h;i++); if(i<5&&t>next_&&!want){ EnterCriticalSection(&cs); for(k=0;k<nm&&ms[k].id<=lastm;k++); if(k<nm){ m=ms[k]; lastm=m.id; k=-1; } LeaveCriticalSection(&cs); if(k<0){ message(&pw[i],&m); logf_("message %d on screen",m.id); next_=t+1.5; } } } }

void guest_init(const char *h,int p,const char *dir){ WNDCLASSW c; FILE *f; int i,j,k; static uint32_t a[1024]; Cv v; lstrcpynA(host,h,sizeof host); port=p; strcpy(dir_,dir); InitializeCriticalSection(&cs); memset(&c,0,sizeof c); c.lpfnWndProc=pproc; c.hInstance=hinst; c.lpszClassName=L"XPPartyPop"; c.hCursor=LoadCursor(NULL,IDC_ARROW); c.hIcon=LoadIcon(NULL,IDI_APPLICATION); RegisterClassW(&c);
    /* icons with their transparency: once on black, once on white */
    if(cv_make(&v,32,32)){ for(i=0;i<nicons&&i<24;i++){ static uint32_t b[1024]; for(k=0;k<2;k++){ for(j=0;j<1024;j++) v.px[j]=k?0xffffff:0; DrawIconEx(v.dc,0,0,icons[i],32,32,0,NULL,DI_NORMAL); GdiFlush(); for(j=0;j<1024;j++) if(!k) b[j]=v.px[j]&0xffffff; else a[j]=b[j]|((uint32_t)(255-((v.px[j]>>8&255)-(b[j]>>8&255)))<<24); } vis_icon(i,a); } cv_free(&v); }
    if(!host[0]) return; if((f=fopen(mark(),"r"))){ if(fscanf(f,"%d",&i)==1){ memset(&g[0],0,sizeof *g); g[0].id=i; g[0].bad=1; g[0].here=1; ng=1; logf_("guest %d was on when the show went down: left out",i); } fclose(f); DeleteFileA(mark()); }
    CloseHandle(CreateThread(NULL,0,run,NULL,0,NULL)); }
void guest_close(void){ int i; ended=1; for(i=0;i<5;i++) kill(&pw[i]); }
