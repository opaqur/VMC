/* VMC 0.2 - standalone Vita launcher; no changes to system files. */
#include <psp2/ctrl.h>
#include <psp2/io/dirent.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/appmgr.h>
#include <psp2/power.h>
#include <psp2/rtc.h>
#include <vita2d.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <math.h>
#include <ctype.h>

#define C(r,g,b,a) RGBA8(r,g,b,a)
#define MAX_APPS 512
#define COUNT(a) ((int)(sizeof(a)/sizeof((a)[0])))
typedef struct { char id[16], title[160]; int utility; vita2d_texture *art; int full, tried; } App;
static App apps[MAX_APPS];
static int total, scan_error, indices[MAX_APPS], nview, selected, tab=4, list_mode, detail;
static float scroll, t;
static vita2d_font *font;
static vita2d_pgf *fallback;
static char status[160];
static int status_frames;
static const char *tabs[]={"settings","photos","music","video","games","apps","browser"};
static const char *subtitles[]={"System settings","Photos","Music","Videos","","Applications","Internet browser"};
static const char *uris[]={"settings_dlg:","photo:","music:","video:",NULL,NULL,"wbapp0:"};
static void notice(const char *s){snprintf(status,sizeof(status),"%s",s);status_frames=360;}
static uint16_t u16(const unsigned char *p){return (uint16_t)p[0]|((uint16_t)p[1]<<8);}
static uint32_t u32(const unsigned char *p){return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
static void clean_title(char *s){for(unsigned char *p=(unsigned char*)s;*p;p++)if(*p<32||*p==127)*p=' ';}
static int get_sfo(const char *path,char *title,size_t cap){
 FILE *f=fopen(path,"rb"); if(!f)return 0;
 unsigned char b[16384];size_t n=fread(b,1,sizeof(b),f);fclose(f);
 if(n<20||u32(b)!=0x46535000)return 0;
 uint32_t keys=u32(b+8),data=u32(b+12),cnt=u32(b+16);
 if(keys>=n||data>=n||cnt>(n-20)/16)return 0;
 int found=0;
 for(uint32_t i=0;i<cnt;i++){
  const unsigned char *e=b+20+i*16;size_t k=(size_t)keys+u16(e),off=(size_t)data+u32(e+12);uint32_t len=u32(e+4);
  if(k>=n||off>=n||!len||len>n-off||!memchr(b+k,0,n-k))continue;
  int match=!strcmp((char*)b+k,"TITLE"); if(!match && (found||strcmp((char*)b+k,"STITLE")))continue;
  size_t m=0;while(m<len&&m+1<cap&&b[off+m])m++;
  if(m){memcpy(title,b+off,m);title[m]=0;clean_title(title);found=1;if(match)break;}
 }
 return found;
}
static int valid_id(const char *s){if(strlen(s)!=9)return 0;for(int i=0;i<9;i++)if(!isalnum((unsigned char)s[i]))return 0;return 1;}
static int is_util(const App *a){static const char *words[]={"vitashell","vitadb","autoplugin","adrenaline","retroarch","pkgj","sharkf00d","psvshell","settings","homebrew browser","custom themes","content manager"};char b[160];snprintf(b,sizeof(b),"%s",a->title);for(char *p=b;*p;p++)*p=tolower((unsigned char)*p);for(int i=0;i<COUNT(words);i++)if(strstr(b,words[i]))return 1;return 0;}
static int cmp(const void *x,const void *y){return strcasecmp(((const App*)x)->title,((const App*)y)->title);}
static void scan(void){
 const char *roots[]={"ux0:app","uma0:app","imc0:app","grw0:app"};total=0;scan_error=0;
 for(int r=0;r<COUNT(roots);r++){
  SceUID d=sceIoDopen(roots[r]);if(d<0){if(r==0)scan_error=d;continue;}
  SceIoDirent e;memset(&e,0,sizeof(e));
  while(total<MAX_APPS&&sceIoDread(d,&e)>0){
   const char *id=e.d_name;if(!valid_id(id)||!strcmp(id,"VMC000001")||!strncmp(id,"NPXS",4))continue;
   int dup=0;for(int i=0;i<total;i++)if(!strcmp(id,apps[i].id)){dup=1;break;}if(dup)continue;
   App a={0};char path[256];snprintf(a.id,sizeof(a.id),"%s",id);snprintf(a.title,sizeof(a.title),"%s",id);
   snprintf(path,sizeof(path),"ur0:appmeta/%s/param.sfo",id);
   if(!get_sfo(path,a.title,sizeof(a.title))){snprintf(path,sizeof(path),"%s/%s/sce_sys/param.sfo",roots[r],id);if(!get_sfo(path,a.title,sizeof(a.title)))continue;}
   a.utility=is_util(&a);apps[total++]=a;
  }sceIoDclose(d);
 }qsort(apps,total,sizeof(App),cmp);
}
static void view(void){nview=0;selected=0;scroll=0;detail=0;if(tab==4||tab==5)for(int i=0;i<total;i++)if(tab==5||!apps[i].utility)indices[nview++]=i;}
static void rect(float x,float y,float w,float h,unsigned c){vita2d_draw_rectangle(x,y,w,h,c);}
static void quad(float x0,float y0,float x1,float y1,float x2,float y2,float x3,float y3,unsigned top,unsigned bottom){
 vita2d_color_vertex *v=vita2d_pool_memalign(4*sizeof(*v),8);if(!v)return;
 v[0]=(vita2d_color_vertex){x0,y0,.5f,top};v[1]=(vita2d_color_vertex){x1,y1,.5f,top};v[2]=(vita2d_color_vertex){x2,y2,.5f,bottom};v[3]=(vita2d_color_vertex){x3,y3,.5f,bottom};vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,v,4);
}
static void grad(float x,float y,float w,float h,unsigned a,unsigned b){quad(x,y,x+w,y,x,y+h,x+w,y+h,a,b);}
static int width(int sz,const char *s){return font?vita2d_font_text_width(font,sz,s):fallback?vita2d_pgf_text_width(fallback,sz/20.f,s):0;}
static void txt(int x,int y,int sz,unsigned c,const char *s){if(font)vita2d_font_draw_text(font,x,y,c,sz,s);else if(fallback)vita2d_pgf_draw_text(fallback,x,y,c,sz/20.f,s);}
static void mid(float x,int y,int sz,unsigned c,const char *s){txt((int)(x-width(sz,s)/2.f),y,sz,c,s);}
static void fit(char *out,size_t cap,const char *s,int sz,int max){snprintf(out,cap,"%s",s);if(width(sz,out)<=max)return;size_t n=strlen(out);while(n&&width(sz,out)>max-18){do{n--;}while(n&&((unsigned char)out[n]&0xc0)==0x80);out[n]=0;}if(n+4<=cap)strcat(out,"...");}
static vita2d_texture *load_art(App *a){
 if(a->tried)return a->art;a->tried=1;char p[256];
 snprintf(p,sizeof(p),"ux0:data/VMC/covers/%s.png",a->id);a->art=vita2d_load_PNG_file(p);if(a->art)a->full=1;
 if(!a->art){snprintf(p,sizeof(p),"ux0:data/VMC/covers/%s.jpg",a->id);a->art=vita2d_load_JPEG_file(p);if(a->art)a->full=1;}
 const char *roots[]={"ur0:appmeta","ux0:app","uma0:app","imc0:app","grw0:app"};
 for(int i=0;!a->art&&i<COUNT(roots);i++){
  snprintf(p,sizeof(p),"%s/%s/%sicon0.png",roots[i],a->id,i?"sce_sys/":"");a->art=vita2d_load_PNG_file(p);
 }
 if(a->art)vita2d_texture_set_filters(a->art,SCE_GXM_TEXTURE_FILTER_LINEAR,SCE_GXM_TEXTURE_FILTER_LINEAR);return a->art;
}
/* Keep only nearby textures in memory. Synchronize before freeing GPU resources. */
static void cache(void){int changed=0;for(int i=0;i<total;i++){int keep=0;if(tab==4||tab==5)for(int j=selected-3;j<=selected+3;j++)if(j>=0&&j<nview&&indices[j]==i)keep=1;if(!keep&&apps[i].tried){if(apps[i].art){if(!changed){vita2d_wait_rendering_done();changed=1;}vita2d_free_texture(apps[i].art);}apps[i].art=NULL;apps[i].tried=0;apps[i].full=0;}}
 if(tab==4||tab==5)for(int j=selected-3;j<=selected+3;j++)if(j>=0&&j<nview)load_art(&apps[indices[j]]);
}
static void texquad(vita2d_texture *tex,float x,float y,float w,float h,float tilt,float u0,float v0,float u1,float v1,unsigned color){
 if(!tex)return;vita2d_texture_vertex *v=vita2d_pool_memalign(4*sizeof(*v),8);if(!v)return;
 v[0]=(vita2d_texture_vertex){x,y,.5f,u0,v0};v[1]=(vita2d_texture_vertex){x+w,y+tilt,.5f,u1,v0};v[2]=(vita2d_texture_vertex){x,y+h,.5f,u0,v1};v[3]=(vita2d_texture_vertex){x+w,y+h-tilt,.5f,u1,v1};vita2d_draw_array_textured(tex,SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,v,4,color);
}
static void bg(void){
 grad(0,0,960,544,C(3,17,38,255),C(8,46,77,255));
 for(int k=0;k<2;k++)for(int i=0;i<40;i++){
  float x=i*25.f-25,x2=x+25;
  float y=330+55*k+75*sinf(x*.004f+t*.21f+k*.8f),y2=330+55*k+75*sinf(x2*.004f+t*.21f+k*.8f);
  quad(x,y-80,x2,y2-80,x,y,x2,y2,C(47,170,217,0),C(65,185,221,21));
  quad(x,y,x2,y2,x,y+72,x2,y2+72,C(65,185,221,21),C(44,109,170,0));
  vita2d_draw_line(x,y,x2,y2,C(145,220,243,22));
 }
 for(int i=0;i<16;i++){float x=fmodf(i*137.7f+t*(1+i%3),960),y=80+fmodf(i*71.f+10*sinf(t*.21f+i)+20,420);vita2d_draw_fill_circle(x,y,1.f+(i%2)*.5f,C(168,229,255,24+(i%4)*8));}
}
static void draw_case(App *a,float d,float cx0,float base,float factor){
 float ad=fabsf(d);if(ad>3.2f)return;float s=factor*(1.f-fminf(ad,3.f)*.11f),h=252*s,w=179*s*(1.f-fminf(ad,2.5f)*.09f),cx=cx0+d*185,y=base-h-(ad<.5f?8*(1-ad*2):0),x=cx-w/2,side=10*s,tilt=fminf(ad,2.f)*5*s;
 unsigned white=C(255,255,255,255);int left=d<=0;
 /* shadow, translucent blue spine, beveled edges */
 quad(x-14,base-2,x+w+14,base-2,x-3,base+27,x+w+3,base+27,C(0,9,28,125),C(0,9,28,0));
 if(left)quad(x-side,y+6,x,y,x-side,y+h+6,x,y+h,C(21,84,146,255),C(4,30,73,255));
 else quad(x+w,y+tilt,x+w+side,y+tilt+6,x+w,y+h-tilt,x+w+side,y+h-tilt+6,C(25,91,152,255),C(5,31,76,255));
 quad(x,y,x+w,y+tilt,x,y+h,x+w,y+h-tilt,C(72,149,211,255),C(9,49,113,255));
 float ix=x+5*s,iy=y+5*s,iw=w-10*s,ih=h-10*s;
 quad(ix,iy,ix+iw,iy+tilt,ix,iy+ih,ix+iw,iy+ih-tilt,C(5,25,51,255),C(3,11,23,255));
 if(a->art&&a->full){texquad(a->art,ix,iy,iw,ih,tilt,0,0,1,1,white);texquad(a->art,ix,base+3,iw,23*s,0,0,1,1,.86f,C(255,255,255,38));}
 else{
  float bar=27*s;quad(ix,iy,ix+iw,iy+tilt,ix,iy+bar,ix+iw,iy+bar+tilt,C(26,93,161,255),C(5,47,104,255));
  mid(cx,(int)(iy+19*s), (int)fmaxf(9,15*s),C(239,248,255,255),"PS VITA");
  if(a->art){float boxw=iw-16*s,boxh=ih-bar-53*s;float aw=vita2d_texture_get_width(a->art),ah=vita2d_texture_get_height(a->art);float z=fminf(boxw/aw,boxh/ah);float tw=aw*z,th=ah*z;texquad(a->art,cx-tw/2,iy+bar+8*s+(boxh-th)/2,tw,th,tilt*.4f,0,0,1,1,white);}
  char b[160];int fs=(int)fmaxf(10,15*s);fit(b,sizeof(b),a->title,fs,(int)iw-8);mid(cx,(int)(y+h-25*s),fs,white,b);mid(cx,(int)(y+h-11*s),(int)fmaxf(8,10*s),C(155,184,204,255),a->id);
 }
 /* Glass film highlight and fine edge glints; a subtle reflection below shelf. */
 quad(ix,iy,ix+iw,iy+tilt,ix,iy+ih*.22f,ix+iw,iy+ih*.11f+tilt,C(210,240,255,30),C(210,240,255,0));
 vita2d_draw_line(x,y,x+w,y+tilt,C(191,227,252,150));vita2d_draw_line(x,y,x,y+h,C(128,200,244,90));
 if(ad<.5f)vita2d_draw_line(x+3,y+h-2,x+w-3,y+h-tilt-2,C(139,217,252,210));
}
static void header(void){
 char clock[40];SceDateTime dt;int bat=scePowerGetBatteryLifePercent();if(sceRtcGetCurrentClockLocalTime(&dt)>=0)snprintf(clock,sizeof(clock),"%02d:%02d   %d%%",dt.hour,dt.minute,bat);else snprintf(clock,sizeof(clock),"%d%%",bat);
 txt(32,42,34,C(244,249,255,255),"VMC");txt(123,40,15,C(142,187,217,255),"vita media center");txt(930-width(17,clock),40,17,C(207,228,245,255),clock);
 txt(30,91,17,C(156,190,215,255),"L");txt(920,91,17,C(156,190,215,255),"R");
 for(int i=0;i<COUNT(tabs);i++){float x=95+i*128;mid(x,91,21,i==tab?C(251,254,255,255):C(132,172,201,255),tabs[i]);if(i==tab){grad(x-40,100,80,2,C(137,224,254,255),C(137,224,254,255));}}
}
static void collection(void){
 if(!nview){mid(480,252,25,C(230,242,252,255),"No installed titles found");mid(480,285,16,C(165,203,229,255),scan_error<0?"Enable Unsafe Homebrew and reopen VMC":"Install a game or press SELECT to refresh");return;}
 App *a=&apps[indices[selected]];
 if(list_mode||tab==5){int first=selected-3;if(first<0)first=0;if(first>nview-7)first=nview>7?nview-7:0;for(int j=first;j<nview&&j<first+7;j++){float y=139+(j-first)*44;App *g=&apps[indices[j]];if(j==selected)grad(35,y,510,41,C(87,173,221,50),C(55,118,180,18));if(g->art){float tw=vita2d_texture_get_width(g->art),th=vita2d_texture_get_height(g->art),s=fminf(33/tw,33/th);vita2d_draw_texture_scale(g->art,46+(33-tw*s)/2,y+3, s,s);}char b[160];fit(b,sizeof(b),g->title,19,448);txt(89,y+27,19,j==selected?C(255,255,255,255):C(179,208,228,255),b);}draw_case(a,0,741,403,1.04f);}
 else{grad(20,385,920,21,C(115,193,224,30),C(115,193,224,0));quad(22,385,938,385,0,422,960,422,C(120,185,214,21),C(61,127,180,0));rect(22,385,916,1,C(160,220,242,100));int lo=selected-3,hi=selected+3;if(lo<0)lo=0;if(hi>=nview)hi=nview-1;int order[7],n=0;for(int j=lo;j<=hi;j++)order[n++]=j;for(int i=0;i<n;i++)for(int j=i+1;j<n;j++)if(fabsf(order[i]-scroll)<fabsf(order[j]-scroll)){int v=order[i];order[i]=order[j];order[j]=v;}for(int j=0;j<n;j++)draw_case(&apps[indices[order[j]]],order[j]-scroll,480,384,1);}
 char b[160],sub[80];fit(b,sizeof(b),a->title,29,870);mid(480,456,29,C(241,249,255,255),b);snprintf(sub,sizeof(sub),"%s     /     %d of %d",a->id,selected+1,nview);mid(480,483,15,C(145,186,214,255),sub);
}
static void media(void){grad(160,179,640,170,C(121,190,226,27),C(34,79,134,15));rect(160,179,640,1,C(156,219,246,65));mid(480,247,35,C(245,251,255,255),subtitles[tab]);mid(480,289,18,C(160,199,225,255),"Open original PS Vita application");mid(480,325,17,C(226,242,252,255),"X   Open");}
static void launch(void){char uri[128];if(tab==4||tab==5){if(!nview)return;snprintf(uri,sizeof(uri),"psgm:play?titleid=%s",apps[indices[selected]].id);}else{if(!uris[tab])return;snprintf(uri,sizeof(uri),"%s",uris[tab]);}int rc=sceAppMgrLaunchAppByUri(0xFFFFF,uri);if(rc<0){char b[100];snprintf(b,sizeof(b),"Launch error: 0x%08X",(unsigned)rc);notice(b);}else notice("Opening application...");}
static void clear_cache(void){vita2d_wait_rendering_done();for(int i=0;i<total;i++)if(apps[i].art)vita2d_free_texture(apps[i].art);memset(apps,0,sizeof(apps));}
int main(void){
 if(vita2d_init()<0)return 1;vita2d_set_vblank_wait(1);font=vita2d_load_font_file("app0:font.ttf");if(!font)fallback=vita2d_load_default_pgf();sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);scan();view();cache();
 unsigned prev=0;int held=0,repeat=0;SceCtrlData pad={0};
 while(1){
  sceCtrlPeekBufferPositive(0,&pad,1);unsigned p=pad.buttons&~prev;prev=pad.buttons;
  if(p&SCE_CTRL_START)break;
  if(p&SCE_CTRL_LTRIGGER){tab=(tab+COUNT(tabs)-1)%COUNT(tabs);view();}
  if(p&SCE_CTRL_RTRIGGER){tab=(tab+1)%COUNT(tabs);view();}
  if(p&SCE_CTRL_CIRCLE){if(detail)detail=0;else{tab=4;view();}}
  if(p&SCE_CTRL_SELECT){clear_cache();scan();view();notice("Library refreshed");}
  if((tab==4||tab==5)&&nview){int dir=0;if((pad.buttons&(SCE_CTRL_LEFT|SCE_CTRL_UP))||pad.lx<55||pad.ly<55)dir=-1;else if((pad.buttons&(SCE_CTRL_RIGHT|SCE_CTRL_DOWN))||pad.lx>200||pad.ly>200)dir=1;
   if(dir!=held){held=dir;repeat=0;}else if(dir)repeat++;
   if(dir&&(repeat==0||(repeat>18&&(repeat-19)%7==0))){selected+=dir;if(selected<0)selected=0;if(selected>=nview)selected=nview-1;}
   if(p&SCE_CTRL_SQUARE)list_mode=!list_mode;if(p&SCE_CTRL_TRIANGLE)detail=!detail;
  }
  if(p&SCE_CTRL_CROSS)launch();cache();scroll+=(selected-scroll)*.18f;t+=1.f/60;
  vita2d_start_drawing();vita2d_clear_screen();bg();header();if(tab==4||tab==5)collection();else media();
  if(detail&&nview&&(tab==4||tab==5)){App *a=&apps[indices[selected]];rect(170,192,620,143,C(5,19,38,245));char b[160];fit(b,sizeof(b),a->title,23,580);mid(480,238,23,C(255,255,255,255),b);mid(480,273,17,C(175,215,238,255),a->id);mid(480,305,15,C(169,204,226,255),"O  Close     X  Play");}
  rect(32,504,896,1,C(120,176,211,65));if(status_frames>0){txt(32,530,16,C(246,222,165,255),status);status_frames--;}else txt(32,530,15,C(171,200,223,255),"L/R  Sections     X  Open     Square  View     Select  Refresh     Start  Exit");txt(864,530,15,C(117,161,193,255),"0.2");
  vita2d_end_drawing();vita2d_swap_buffers();
 }
 clear_cache();if(font)vita2d_free_font(font);if(fallback)vita2d_free_pgf(fallback);vita2d_fini();sceKernelExitProcess(0);return 0;
}
