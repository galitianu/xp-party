#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "common.h"
#include "script.h"
#include "font.h"
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
#define PI 3.14159265f
#define MEMCAP (12*1024*1024)
#define STEPS 3000                      /* thousands of Lua instructions a frame */
#define PIXCAP 14000000                 /* pixels a frame, about 60 times the canvas */
char vis_err[300]; int vis_over;
static lua_State *L_; static size_t mem; static int steps; static long pix; static int hit;
static uint32_t *P,*back; static int W_,H_,bn; static float SX,SY; static double T;
static int A=256,add; static uint32_t seed=1;
static const uint32_t *dk; static int dw,dh; static uint32_t ico[24][1024]; static int nico;
void vis_desk(const uint32_t *p,int w,int h){ dk=p; dw=w; dh=h; }
void vis_icon(int i,const uint32_t *a){ if(i>=0&&i<24){ memcpy(ico[i],a,4096); if(i>=nico) nico=i+1; } }

static void *al(void *u,void *p,size_t o,size_t n){ void *q; (void)u; if(!p) o=0; if(!n){ free(p); mem-=o; return NULL; } if(n>o&&mem+n-o>MEMCAP) return NULL; q=realloc(p,n); if(q) mem+=n-o; return q; }
static void hook(lua_State *L,lua_Debug *d){ (void)d; if(--steps<0) luaL_error(L,"too much work in one frame"); }
/* numbers from the script: never NaN, never huge */
static float num(lua_State *L,int i){ double v=luaL_checknumber(L,i); if(!(v==v)) return 0; return v>1e5?1e5f:v<-1e5?-1e5f:(float)v; }
static float opt(lua_State *L,int i,float d){ return lua_isnoneornil(L,i)?d:num(L,i); }
static uint32_t col(lua_State *L,int i){ double v; if(lua_isnoneornil(L,i)) return 0xffffff; v=luaL_checknumber(L,i); if(!(v>=0)) return 0; if(v>16777215) return 0xffffff; return (uint32_t)v; }
static int room(long n){ pix+=n+8; if(pix>PIXCAP){ hit=1; return 0; } return 1; }
static inline uint32_t mul(uint32_t c,int a){ return ((((c&0xff00ff)*a)>>8)&0xff00ff)|((((c&0xff00)*a)>>8)&0xff00); }
static inline uint32_t sat(uint32_t a,uint32_t b){ uint32_t r=(a&0xff0000)+(b&0xff0000),g=(a&0xff00)+(b&0xff00),l=(a&0xff)+(b&0xff); return (r>0xff0000?0xff0000:r)|(g>0xff00?0xff00:g)|(l>0xff?0xff:l); }
static inline void put(uint32_t *p,uint32_t c,int a){ if(add) *p=sat(*p,a>=256?c:mul(c,a)); else if(a>=256) *p=c; else *p=mul(*p,256-a)+mul(c,a); }
static void span(int x0,int x1,int y,uint32_t c){ uint32_t *p; if(y<0||y>=H_) return; if(x0<0)x0=0; if(x1>W_)x1=W_; if(x1<=x0) return; if(!room(x1-x0)) return; p=P+y*W_; if(A>=256&&!add) for(;x0<x1;x0++) p[x0]=c; else for(;x0<x1;x0++) put(p+x0,c,A); }
static int ri(float v){ return (int)floorf(v+0.5f); }
static void quad(float x,float y,float w,float h,uint32_t c){ if(hit) return; int y0=ri(y*SY),y1=ri((y+h)*SY),x0=ri(x*SX),x1=ri((x+w)*SX); if(w<=0||h<=0) return; if(x1==x0)x1++; if(y1==y0)y1++; if(y0<0)y0=0; if(y1>H_)y1=H_; for(;y0<y1&&!hit;y0++) span(x0,x1,y0,c); }
/* even-odd fill, up to 128 corners, in canvas pixels */
static void fillpoly(const float *v,int n,uint32_t c){ float lo=1e9f,hi=-1e9f; int i,y,y0,y1; if(hit||!room(60)) return; for(i=0;i<n;i++){ if(v[i*2+1]<lo)lo=v[i*2+1]; if(v[i*2+1]>hi)hi=v[i*2+1]; } y0=(int)floorf(lo); y1=(int)ceilf(hi); if(y0<0)y0=0; if(y1>H_)y1=H_;
    for(y=y0;y<y1;y++){ float xs[128],q=y+0.5f; int k=0,j; if(!room(n)) return; for(i=0,j=n-1;i<n;j=i++){ float ay=v[j*2+1],by=v[i*2+1]; if((ay<=q)!=(by<=q)){ float x=v[j*2]+(q-ay)/(by-ay)*(v[i*2]-v[j*2]); int m=k++; while(m>0&&xs[m-1]>x){ xs[m]=xs[m-1]; m--; } xs[m]=x; } }
        for(i=0;i+1<k;i+=2) span(ri(xs[i]),ri(xs[i+1]),y,c); } }
