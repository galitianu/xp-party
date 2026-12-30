/* The desktop acts: real top-level windows on the real XP desktop, so they get
 * the machine's own title bars and taskbar buttons. They only look like
 * Notepad, Explorer and friends; nothing here touches a file. */
#include "show.h"
#include <commctrl.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PI 3.14159265f
#define MAXW 40
enum { K_NOTE,K_ERR,K_PLAYER,K_COMP,K_DEFRAG,K_CMD,K_COPY,K_PAINT,K_SYS,K_BAND };
typedef struct { HWND h,c1; int kind,seed,cx,cy; float x,y,vx,vy,t; Cv cv,tmp; const char *text; int pos; char title[80]; } W;
static W ws[MAXW]; static int act; static float at; static int lb,l2,l4,step; static HFONT ui,mono; static int fpx;
static char cpu[100],osname[100],ram[40];

static const char *errs[]={
    "The bass has performed an illegal operation and will not be shut down.",
    "Not enough memory to remember last night.",
    "Cannot delete 2026: It is being used by another person or program.",
    "Kick drum not found. Insert disk and press OK.",
    "Your neighbours have detected new hardware.",
    "Are you sure you want to send the DJ to the Recycle Bin?",
    "Drink.exe has encountered a problem and needs a refill.",
    "Windows cannot find 'sleep'. Make sure you typed the name correctly.",
    "The dancefloor is running low on disk space.",
    "An unexpected drop has occurred at 0x00000909.",
    "This program is not responding. It is dancing.",
    "Task failed successfully.",
};
static const char *titles[]={"Error","explorer.exe","winlogon.exe","techno.exe - Application Error","basement.dll","System32","Windows"};
static const char *notes[]={
    "hello basement\r\n\r\ni am a real computer from the early 2000s\r\nmy fan is louder than your phone\r\n\r\nplease keep dancing, i can feel it in my hard disk",
    "TODO before midnight\r\n\r\n[x] boot\r\n[x] find the sound card driver\r\n[x] bass\r\n[ ] more bass\r\n[ ] defragment the dancefloor\r\n[ ] shut down 2026",
    "dear diary\r\n\r\nthey turned me on again.\r\ni thought it was for a tax return.\r\nit was for techno.\r\n\r\nbest day since service pack 2",
    "   ____________\r\n  /            \\\r\n |  UNTZ UNTZ   |\r\n |  UNTZ UNTZ   |\r\n  \\____________/\r\n\r\nC:\\> play louder",
};
static const char *cmds="Microsoft Windows XP [Version 5.1.2600]\n(C) Copyright 1985-2001 Microsoft Corp.\n\nC:\\Basement>ping dancefloor\n\nReply from dancefloor: bytes=32 time<1ms\nReply from dancefloor: bytes=32 time<1ms\nReply from dancefloor: bytes=909 time=late\n\nC:\\Basement>net start techno\nThe Techno service is starting....\nThe Techno service was started successfully.\n\nC:\\Basement>del 2026 /f /q\n\nC:\\Basement>tree /f\nC:.\n+---kicks\n+---hats\n|       open.wav\n|       closed.wav\n+---acid\n        303.dll\n\nC:\\Basement>shutdown -a\nUnable to abort the party.\n\nC:\\Basement>";

static uint32_t bandcol(int i){ static const uint32_t c[8]={0xE03020,0xF07818,0xF8B810,0x98C820,0x30B050,0x20A8D0,0x2868E0,0x9040D0}; return c[i&7]; }
static COLORREF cr(uint32_t v){ return RGB(v>>16&255,v>>8&255,v&255); }
static void box(HDC dc,int l,int t,int r,int b,uint32_t c){ RECT q; HBRUSH br=CreateSolidBrush(cr(c)); q.left=l;q.top=t;q.right=r;q.bottom=b; FillRect(dc,&q,br); DeleteObject(br); }
static void txt(HDC dc,int x,int y,const char *s,uint32_t c){ SetTextColor(dc,cr(c)); SetBkMode(dc,TRANSPARENT); TextOutA(dc,x,y,s,(int)strlen(s)); }

