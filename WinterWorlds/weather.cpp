#ifdef __GNUC__
#pragma GCC optimize("O2")
#endif
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include "weather.h"
namespace {
uint16_t* out;
struct Flake{float x,y,vx,vy,d,phase;};
Flake snow[840];
static float tm;
static float rnd(){return (rand()&32767)/32768.f;}
static int bound(int x,int lo,int hi){return x<lo?lo:x>hi?hi:x;}
inline void blend(int x,int y,int c,int a){
 if((unsigned)x>=466||(unsigned)y>=466||a<=0)return;
 a=a>32?32:a;uint16_t &v=out[y*466+x];
 v=((((v&0xf81f)*(32-a)+(c&0xf81f)*a)>>5)&0xf81f)|((((v&2016)*(32-a)+(c&2016)*a)>>5)&2016);
}
void glow(int x,int y,int r,int col,int a){
 if(a<1)return;
 for(int j=-r;j<=r;j++)for(int i=-r;i<=r;i++){
 int v=r*r-i*i-j*j;if(v>0)blend(x+i,y+j,col,v*a/(r*r));}
}
void drawSnow(int begin,int end){
 for(int i=begin;i<end;i++){
 Flake &p=snow[i];int x=int(p.x),y=int(p.y);
 int l=(x-233)*(x-233)+(y-233)*(y-233);
 if(l>47000)continue;
 int a=bound((47000-l)/220,0,int(11+p.d*19));
 if(y<185&&y>90&&abs(x-233)<40)a/=3;
 if(i>801){glow(x,y,3,0xffff,a/2);continue;}
 blend(x,y,0xffff,a);
 if(p.d>.27f)blend(x+1,y,0xf7ff,a*2/3);
 if(p.d>.52f)blend(x,y+1,0xffff,a/2);
 if(p.d>.79f)blend(x-1,y+(i&1),0xe7ff,a/2);
 }
}
void sky(float t){
 for(int x=62;x<389;x++){
 float y0=101-.206f*(x-105)+14*sinf(.033f*x+t*.53f)+6*cosf(.08f*x-t*.79f);
 int a=int(12+4*cosf(.09f*x+t)+3*sinf(x*.4f-t));
 int first=int(y0)-32,last=int(y0)+47;if(first<21)first=21;  // nothing glows outside this band
 for(int y=first;y<145&&y<=last&&y<90+abs(x-288)*.65f;y++){
 if((x-233)*(x-233)+(y-233)*(y-233)>43500)continue;
 float d=y-y0;float fade=1-fabsf(d)/(d<0?31:9);
 if(fade>0)blend(x,y,0x17f5,int(a*fade*fade));
 if(fabsf(d-36)<10)blend(x,y,0x1638,int((1-fabsf(d-36)*.1f)*a*.52f));
 }}
 float f=fmodf(t,24.f);
 if(f>11&&f<11.52f)glow(219,114,100,0xceff,int(10+9*cosf((f-11)*26)));
 for(int k=0;k<11;k++)glow(int(182+65*sinf(t*.42f+k*5)),234+int(6*cosf(t+k)),22,0xb6bf,2);
}
}
void atmosphere(uint16_t* dst,uint16_t* base,int scene,float t,float dt,float wind,float pitch,float spin){
 out=dst;tm=t;
 int dx=int(4*wind),dy=int(2*pitch);
 // Everything that moves stays within 222 px of the center, so only that circle is redrawn.
 static int16_t glass[466],inner[466];static int lastScene[2]={-1,-1};static uint16_t* lastDst[2];
 int k=dst==lastDst[0]?0:dst==lastDst[1]?1:!lastDst[0]?0:1;  // two screen buffers take turns
 if(scene!=lastScene[k]||dst!=lastDst[k]){
 for(int y=0;y<466;y++){int q=(y-233)*(y-233);glass[y]=q<222*222?int(sqrtf(222.f*222.f-q)):0;inner[y]=y>=30&&y<436?int(sqrtf(210.f*210.f-q)):0;}
 memcpy(dst,base,466*466*2);lastScene[k]=scene;lastDst[k]=dst;
 }
 for(int y=0;y<466;y++){
 int g=glass[y],r=dx||dy?inner[y]:0;if(!g)continue;
 uint16_t *d=dst+466*y+233,*b=base+466*y+233;
 if(!r){memcpy(d-g,b-g,g*4);continue;}
 memcpy(d-g,b-g,(g-r)*2);memcpy(d-r,b+466*dy-r+dx,r*4);memcpy(d+r,b+r,(g-r)*2);
 }
 static const int lamps[3][16][2]={
 {{230,238},{230,109},{340,91},{79,234},{383,262},{160,88},{201,163},{272,158},{351,170}},
 {{45,285},{68,286},{137,285},{132,256},{178,226},{250,216},{278,216},{317,215},{384,161},{370,196},{406,230},{386,254},{357,275},{416,264},{363,123}},
 {{72,139},{87,139},{61,168},{115,185},{33,207},{70,227},{109,239},{80,274},{149,170},{174,250},{347,164},{353,200},{320,235},{409,167},{387,199},{405,233}}};
 if(scene==3)sky(t);
 else for(int j=0;j<16&&lamps[scene][j][0];j++){
   int x=lamps[scene][j][0]-dx,y=lamps[scene][j][1]-dy;
   int cols[]={0xfb98,0x4fff,0xfda6,0xc3ff};
   int c=scene==0?0x67bf:scene==1?0xfd65:cols[j%4];
   float u=.5f+.5f*cosf(t*(1.5f+j%4*.77f)-j*1.8f);
   int a=int(24*u*u*u);glow(x,y,scene==2?11:19,c,a/2);glow(x,y,3,65535,a);
   for(int k=-7;k<=7;k++){blend(x+k,y,65535,a/(abs(k)+1));blend(x,y+k,65535,a/(abs(k)+1));}
 }
 if(scene==1)for(int i=0;i<2;i++)for(int j=0;j<19;j++){
   float u=fmodf(t*.25f+j/19.f,1.f);
   glow(int((i?279:103)+u*(22+22*sinf(t+u*5)+wind*32)),int((i?163:207)-73*u),int(5+16*u),0xef5f,int(6*(1-u)));
 }
 static bool init=false;
 // Snow always falls down the screen, however the device is held. Only storms (spin) disturb it.
 for(int i=0;i<840;i++){
   Flake &p=snow[i];
   if(!init)p={rnd()*466,rnd()*407,0,0,rnd(),rnd()*6.28f};
   float z=p.d,s=spin*(.5f+z*.6f),a=p.phase+t*1.35f;
   p.vx+=dt*((231-p.y)*s*1.36f+50*s*cosf(a)-2.5f*p.vx);
   p.vy+=dt*((p.x-233)*s*1.12f+s*(74*sinf(a)-96)-2.35f*p.vy);
   p.x+=dt*(p.vx+8*sinf(a)+9*sinf(t*.81f+z));p.y+=dt*(p.vy+14+17*z);
   float floor=335+z*80;
   if(p.y>floor&&s<.32f){
     p.y=floor;if(rnd()<dt*.62f){p.y=12;p.x=20+426*rnd();p.vx=p.vy=0;}
   }
   if(p.x<-5||p.x>470||p.y<-6||p.y>469){p.x=466*rnd();p.y=9;p.vx=p.vy=0;}
 }
 init=true;drawSnow(0,545);
}
void foreground(){drawSnow(545,840);}