static void disc(float cx,float cy,float r,float in,uint32_t c){ int y,y0,y1; if(hit||!room(60)) return; cx*=SX;cy*=SY;r*=SX;in*=SX; if(r<=0) return; if(r<0.7f) r=0.7f; y0=(int)floorf(cy-r);y1=(int)ceilf(cy+r); if(y0<0)y0=0; if(y1>H_)y1=H_;
    for(y=y0;y<y1&&!hit;y++){ float d=y+0.5f-cy,k=r*r-d*d,m; if(k<=0) continue; k=sqrtf(k); m=in>0?in*in-d*d:-1; if(m>0){ m=sqrtf(m); span(ri(cx-k),ri(cx-m),y,c); span(ri(cx+m),ri(cx+k),y,c); } else span(ri(cx-k),ri(cx+k),y,c); } }

#define F(n) static int f_##n(lua_State *L)
F(cls){ uint32_t c=lua_isnoneornil(L,1)?0:col(L,1); int i,n=W_*H_; if(room(n)) for(i=0;i<n;i++) P[i]=c; return 0; }
F(fade){ float k=num(L,1); int i,n=W_*H_,a=(int)(256*(k<0?0:k>1?1:k)); if(room(n)) for(i=0;i<n;i++) P[i]=mul(P[i],a); return 0; }
F(rect){ quad(num(L,1),num(L,2),num(L,3),num(L,4),col(L,5)); return 0; }
F(box){ float x=num(L,1),y=num(L,2),w=num(L,3),h=num(L,4),t; uint32_t c=col(L,5); t=opt(L,6,2); quad(x,y,w,t,c);quad(x,y+h-t,w,t,c);quad(x,y+t,t,h-2*t,c);quad(x+w-t,y+t,t,h-2*t,c); return 0; }
F(circle){ disc(num(L,1),num(L,2),num(L,3),0,col(L,4)); return 0; }
F(ring){ float r=num(L,3),t=num(L,4); disc(num(L,1),num(L,2),r+t/2,r-t/2,col(L,5)); return 0; }
F(dot){ int x=ri(num(L,1)*SX),y=ri(num(L,2)*SY); uint32_t c=col(L,3); if(x>=0&&y>=0&&x<W_&&y<H_&&room(4)) put(P+y*W_+x,c,A); return 0; }
F(line){ float x0=num(L,1)*SX,y0=num(L,2)*SY,x1=num(L,3)*SX,y1=num(L,4)*SY,t,dx,dy,l,v[8]; uint32_t c=col(L,5); t=opt(L,6,2)*SX*0.5f; if(t<0.6f)t=0.6f; dx=x1-x0;dy=y1-y0;l=sqrtf(dx*dx+dy*dy); if(l<0.01f){ dx=1;dy=0;l=1; } dx*=t/l;dy*=t/l;
    v[0]=x0-dy-dx*0.3f;v[1]=y0+dx-dy*0.3f;v[2]=x1-dy+dx*0.3f;v[3]=y1+dx+dy*0.3f;v[4]=x1+dy+dx*0.3f;v[5]=y1-dx+dy*0.3f;v[6]=x0+dy-dx*0.3f;v[7]=y0-dx-dy*0.3f; fillpoly(v,4,c); return 0; }