static void paint(W *w,HDC dc,int cw,int ch){
    int i,j,u=fpx; char b[160]; RECT r; HFONT o=SelectObject(dc,ui);
    switch(w->kind){
    case K_ERR:
        box(dc,0,0,cw,ch,0xECE9D8); DrawIconEx(dc,u,u,LoadIcon(NULL,w->seed%3==0?IDI_WARNING:w->seed%7==0?IDI_QUESTION:IDI_ERROR),32,32,0,NULL,DI_NORMAL);
        r.left=u+32+u;r.top=u+4;r.right=cw-u;r.bottom=ch-2*u; SetBkMode(dc,TRANSPARENT); SetTextColor(dc,0); DrawTextA(dc,w->text,-1,&r,DT_WORDBREAK); break;
    case K_PLAYER: { int bar=u*3,vh=ch-bar; float p=(float)fmod(M.beat/256,1);
        for(i=0;i<bar;i++) box(dc,0,vh+i,cw,vh+i+1,0x101830+((i*70/bar)<<16|(i*90/bar)<<8|(i*120/bar)));
        if(w->cv.px) { SetStretchBltMode(dc,COLORONCOLOR); StretchBlt(dc,0,0,cw,vh,w->cv.dc,0,0,w->cv.w,w->cv.h,SRCCOPY); }
        { HBRUSH br=CreateSolidBrush(RGB(60,130,240)); HGDIOBJ ob=SelectObject(dc,br); POINT t[3]; int cx=u*2,cy=vh+bar/2; Ellipse(dc,cx-u,cy-u,cx+u,cy+u); SelectObject(dc,GetStockObject(WHITE_BRUSH)); t[0].x=cx-u/3;t[0].y=cy-u/2;t[1].x=cx-u/3;t[1].y=cy+u/2;t[2].x=cx+u/2;t[2].y=cy; Polygon(dc,t,3); SelectObject(dc,ob); DeleteObject(br); }
        box(dc,u*4,vh+u/2,cw-u,vh+u/2+4,0x304878); box(dc,u*4,vh+u/2,u*4+(int)((cw-u*5)*p),vh+u/2+4,0x60FF60);
        sprintf(b,"%s  -  %.0f BPM",party,M.bpm); txt(dc,u*4,vh+u+u/3,b,0xD8E8FF); break; }
    case K_COMP: { static const char *n[]={"Basement (C:)","Dancefloor (D:)","Fridge (E:)","Bass Bin","My Drinks","Neighbours","Control Panel","Network"};
        int pw=cw*32/100,cols,x0; for(i=0;i<ch;i+=4) box(dc,0,i,pw,i+4,((0x7B-i*24/ch)<<16)|((0xA2-i*50/ch)<<8)|(0xE7-i*20/ch));
        box(dc,pw,0,cw,ch,0xFFFFFF); box(dc,u/2,u,pw-u/2,u*3,0xFFFFFF); txt(dc,u,u+u/3,"System Tasks",0x215DC6); box(dc,u/2,u*3,pw-u/2,u*8,0xD6DFF7);
        txt(dc,u,u*3+u/2,"Turn up bass",0x215DC6); txt(dc,u,u*5,"Remove sleep",0x215DC6); txt(dc,u,u*6+u/2,"Add drinks",0x215DC6);
        x0=pw+u; cols=(cw-x0)/(u*8); if(cols<1)cols=1;
        for(i=0;i<8;i++){ int x=x0+(i%cols)*u*8,y=u+(i/cols)*u*5; if(((int)M.beat)%8==i) box(dc,x,y+34,x+u*7,y+36+u+u/3,0x316AC5); if(nicons) DrawIconEx(dc,x+u*2,y,icons[(i*3+2)%nicons],32,32,0,NULL,DI_NORMAL); txt(dc,x+2,y+35,n[i],((int)M.beat)%8==i?0xFFFFFF:0); } break; }
    case K_DEFRAG: { int g=u*2/3,nx=(cw-2*u)/g,ny=(ch-5*u)/(g+4); static const uint32_t c[]={0x2040E0,0x2040E0,0xE02020,0x20A020,0xFFFFFF}; int done=(int)(w->t*M.bpm*0.9f);
        box(dc,0,0,cw,ch,0xECE9D8); txt(dc,u,u/2,"Defragmenting Dancefloor (D:) ...",0); box(dc,u-2,u*2-2,cw-u+2,ch-u*3+2,0xFFFFFF);
        for(j=0;j<ny;j++) for(i=0;i<nx;i++){ int k=j*nx+i; uint32_t q=k<done?0x2040E0:c[(unsigned)((k+w->seed)*2654435761u)>>29&7?((unsigned)((k+w->seed)*2654435761u)>>27)%5:2]; if(k>=done&&k<done+3) q=0x20E040; box(dc,u+i*g,u*2+j*(g+4),u+i*g+g-1,u*2+j*(g+4)+g+2,q); }
        i=nx*ny>0?done*100/(nx*ny):0; if(i>=100){ w->t=0; w->seed+=97; } sprintf(b,"%d%% complete    fragmented: dancers",i>99?99:i); txt(dc,u,ch-u*2,b,0); break; }
    case K_CMD: { int y=2,lh=u+u/4,lines=0,maxl=ch/lh,skip; const char *s=cmds,*e=cmds+w->pos,*p; SelectObject(dc,mono); box(dc,0,0,cw,ch,0);
        for(p=s;p<e;p++) if(*p=='\n') lines++;
        skip=lines+1-maxl; while(skip>0&&s<e){ if(*s++=='\n') skip--; }
        while(s<=e){ const char *q=s; int n; while(q<e&&*q!='\n') q++; n=(int)(q-s); if(n>150)n=150; memcpy(b,s,n); b[n]=0; if(q>=e&&fmod(M.beat,1)<0.5) strcat(b,"_"); txt(dc,4,y,b,0xC8C8C8); y+=lh; if(q>=e) break; s=q+1; } break; }
    case K_COPY: { float p=(float)fmod(w->t*0.12+w->seed*0.13,1); static const char *f[]={"kick_final_FINAL2.wav","acid_303.mid","champagne.iso","neighbours_complaints.doc","strobe.sys","hangover.zip"};
        box(dc,0,0,cw,ch,0xECE9D8); for(i=0;i<6;i++){ float q=(float)fmod(M.beat/2+i/6.0,1); int x=(int)(u*3+q*(cw-u*8)),y=(int)(u*3-sinf(q*PI)*u*2); if(nicons) DrawIconEx(dc,x,y,icons[(w->seed+i)%nicons],24,24,0,NULL,DI_NORMAL); }
        sprintf(b,"%s",f[(w->seed+(int)(w->t*0.12+w->seed*0.13))%6]); txt(dc,u,u*5,b,0); txt(dc,u,u*6+u/3,"From 'Basement' to 'Your Legs'",0);
        box(dc,u,u*8,cw-u,u*9+u/2,0x808080); box(dc,u+1,u*8+1,cw-u-1,u*9+u/2-1,0xFFFFFF); for(i=u+3;i<u+3+(int)((cw-2*u-6)*p);i+=u*2/3+2) box(dc,i,u*8+3,i+u*2/3,u*9+u/2-3,0x30D030);
        sprintf(b,"%d Minutes Remaining",(int)((1-p)*909)); txt(dc,u,u*10,b,0); break; }
    case K_PAINT: if(w->cv.px){ static const uint32_t pc[]={0,0xFFFFFF,0x808080,0xC0C0C0,0x800000,0xFF0000,0x808000,0xFFFF00,0x008000,0x00FF00,0x008080,0x00FFFF,0x000080,0x0000FF}; int ph=u*2+4;
        SetStretchBltMode(dc,COLORONCOLOR); StretchBlt(dc,0,0,cw,ch-ph,w->cv.dc,0,0,w->cv.w,w->cv.h,SRCCOPY); box(dc,0,ch-ph,cw,ch,0xECE9D8); for(i=0;i<14;i++) box(dc,u+(i/2)*(u+2),ch-ph+3+(i&1)*(u),u+(i/2)*(u+2)+u,ch-ph+1+(i&1)*u+u,pc[i]); } break;
    case K_SYS: { int x=cw*42/100; box(dc,0,0,cw,ch,0xF8F8F4); if(w->cv.px) StretchBlt(dc,u,u*2,x-u*2,x-u*2,w->cv.dc,0,0,w->cv.w,w->cv.h,SRCCOPY);
        txt(dc,x,u*2,"System:",0); txt(dc,x+u,u*3+u/2,osname,0); txt(dc,x,u*6,"Registered to:",0); txt(dc,x+u,u*7+u/2,party,0); txt(dc,x,u*10,"Computer:",0);
        r.left=x+u;r.top=u*11+u/2;r.right=cw-4;r.bottom=u*15; SetTextColor(dc,0); DrawTextA(dc,cpu,-1,&r,DT_WORDBREAK); txt(dc,x+u,u*14+u/2,ram,0); break; }
    case K_BAND: box(dc,0,0,cw,ch,bandcol(w->seed)); break;
    }
    SelectObject(dc,o);
}
static LRESULT CALLBACK proc(HWND h,UINT m,WPARAM a,LPARAM l){
    W *w=(W*)GetWindowLongPtr(h,GWLP_USERDATA);
    switch(m){
    case WM_ERASEBKGND: return 1;
    case WM_GETMINMAXINFO: ((MINMAXINFO*)l)->ptMinTrackSize.x=60; ((MINMAXINFO*)l)->ptMinTrackSize.y=20; return 0;
    case WM_SIZE: if(w&&w->c1&&w->kind==K_NOTE) MoveWindow(w->c1,0,0,LOWORD(l),HIWORD(l),TRUE); return 0;
    case WM_CTLCOLOREDIT: case WM_CTLCOLORSTATIC: SetBkColor((HDC)a,RGB(255,255,255)); return (LRESULT)GetStockObject(WHITE_BRUSH);
    case WM_COMMAND: if(HIWORD(a)==BN_CLICKED&&LOWORD(a)==1) DestroyWindow(h); return 0;
    case WM_PAINT: { PAINTSTRUCT p; RECT r; HDC dc=BeginPaint(h,&p),md; HBITMAP bm; HGDIOBJ o; GetClientRect(h,&r);
        if(w&&w->kind!=K_NOTE&&r.right>0&&r.bottom>0){
            if(w->kind==K_BAND) paint(w,dc,r.right,r.bottom);
            else { md=CreateCompatibleDC(dc); bm=CreateCompatibleBitmap(dc,r.right,r.bottom); o=SelectObject(md,bm); paint(w,md,r.right,r.bottom); BitBlt(dc,0,0,r.right,r.bottom,md,0,0,SRCCOPY); SelectObject(md,o); DeleteObject(bm); DeleteDC(md); } }
        EndPaint(h,&p); return 0; }
    case WM_NCDESTROY: if(w){ cv_free(&w->cv); cv_free(&w->tmp); memset(w,0,sizeof *w); } SetWindowLongPtr(h,GWLP_USERDATA,0); break;
    }
    return DefWindowProcA(h,m,a,l);
}
static void regstr(const char *k,const char *v,char *out,int n){ HKEY h; DWORD sz=n-1,ty; out[0]=0; if(RegOpenKeyExA(HKEY_LOCAL_MACHINE,k,0,KEY_READ,&h)==0){ if(RegQueryValueExA(h,v,NULL,&ty,(BYTE*)out,&sz)==0) out[sz<(DWORD)n?sz:(DWORD)n-1]=0; else out[0]=0; RegCloseKey(h); } }
void desk_init(HINSTANCE hi){
    InitCommonControls();   /* XP refuses to make windows with the themed manifest unless comctl32 is loaded */
    WNDCLASSA c; MEMORYSTATUS ms; char *p; memset(&c,0,sizeof c); c.lpfnWndProc=proc; c.hInstance=hi; c.lpszClassName="XPPartyWin"; c.hCursor=LoadCursor(NULL,IDC_ARROW); c.hIcon=LoadIcon(NULL,IDI_APPLICATION); RegisterClassA(&c);
    fpx=SH/46; if(fpx<12) fpx=12;
    if(ui) DeleteObject(ui); if(mono) DeleteObject(mono);
    ui=CreateFontA(-fpx,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,0,0,"Tahoma"); mono=CreateFontA(-fpx,0,0,0,400,0,0,0,DEFAULT_CHARSET,0,0,0,FIXED_PITCH,"Lucida Console");
    regstr("HARDWARE\\DESCRIPTION\\System\\CentralProcessor\\0","ProcessorNameString",cpu,sizeof cpu); for(p=cpu;*p==' ';p++); memmove(cpu,p,strlen(p)+1);
    regstr("SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion","ProductName",osname,sizeof osname);
    ms.dwLength=sizeof ms; GlobalMemoryStatus(&ms); sprintf(ram,"%lu MB of RAM",(unsigned long)((ms.dwTotalPhys+(8u<<20))>>20));
    logf_("machine: %s | %s | %s | %dx%d",osname,cpu,ram,SW,SH);
}
static W *spawn(int kind,int x,int y,int w,int h,const char *title,int active){
    static const char *t0[]={"Untitled - Notepad","Error","Windows Media Player","My Computer","Disk Defragmenter","C:\\WINDOWS\\system32\\cmd.exe","Copying...","untitled - Paint","System Properties",""}; int i; W *q; DWORD st=WS_OVERLAPPED|WS_CAPTION|WS_SYSMENU;
    static const int ic[]={-1,-1,-1,3,2,-1,1,-1,3,-1};
    for(i=0;i<MAXW&&ws[i].h;i++); if(i==MAXW) return NULL;
    q=&ws[i]; memset(q,0,sizeof *q); q->kind=kind; q->seed=irnd(1000); q->x=(float)x;q->y=(float)y;q->cx=w;q->cy=h; if(!title) title=t0[kind]; lstrcpynA(q->title,title,80);
    if(kind!=K_ERR&&kind!=K_BAND&&kind!=K_COPY&&kind!=K_SYS) st|=WS_THICKFRAME|WS_MINIMIZEBOX|WS_MAXIMIZEBOX;
    if(kind==K_ERR) q->text=errs[irnd(sizeof errs/sizeof *errs)];
    if(kind==K_PLAYER){ cv_make(&q->cv,200,130); cv_make(&q->tmp,200,130); }
    if(kind==K_SYS) { cv_make(&q->cv,128,128); }
    if(kind==K_PAINT){ int n; cv_make(&q->cv,240,160); for(n=0;n<240*160;n++) q->cv.px[n]=0xFFFFFF; }
    q->h=CreateWindowExA(kind==K_ERR?WS_EX_DLGMODALFRAME:0,"XPPartyWin",title,st|WS_CLIPCHILDREN,x,y,w,h,NULL,NULL,hinst,NULL);
    if(!q->h){ cv_free(&q->cv); cv_free(&q->tmp); memset(q,0,sizeof *q); return NULL; }
    SetWindowLongPtr(q->h,GWLP_USERDATA,(LONG_PTR)q);
    if(ic[kind]>=0&&ic[kind]<nicons) SendMessage(q->h,WM_SETICON,ICON_SMALL,(LPARAM)icons[ic[kind]]);
    { RECT r; GetClientRect(q->h,&r);
      if(kind==K_NOTE){ HMENU mb=CreateMenu(); static const char *mn[]={"File","Edit","Format","View","Help"}; for(i=0;i<5;i++) AppendMenuA(mb,MF_STRING,100+i,mn[i]); SetMenu(q->h,mb); GetClientRect(q->h,&r);
        q->c1=CreateWindowExA(0,"EDIT","",WS_CHILD|WS_VISIBLE|ES_MULTILINE|ES_READONLY|WS_VSCROLL,0,0,r.right,r.bottom,q->h,NULL,hinst,NULL); SendMessage(q->c1,WM_SETFONT,(WPARAM)mono,0); q->text=notes[irnd(sizeof notes/sizeof *notes)]; }
      if(kind==K_ERR){ int bw=fpx*6; q->c1=CreateWindowExA(0,"BUTTON","OK",WS_CHILD|WS_VISIBLE|BS_DEFPUSHBUTTON,(r.right-bw)/2,r.bottom-fpx*2-fpx/2,bw,fpx*2,q->h,(HMENU)1,hinst,NULL); SendMessage(q->c1,WM_SETFONT,(WPARAM)ui,0); } }
    ShowWindow(q->h,SW_SHOWNOACTIVATE); if(active) SetForegroundWindow(q->h); else SetWindowPos(q->h,HWND_TOP,0,0,0,0,SWP_NOMOVE|SWP_NOSIZE|SWP_NOACTIVATE);
    return q;
}
static W *err(int x,int y){ return spawn(K_ERR,x,y,fpx*24,fpx*10,titles[irnd(sizeof titles/sizeof *titles)],1); }
static void place(W *w){ if(w->h) SetWindowPos(w->h,NULL,(int)w->x,(int)w->y,0,0,SWP_NOSIZE|SWP_NOZORDER|SWP_NOACTIVATE); }
static int oldest(int kind){ int i; for(i=0;i<MAXW;i++) if(ws[i].h&&(kind<0||ws[i].kind==kind)) return i; return -1; }

