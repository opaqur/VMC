/* VMC 0.1 - safe standalone visual prototype. No system modifications. */
#include <psp2/ctrl.h>
#include <psp2/kernel/processmgr.h>
#include <vita2d.h>
#include <math.h>
#include <stdio.h>
#include <stdint.h>
#include <string.h>

#define C(r,g,b,a) RGBA8(r,g,b,a)
static vita2d_pgf *font;
static const char *tabs[]={"settings","photos","music","video","games","apps"};
static const char *names[]={"Manhunt","Silent Hill 3","Gravity Rush","WALL-E","GTA San Andreas"};
static const char *types[]={"PORT","PORT","PS VITA","PSP","PORT"};
static const unsigned int covers[]={C(90,99,73,255),C(133,91,68,255),C(67,108,144,255),C(161,116,67,255),C(83,116,78,255)};
static void rect(float x,float y,float w,float h,unsigned int c){vita2d_draw_rectangle(x,y,w,h,c);}
static void quad(float x0,float y0,float x1,float y1,float x2,float y2,float x3,float y3,unsigned int top,unsigned int bottom){
    vita2d_color_vertex v[4]={{x0,y0,0.5f,top},{x1,y1,0.5f,top},{x2,y2,0.5f,bottom},{x3,y3,0.5f,bottom}};
    vita2d_color_vertex *gpu = (vita2d_color_vertex *)vita2d_pool_memalign(sizeof(v), 8);
    if(gpu){memcpy(gpu,v,sizeof(v));vita2d_draw_array(SCE_GXM_PRIMITIVE_TRIANGLE_STRIP,gpu,4);}
}
static void text(int x,int y,float s,unsigned int color,const char *str){if(font)vita2d_pgf_draw_text(font,x,y,color,s,str);}
static void center(float x,int y,float s,unsigned int color,const char *str){if(font)text((int)(x-vita2d_pgf_text_width(font,s,str)/2.0f),y,s,color,str);}
static void background(float t){
    quad(0,0,960,0,0,544,960,544,C(4,16,43,255),C(9,66,111,255));
    for(int k=0;k<3;k++){
        for(int i=0;i<32;i++){
            float x=i*32.0f-32, x2=x+32;
            float y=330+38*k+72*sinf(x*.005f+t*.24f+k*.8f);
            float y2=330+38*k+72*sinf(x2*.005f+t*.24f+k*.8f);
            quad(x,y-35,x2,y2-35,x,y+22,x2,y2+22,C(60,207,243,0),C(47,166,232,16));
            quad(x,y+22,x2,y2+22,x,y+75,x2,y2+75,C(56,182,235,16),C(26,116,200,0));
            vita2d_draw_line(x,y+22,x2,y2+22,C(118,217,250,35));
        }
    }
    for(int i=0;i<22;i++){
        float x=fmodf(i*137.7f+t*(2+(i%4)),960), y=90+fmodf(i*71.0f+12*sinf(t*.3f+i)+20,380);
        vita2d_draw_fill_circle(x,y,1.5f+(i%3)*.5f,C(160,234,255,45+(i%4)*12));
    }
}
static void box(float d,int i,float origin){
    float a=fabsf(d); if(a>2.8f)return;
    float s=1.0f-fminf(a,2.5f)*.13f;
    float w=150*s,h=210*s, cx=origin+d*169, y=375-h;
    float x=cx-w/2, side=12*s, tilt=d*5;
    quad(x-8,379,x+w+8,379,x+5,430,x+w-5,430,C(56,147,218,55),C(56,147,218,0));
    if(a<.5f)rect(x-4,y-4,w+8,h+8,C(112,213,255,100));
    quad(x-side,y+7,x,y,x-side,y+h+7,x,y+h,C(8,50,113,255),C(5,24,75,255));
    quad(x,y,x+w,y+tilt,x,y+h,x+w,y+h-tilt,C(52,153,236,255),C(4,61,145,255));
    rect(x+5,y+6,w-10,h-12,C(8,62,131,255));
    rect(x+8,y+30*s,w-16,h-37*s,covers[i]);
    quad(x+8,y+30*s,x+w-8,y+30*s,x+8,y+h-7,x+w-8,y+h-7,C(0,0,0,0),C(0,0,0,190));
    vita2d_draw_fill_circle(cx,y+h*.46f,w*.25f,C(220,235,239,24));
    quad(x+5,y+4,x+w-5,y+4,x+5,y+30*s,x+w-5,y+30*s,C(173,224,255,70),C(173,224,255,0));
    center(cx,(int)(y+22*s),.72f*s,C(255,255,255,255),"PS VITA");
    if(i==4){center(cx,(int)(y+h-28*s),.63f*s,C(255,255,255,255),"GTA");center(cx,(int)(y+h-12*s),.63f*s,C(255,255,255,255),"San Andreas");}
    else center(cx,(int)(y+h-16*s),.68f*s,C(255,255,255,255),names[i]);
}
int main(void){
    if(vita2d_init()<0)return 1;
    vita2d_set_vblank_wait(1); font=vita2d_load_default_pgf();
    int selected=1,tab=4,list=0; float position=1.0f,t=0; unsigned int prev=0;
    SceCtrlData pad;
    for(;;){
        sceCtrlPeekBufferPositive(0,&pad,1); unsigned int pressed=pad.buttons & ~prev; prev=pad.buttons;
        if(pressed&SCE_CTRL_START)break;
        if(pressed&SCE_CTRL_LTRIGGER)tab=(tab+5)%6;
        if(pressed&SCE_CTRL_RTRIGGER)tab=(tab+1)%6;
        if(tab==4){
            if((pressed&(SCE_CTRL_LEFT|SCE_CTRL_UP))&&selected>0)selected--;
            if((pressed&(SCE_CTRL_RIGHT|SCE_CTRL_DOWN))&&selected<4)selected++;
            if(pressed&SCE_CTRL_SQUARE)list=!list;
        }
        if(pressed&SCE_CTRL_CIRCLE)tab=4;
        position+=(selected-position)*.17f; t+=1.0f/60.0f;
        vita2d_start_drawing();vita2d_clear_screen();background(t);
        text(35,47,1.55f,C(242,250,255,255),"VMC");text(132,45,.8f,C(170,214,246,255),"vita media center");
        text(821,44,.8f,C(195,228,255,255),"0.1 PREVIEW");
        for(int i=0;i<6;i++){
            float x=108+i*149; center(x,103,1.05f,i==tab?C(255,255,255,255):C(138,181,215,255),tabs[i]);
            if(i==tab)rect(x-48,113,96,2,C(142,231,255,230));
        }
        if(tab==4){
            if(!list){
                quad(30,375,930,375,0,416,960,416,C(156,227,255,63),C(74,151,201,14));rect(30,375,900,2,C(162,235,255,155));
                int order[5]={0,1,2,3,4};
                for(int i=0;i<5;i++)for(int j=i+1;j<5;j++)if(fabsf(order[i]-position)<fabsf(order[j]-position)){int a=order[i];order[i]=order[j];order[j]=a;}
                for(int k=0;k<5;k++){int i=order[k];box(i-position,i,480);}
            }else{
                for(int i=0;i<5;i++){int y=155+i*50;if(i==selected)rect(56,y-26,475,45,C(100,190,242,70));text(72,y,1.05f,C(240,248,255,255),names[i]);}
                box(0,selected,730);
            }
            center(480,462,1.45f,C(244,252,255,255),names[selected]);
            center(480,487,.75f,C(170,212,245,255),types[selected]);
        }else{
            quad(205,190,755,190,205,355,755,355,C(154,223,255,45),C(35,107,167,45));
            center(480,261,1.8f,C(240,250,255,255),tabs[tab]);
            center(480,310,.85f,C(175,210,235,255),"Native app integration - next build");
        }
        rect(35,505,890,1,C(182,230,255,60));
        text(35,530,.72f,C(201,225,246,255),"L/R Sections   D-pad Browse   Square View   Start Exit");
        vita2d_end_drawing();vita2d_swap_buffers();
    }
    vita2d_wait_rendering_done();if(font)vita2d_free_pgf(font);vita2d_fini();sceKernelExitProcess(0);return 0;
}