F(tri){ float v[6]; int i; for(i=0;i<3;i++){ v[i*2]=num(L,i*2+1)*SX; v[i*2+1]=num(L,i*2+2)*SY; } fillpoly(v,3,col(L,7)); return 0; }
F(poly){ float v[256]; int i,n; luaL_checktype(L,1,LUA_TTABLE); n=(int)(lua_rawlen(L,1)/2); if(n>128)n=128; if(n<3) return 0; for(i=0;i<n*2;i++){ lua_rawgeti(L,1,i+1); v[i]=num(L,-1)*(i&1?SY:SX); lua_pop(L,1); } fillpoly(v,n,col(L,2)); return 0; }
static float textw(const char *s,size_t n,float z){ float w=0; size_t i; for(i=0;i<n;i++){ int c=(unsigned char)s[i]; if(c>=32&&c<127) w+=fw_[c-32]*z/FH; } return w; }
F(textw){ size_t n; const char *s=luaL_checklstring(L,1,&n); lua_pushnumber(L,textw(s,n>400?400:n,num(L,2))); return 1; }
F(text){ size_t n,i; const char *s=luaL_checklstring(L,1,&n),*al_; float x=num(L,2),y=num(L,3),z=num(L,4); uint32_t c=col(L,5); if(n>400)n=400; al_=luaL_optstring(L,6,"left"); if(z<4) return 0; if(z>600)z=600; if(al_[0]=='c') x-=textw(s,n,z)/2; else if(al_[0]=='r') x-=textw(s,n,z);
    for(i=0;i<n&&!hit;i++){ int g=(unsigned char)s[i]-32,gw,X,Y,x0,x1,y0,y1; float q; if(g<0||g>94) continue; gw=fw_[g]; q=gw*z/FH; x0=ri(x*SX);x1=ri((x+q)*SX);y0=ri(y*SY);y1=ri((y+z)*SY);
        if(x1>0&&x0<W_&&y1>0&&y0<H_&&x1>x0&&y1>y0){ const unsigned char *b=fpx_+fat_[g]; int xa=x0<0?0:x0,xb=x1>W_?W_:x1,ya=y0<0?0:y0,yb=y1>H_?H_:y1; if(room((long)(xb-xa)*(yb-ya)*2)) for(Y=ya;Y<yb;Y++){ float fy=(Y+0.5f-y0)*FH/(y1-y0)-0.5f; int iy=(int)floorf(fy),wy=(int)((fy-iy)*16),i1; if(iy<0){iy=0;wy=0;} i1=iy+1<FH?iy+1:iy; for(X=xa;X<xb;X++){ float fx=(X+0.5f-x0)*gw/(x1-x0)-0.5f; int ix=(int)floorf(fx),wx=(int)((fx-ix)*16),j1,k; if(ix<0){ix=0;wx=0;} j1=ix+1<gw?ix+1:ix; k=(b[iy*gw+ix]*(16-wx)+b[iy*gw+j1]*wx)*(16-wy)+(b[i1*gw+ix]*(16-wx)+b[i1*gw+j1]*wx)*wy; k=(k>>8)*A>>8; if(k>4) put(P+Y*W_+X,c,k>=250&&A>=256?256:k); } } }
        x+=q; } return 0; }
static const uint32_t fc[5]={0,0xF65314,0x7CBB00,0x00A1F1,0xFFBB00};
F(flag){ float x=num(L,1)*SX,y=num(L,2)*SY,s=num(L,3)*SX/2,wob=opt(L,4,(float)M.beat*PI); int i,j,x0=(int)(x-s),x1=(int)(x+s),y0=(int)(y-s*0.9f),y1=(int)(y+s*0.9f); if(s<1) return 0; if(x0<0)x0=0; if(y0<0)y0=0; if(x1>W_)x1=W_; if(y1>H_)y1=H_; if(x1<=x0||y1<=y0||!room((long)(x1-x0)*(y1-y0)*4)) return 0;
    for(j=y0;j<y1;j++) for(i=x0;i<x1;i++){ float u=(i-x+s)/(2*s),v=(j-y+s*0.9f)/(1.8f*s); int k; v+=0.05f*sinf(u*6+wob); u+=0.02f*sinf(v*5+wob); if(u<0.04f||u>0.96f||v<0.08f||v>0.92f||fabsf(u-0.5f)<0.025f||fabsf(v-0.5f)<0.03f) continue; k=v<0.5f?(u<0.5f?1:2):(u<0.5f?3:4); put(P+j*W_+i,fc[k],A); } return 0; }