static float pdt;
static void content(W *w){          /* keep each window's inside moving */
    static float ph; w->t+=pdt;
    switch(w->kind){
    case K_NOTE: { int n=(int)(w->t*22),len=(int)strlen(w->text); if(n>len)n=len; if(n>w->pos){ char b[64]; int k=n-w->pos; if(k>60)k=60; if(w->text[w->pos+k-1]=='\r') k++; memcpy(b,w->text+w->pos,k); b[k]=0; w->pos+=k; SendMessage(w->c1,EM_SETSEL,-1,-1); { int e=GetWindowTextLengthA(w->c1); SendMessage(w->c1,EM_SETSEL,e,e); } SendMessageA(w->c1,EM_REPLACESEL,0,(LPARAM)b); } return; }
    case K_PLAYER: GdiFlush(); switch(w->seed%3){ case 0: vis_feedback(&w->cv,&w->tmp,pdt); break; case 1: vis_bars(&w->cv,pdt); break; default: vis_scope(&w->cv,pdt); } break;
    case K_CMD: { int len=(int)strlen(cmds); w->pos=(int)(w->t*30); if(w->pos>len) w->pos=len; if(w->t*30>len+90) w->t=0; break; }
    case K_PAINT: { HPEN p=CreatePen(PS_SOLID,2+(int)(M.bass*8),cr(bandcol((int)(M.beat/2)))); HGDIOBJ o=SelectObject(w->cv.dc,p); float a=w->t*1.7f+w->seed; ph+=pdt; MoveToEx(w->cv.dc,(int)(120+w->vx),(int)(80+w->vy),NULL); w->vx=sinf(a*1.3f)*85*(0.5f+0.5f*M.mid)+20*sinf(a*4); w->vy=cosf(a*0.9f)*60*(0.5f+0.5f*M.mid)+12*cosf(a*5); LineTo(w->cv.dc,(int)(120+w->vx),(int)(80+w->vy)); SelectObject(w->cv.dc,o); DeleteObject(p); GdiFlush(); break; }
    case K_SYS: { int n; for(n=0;n<128*128;n++) w->cv.px[n]=0xF8F8F4; draw_flag(&w->cv,64,64,42+16*M.bass,(float)M.beat*PI); break; }
    case K_ERR: return; }
    InvalidateRect(w->h,NULL,FALSE); UpdateWindow(w->h);
}

/* ---- the acts ---- */
static int shape;
static void a_empty(void){}
static void a_cascade(float dt,int b,int h,int q){ (void)dt;(void)b;(void)q;
    if(h){ float f=(float)(step%24)/24,X,Y,rw=SW-fpx*24.0f,rh=SH-fpx*12.0f; int n=step++;
        if(n%48<24){ switch(shape){ case 0: X=f*0.9f;Y=f*0.9f; break; case 1: X=0.5f+0.5f*cosf(f*4*PI)*(1-f);Y=0.5f+0.5f*sinf(f*4*PI)*(1-f); break; case 2: X=f;Y=0.5f+0.45f*sinf(f*4*PI); break;
              case 3: { float t=f*2*PI,s=sinf(t); X=0.5f+0.45f*s*s*s; Y=0.45f-(13*cosf(t)-5*cosf(2*t)-2*cosf(3*t)-cosf(4*t))/34; break; } default: X=0.5f+0.48f*cosf(f*2*PI);Y=0.5f+0.48f*sinf(f*2*PI); }
            err((int)(X*rw),(int)(Y*rh)); }
        else { int i=oldest(K_ERR); if(i>=0) DestroyWindow(ws[i].h); if(n%48==47){ shape=(shape+1)%5; } } } }
static void a_orbit(float dt,int b,int h,int q){ int i; float r=SH*(0.33f+0.10f*M.bass); (void)b;(void)q;
    if(step<9){ if(h){ if(step==0){ W*p; int w=SW*36/100,hh=SH*42/100; p=spawn(K_PLAYER,(SW-w)/2,(SH-hh)/2,w,hh,NULL,1); if(p)p->seed=0; } else { W*e=err(0,-400); if(e) e->pos=step; } step++; } }
    at+=dt*0; for(i=0;i<MAXW;i++) if(ws[i].h&&ws[i].kind==K_ERR){ float a=ws[i].pos*2*PI/8+(float)M.beat*PI/8; ws[i].x=SW/2+cosf(a)*r*1.35f-fpx*12; ws[i].y=SH/2-fpx+sinf(a)*r-fpx*5; place(&ws[i]); } }