F(icon){ int n=(int)num(L,1),i,j; float x=num(L,2)*SX,y=num(L,3)*SY,s=opt(L,4,32)*SX; int x0=ri(x-s/2),y0=ri(y-s/2),z=ri(s),xa,xb,ya,yb; if(!nico||z<2) return 0; n=((n-1)%nico+nico)%nico; xa=x0<0?0:x0;ya=y0<0?0:y0;xb=x0+z>W_?W_:x0+z;yb=y0+z>H_?H_:y0+z; if(xb<=xa||yb<=ya||!room((long)(xb-xa)*(yb-ya)*2)) return 0;
    for(j=ya;j<yb;j++) for(i=xa;i<xb;i++){ uint32_t c=ico[n][(j-y0)*32/z*32+(i-x0)*32/z]; int a=c>>24; if(a>8) put(P+j*W_+i,c&0xffffff,a>=250&&A>=256?256:a*A>>8); } return 0; }
/* a piece of the desktop, stretched; coordinates in canvas units on both sides */
static void dblit(float sx,float sy,float sw,float sh,float x,float y,float w,float h){ int x0=ri(x*SX),y0=ri(y*SY),x1=ri((x+w)*SX),y1=ri((y+h)*SY),i,j,xa,xb,ya,yb; if(!dk||x1<=x0||y1<=y0) return; sx*=dw/640.0f;sw*=dw/640.0f;sy*=dh/360.0f;sh*=dh/360.0f; xa=x0<0?0:x0;ya=y0<0?0:y0;xb=x1>W_?W_:x1;yb=y1>H_?H_:y1; if(xb<=xa||yb<=ya||!room((long)(xb-xa)*(yb-ya)*2)) return;
    for(j=ya;j<yb;j++){ int v=(int)(sy+(j-y0+0.5f)*sh/(y1-y0)); const uint32_t *q; if(v<0)v=0; if(v>=dh)v=dh-1; q=dk+v*dw; for(i=xa;i<xb;i++){ int u=(int)(sx+(i-x0+0.5f)*sw/(x1-x0)); if(u<0)u=0; if(u>=dw)u=dw-1; put(P+j*W_+i,q[u]&0xffffff,A); } } }
F(desktop){ (void)L; dblit(0,0,640,360,0,0,640,360); return 0; }
F(desk){ dblit(num(L,1),num(L,2),num(L,3),num(L,4),num(L,5),num(L,6),num(L,7),num(L,8)); return 0; }
/* the last frame again, zoomed and turned about a point, a little darker: trails and tunnels */
F(feedback){ float z=num(L,1),r=opt(L,2,0),k=opt(L,3,0.95f),cx=opt(L,4,320)*SX,cy=opt(L,5,180)*SY,c,s; int i,j,a,n=W_*H_,ux,uy; if(z<0.05f)z=0.05f; if(!room(n*3L)) return 0; a=(int)(256*(k<0?0:k>1?1:k)); memcpy(back,P,n*4); c=cosf(r)/z; s=sinf(r)/z; ux=(int)(c*65536); uy=(int)(-s*65536);
    for(j=0;j<H_;j++){ float dx=0.5f-cx,dy=j+0.5f-cy; int u=(int)((cx+dx*c+dy*s)*65536),v=(int)((cy-dx*s+dy*c)*65536); uint32_t *p=P+j*W_; for(i=0;i<W_;i++,u+=ux,v+=uy){ int x=u>>16,y=v>>16; p[i]=(x>=0&&y>=0&&x<W_&&y<H_)?mul(back[y*W_+x],a):0; } } return 0; }
/* colour every cell with a function of x,y */
F(shade){ int st=(int)num(L,1),x,y; luaL_checktype(L,2,LUA_TFUNCTION); if(st<4)st=4; for(y=0;y<360;y+=st) for(x=0;x<640;x+=st){ lua_pushvalue(L,2); lua_pushnumber(L,x+st*0.5); lua_pushnumber(L,y+st*0.5); lua_call(L,2,1); if(!lua_isnil(L,-1)) quad((float)x,(float)y,(float)st,(float)st,col(L,-1)); lua_pop(L,1); } return 0; }
F(alpha){ float a=opt(L,1,1); A=(int)(256*(a<0?0:a>1?1:a)); return 0; }
F(glow){ add=lua_isnone(L,1)?1:lua_toboolean(L,1); return 0; }
F(hsv){ float h=num(L,1),s=opt(L,2,1),v=opt(L,3,1),r,g,b,f,p,q,t; int i; s=s<0?0:s>1?1:s; v=v<0?0:v>1?1:v; h-=floorf(h); h*=6; i=(int)h; f=h-i; p=v*(1-s);q=v*(1-s*f);t=v*(1-s*(1-f)); switch(i){case 0:r=v;g=t;b=p;break;case 1:r=q;g=v;b=p;break;case 2:r=p;g=v;b=t;break;case 3:r=p;g=q;b=v;break;case 4:r=t;g=p;b=v;break;default:r=v;g=p;b=q;} lua_pushinteger(L,((int)(r*255)<<16)|((int)(g*255)<<8)|(int)(b*255)); return 1; }
static int c8(float v){ return v<0?0:v>255?255:(int)v; }
F(rgb){ lua_pushinteger(L,(c8(num(L,1))<<16)|(c8(num(L,2))<<8)|c8(num(L,3))); return 1; }
F(mix){ uint32_t a=col(L,1),b=col(L,2); float t=num(L,3); int k=(int)(256*(t<0?0:t>1?1:t)); lua_pushinteger(L,mul(a,256-k)+mul(b,k)); return 1; }
F(rnd){ float a=opt(L,1,1),b=opt(L,2,0),r; seed^=seed<<13;seed^=seed>>17;seed^=seed<<5; r=(seed&0xffffff)/16777216.0f; if(lua_isnoneornil(L,2)){ b=a;a=0; } lua_pushnumber(L,a+(b-a)*r); return 1; }
static float hsh(int x,int y){ uint32_t h=(uint32_t)x*374761393u+(uint32_t)y*668265263u; h=(h^(h>>13))*1274126177u; return ((h^(h>>16))&0xffff)/65535.0f; }
F(noise){ float x=num(L,1),y=opt(L,2,0),u,v; int i=(int)floorf(x),j=(int)floorf(y); u=x-i;v=y-j; u=u*u*(3-2*u);v=v*v*(3-2*v); lua_pushnumber(L,(hsh(i,j)*(1-u)+hsh(i+1,j)*u)*(1-v)+(hsh(i,j+1)*(1-u)+hsh(i+1,j+1)*u)*v); return 1; }
F(clamp){ float v=num(L,1),a=opt(L,2,0),b=opt(L,3,1); lua_pushnumber(L,v<a?a:v>b?b:v); return 1; }
F(lerp){ float a=num(L,1),b=num(L,2); lua_pushnumber(L,a+(b-a)*num(L,3)); return 1; }
#undef F
static int f_sort(lua_State *L){ int n=lua_gettop(L); luaL_checktype(L,1,LUA_TTABLE); if(lua_rawlen(L,1)>3000) return luaL_error(L,"table too long to sort"); steps-=1+(int)(lua_rawlen(L,1)/50); lua_pushvalue(L,lua_upvalueindex(1)); lua_insert(L,1); lua_call(L,n,0); return 0; }
static const luaL_Reg api[]={
#define R(n) {#n,f_##n},
R(cls)R(fade)R(rect)R(box)R(circle)R(ring)R(dot)R(line)R(tri)R(poly)R(text)R(textw)R(flag)R(icon)R(desktop)R(desk)R(feedback)R(shade)R(alpha)R(glow)R(hsv)R(rgb)R(mix)R(rnd)R(noise)R(clamp)R(lerp){NULL,NULL}};
static void drop(lua_State *L,const char *t,const char *const *n){ lua_getglobal(L,t); for(;*n;n++){ lua_pushnil(L); lua_setfield(L,-2,*n); } lua_pop(L,1); }
/* What is left out matters: pcall and coroutines could outlive the step limit; rep, find,
 * match, gsub and table.move can loop for ages inside C where no limit is counted. */