static void a_eq(float dt,int b,int h,int q){ int i; static const char *hz[]={"63","125","250","500","1k","2k","4k","8k","16k","32k"}; int n=8,w=SW/n; (void)dt;(void)b;(void)q;
    if(step<n&&h){ W*e=spawn(K_BAND,step*w,SH-120,w,80,hz[step],1); if(e) e->seed=step; step++; }
    for(i=0;i<MAXW;i++) if(ws[i].h&&ws[i].kind==K_BAND){ int k=ws[i].seed,fl=SH-SH/20-4,hh; float v=(M.band[k*2]+M.band[k*2+1])/2; hh=(int)(40+v*(fl-60)); if(abs(hh-ws[i].cy)>3){ ws[i].cy=hh; SetWindowPos(ws[i].h,NULL,k*w,fl-hh,w,hh,SWP_NOZORDER|SWP_NOACTIVATE); } } }
static void a_bounce(float dt,int b,int h,int q){ int i; static const int ks[]={K_PLAYER,K_NOTE,K_ERR,K_COPY,K_ERR,K_PAINT,K_ERR}; (void)h;(void)q;
    if(b&&step<7){ int k=ks[step++]; W*w= k==K_ERR?err(irnd(SW/2),0):spawn(k,irnd(SW/2),0,SW*3/10,SH*3/10+fpx*2,NULL,1); if(w) w->vx=(irnd(2)?1:-1)*SW*(0.1f+0.12f*frnd()); }
    for(i=0;i<MAXW;i++) if(ws[i].h){ W*w=&ws[i]; float fl=SH-SH/20.0f-w->cy; if(b&&w->y>fl-20) w->vy=-SH*(0.7f+0.9f*frnd()); w->vy+=SH*2.0f*dt; w->x+=w->vx*dt; w->y+=w->vy*dt; if(w->y>fl){ w->y=fl; if(w->vy>0) w->vy*=-0.35f; } if(w->x<0){ w->x=0;w->vx=fabsf(w->vx);} if(w->x>SW-w->cx){ w->x=(float)(SW-w->cx); w->vx=-fabsf(w->vx);} place(w); } }