static int setup(lua_State *L){ static const char *const g[]={"dofile","loadfile","load","pcall","xpcall","error","collectgarbage","print","setmetatable","getmetatable","rawset","rawget","rawequal","rawlen","warn","require","assert",NULL},*const s[]={"rep","find","match","gmatch","gsub","dump","pack","unpack","packsize",NULL},*const t[]={"move",NULL}; int i;
    luaL_requiref(L,"_G",luaopen_base,1); luaL_requiref(L,"math",luaopen_math,1); luaL_requiref(L,"string",luaopen_string,1); luaL_requiref(L,"table",luaopen_table,1); lua_settop(L,0); drop(L,"_G",g); drop(L,"string",s); drop(L,"table",t);
    lua_getglobal(L,"table"); lua_getfield(L,-1,"sort"); lua_pushcclosure(L,f_sort,1); lua_setfield(L,-2,"sort"); lua_settop(L,0);
    for(i=0;api[i].name;i++) lua_register(L,api[i].name,api[i].func);
    lua_pushinteger(L,640); lua_setglobal(L,"W"); lua_pushinteger(L,360); lua_setglobal(L,"H"); lua_pushnumber(L,0); lua_setglobal(L,"t"); lua_createtable(L,NBANDS,0); lua_setglobal(L,"band"); lua_createtable(L,128,0); lua_setglobal(L,"wave"); return 0; }
static int fail(const char *w){ const char *m=L_&&lua_type(L_,-1)==LUA_TSTRING?lua_tostring(L_,-1):"out of memory"; snprintf(vis_err,sizeof vis_err,"%s: %s",w,m); vis_close(); return 0; }
void vis_close(void){ if(L_) lua_close(L_); L_=NULL; }
static int feed(lua_State *L){ int i; float f=(float)(M.beat-floor(M.beat));
#define G(n,v) lua_pushnumber(L,v); lua_setglobal(L,n);
    G("t",T) G("beat",M.beat) G("pulse",(1-f)*(1-f)) G("bass",M.bass) G("mid",M.mid) G("treb",M.treb) G("level",M.level) G("dt",lua_tonumber(L,1))
    lua_getglobal(L,"band"); if(lua_istable(L,-1)) for(i=0;i<NBANDS;i++){ lua_pushnumber(L,M.band[i]); lua_rawseti(L,-2,i+1); } lua_pop(L,1);
    lua_getglobal(L,"wave"); if(lua_istable(L,-1)) for(i=0;i<128;i++){ lua_pushnumber(L,M.wave[i*NWAVE/128]); lua_rawseti(L,-2,i+1); } lua_pop(L,1);
    lua_getglobal(L,"draw"); lua_call(L,0,0); return 0; }
int vis_load(const char *src,int len){ vis_close(); mem=0; T=0; vis_over=0; vis_err[0]=0; seed=2463534242u; L_=lua_newstate(al,NULL); if(!L_){ strcpy(vis_err,"no memory"); return 0; }
    lua_pushcfunction(L_,setup); if(lua_pcall(L_,0,0,0)) return fail("setup");
    if(luaL_loadbufferx(L_,src,len,"=script","t")) return fail("syntax");
    /* the top level may calculate, not draw */ W_=H_=0; SX=SY=0; pix=0; steps=STEPS*4; lua_sethook(L_,hook,LUA_MASKCOUNT,1000); if(lua_pcall(L_,0,0,0)) return fail("start");
    lua_settop(L_,0); if(lua_getglobal(L_,"draw")!=LUA_TFUNCTION){ lua_pop(L_,1); lua_pushstring(L_,"there is no function draw()"); return fail("start"); } lua_settop(L_,0); return 1; }
int vis_draw(uint32_t *px,int w,int h,float dt){ if(!L_) return 0; if(bn<w*h){ free(back); back=malloc(w*h*4); bn=back?w*h:0; if(!back) return 0; } P=px;W_=w;H_=h;SX=w/640.0f;SY=h/360.0f; T+=dt; A=256;add=0;pix=0;hit=0;steps=STEPS;
    lua_settop(L_,0); lua_pushcfunction(L_,feed); lua_pushnumber(L_,dt); if(lua_pcall(L_,1,0,0)) return fail("draw"); vis_over+=hit; return 1; }