static void a_office(float dt,int b,int h,int q){ int i; static const int ks[]={K_COMP,K_DEFRAG,K_CMD,K_SYS,K_PLAYER,K_NOTE,K_COPY,K_PAINT}; float k=(float)exp(-5*(M.beat-floor(M.beat))); (void)dt;(void)h;(void)q;
    if(b&&step<8&&step>=0){ int c=step%4,r=step/4,w=SW*30/100,hh=SH*44/100; W*p=spawn(ks[(step*3+shape)%8],c*(SW-w)/3,r*(SH*46/100)+SH/60,w,hh,NULL,1); if(p){ p->vx=p->x;p->vy=p->y; } step++; }
    for(i=0;i<MAXW;i++) if(ws[i].h){ float s=((i+(int)M.beat)&1)?1:-1; float hx=((i%4)*(SW-ws[i].cx)/3.0f),hy=(float)((i/4)*(SH*46/100)+SH/60); if(i<8){ ws[i].x=hx+s*k*SW*0.012f*M.bass; ws[i].y=hy+((i/2)&1?1:-1)*s*k*SH*0.02f*M.bass; place(&ws[i]); } } }
static void a_type(float dt,int b,int h,int q){ (void)dt;(void)h;(void)q;
    if(b){ if(step==0) spawn(K_NOTE,SW*6/100,SH*8/100,SW*50/100,SH*60/100,NULL,1); if(step==4) spawn(K_PLAYER,SW*58/100,SH*14/100,SW*36/100,SH*40/100,NULL,0); if(step==10) spawn(K_CMD,SW*36/100,SH*50/100,SW*56/100,SH*42/100,NULL,1); if(step==20) spawn(K_SYS,SW*10/100,SH*40/100,fpx*30,fpx*20,NULL,1); if(step>=24&&step<30) err(irnd(SW*6/10),irnd(SH*6/10)); step++; } }
static void a_popups(float dt,int b,int h,int q){ int i; (void)dt;(void)b;(void)h; /* one in, one out, on the sixteenths */
    if(q){ step++; if(step%2==0||M.bass>0.8f) err(irnd(SW-fpx*24),irnd(SH-fpx*13)); for(i=0;i<MAXW;i++) if(ws[i].h) ws[i].pos++; for(i=0;i<MAXW;i++) if(ws[i].h&&ws[i].pos>14) DestroyWindow(ws[i].h); } }

static const struct { const char *n; void (*f)(float,int,int,int); int beats; } acts[]={ {"type",a_type,48},{"cascade",a_cascade,48},{"orbit",a_orbit,48},{"equaliser",a_eq,32},{"bounce",a_bounce,48},{"office",a_office,48},{"popups",a_popups,24} };
const int nacts=sizeof acts/sizeof *acts;
const char *act_name(int i){ return acts[i].n; } int act_beats(int i){ return acts[i].beats; }
void act_start(int id){ act=id; at=0; step=0; shape=irnd(5); lb=(int)floor(M.beat); l2=(int)floor(M.beat*2); l4=(int)floor(M.beat*4); a_empty(); }
void act_tick(float dt){ int b=(int)floor(M.beat),h=(int)floor(M.beat*2),q=(int)floor(M.beat*4),i; static float acc,cost,gap=0.033f; int B=b>lb,H=h>l2,Q=q>l4; if(B)lb=b; if(H)l2=h; if(Q)l4=q;
    acts[act].f(dt,B,H,Q); acc+=dt;
    if(acc>gap){ DWORD t=GetTickCount(); pdt=acc; acc=0; for(i=0;i<MAXW;i++) if(ws[i].h) content(&ws[i]);
        cost+=0.1f*((GetTickCount()-t)/1000.0f-cost); gap=cost*2.5f; if(gap<0.033f) gap=0.033f; if(gap>0.2f) gap=0.2f; } }   /* a slow machine redraws insides less often, windows keep moving */
void act_end(void){ int i; for(i=0;i<MAXW;i++) if(ws[i].h) DestroyWindow(ws[i].h); }
