/* SPDX-License-Identifier: MIT
 * Deterministic stock Charade component captures through ESCapade GL/EGL.
 * No synthetic pixels: PPM files are glReadPixels, flipped vertically. */
#define CHARADE_IMPLEMENTATION
#define CHARADE_IMPLEMENTATION_ONCE
#define CHARADE_COMPACT_IMPLEMENTED
#define CHARADE_DAMAGE_IMPLEMENTED
#include "charade.h"
#include "charade_components.h"
#include "escapade/escapade.h"
#include "escapade/escapade_renderer.h"
#include "escapade/escapade_font.h"
#include <dlfcn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#define CHECK(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); exit(1); } } while(0)
#define OK(x) CHECK((x)==CHARADE_OK)
#define S(s) {s,sizeof(s)-1u}
typedef void *P; typedef unsigned U; typedef int I;
static P lib; static P (*getproc)(const char *);
static P loader(const char *name){return getproc(name);}
#define FN(ret,name,args,source) ret (*name) args; do { P v=(source); CHECK(v); _Static_assert(sizeof name==sizeof v,"ABI"); memcpy(&name,&v,sizeof v); } while(0)
#define EGL(ret,name,args) FN(ret,name,args,dlsym(lib,#name))
#define GL(ret,name,args) FN(ret,name,args,loader(#name))
static charade_style fg(uint32_t rgb){return charade_style_fg(charade_style_new(),charade_color_rgb((uint8_t)(rgb>>16),(uint8_t)(rgb>>8),(uint8_t)rgb));}
static charade_color rgb(uint32_t c){return charade_color_rgb((uint8_t)(c>>16),(uint8_t)(c>>8),(uint8_t)c);}
static charade_style bg(charade_style s,uint32_t c){return charade_style_bg(s,rgb(c));}
static charade_style normal,muted,accent,selected,outline;
static const uint32_t colors[]={0xff6ad5,0xc774e8,0xad8cff,0x8795e8,0x94d0ff};
static charade_color dream(double t){if(t<0)t=0;if(t>1)t=1;double z=t*4;unsigned j=(unsigned)z;if(j>3)j=3;double f=z-j;unsigned v[3];for(unsigned k=0;k<3;++k){unsigned shift=(2-k)*8;v[k]=(unsigned)((1-f)*((colors[j]>>shift)&255u)+f*((colors[j+1]>>shift)&255u)+0.5);}return charade_color_rgb((uint8_t)v[0],(uint8_t)v[1],(uint8_t)v[2]);}
static void text(charade_canvas *c,unsigned x,unsigned y,const char *s,charade_style style){OK(charade_canvas_draw_text(c,x,y,s,strlen(s),style,NULL));}
static void border(charade_canvas *c,unsigned x,unsigned y,unsigned w,unsigned h){text(c,x,y,"╭",outline);text(c,x+w-1,y,"╮",outline);text(c,x,y+h-1,"╰",outline);text(c,x+w-1,y+h-1,"╯",outline);for(unsigned i=1;i+1<w;++i){text(c,x+i,y,"─",outline);text(c,x+i,y+h-1,"─",outline);}for(unsigned i=1;i+1<h;++i){text(c,x,y+i,"│",outline);text(c,x+w-1,y+i,"│",outline);}}
static void band(charade_canvas *c,unsigned x,unsigned y,unsigned w){for(unsigned i=0;i<w;++i){charade_cell *a=&c->cells[y*c->stride+x+i];a->style=charade_style_bg(fg(0x262334),dream((double)i/(w-1u)));}}
static const charade_str tabs_names[]={S("Overview"),S("Activity"),S("Logs"),S("Settings")};
static const charade_str spin_frames[]={S("⠋"),S("⠙"),S("⠹"),S("⠸"),S("⠼"),S("⠴"),S("⠦"),S("⠧"),S("⠇"),S("⠏")};
static const charade_table_column cols[]={ {S("Rank"),4},{S("City"),13},{S("Country"),12},{S("Population"),10} };
static const charade_str cells[][4]={{S("1"),S("Tokyo"),S("Japan"),S("37,274,000")},{S("2"),S("Delhi"),S("India"),S("32,065,760")},{S("3"),S("Shanghai"),S("China"),S("28,516,904")},{S("4"),S("Dhaka"),S("Bangladesh"),S("22,478,116")},{S("5"),S("São Paulo"),S("Brazil"),S("22,429,800")},{S("6"),S("Mexico City"),S("Mexico"),S("22,085,140")},{S("7"),S("Cairo"),S("Egypt"),S("21,750,020")}};
static const charade_table_row rows[]={ {cells[0],4,1},{cells[1],4,2},{cells[2],4,3},{cells[3],4,4},{cells[4],4,5},{cells[5],4,6},{cells[6],4,7} };
static const charade_list_item items[]={ {S("Dream"),S("Pink / lavender / ice"),1,true},{S("Sunset"),S("Teal / coral / gold"),2,true},{S("Midnight"),S("Indigo / moonlight"),3,true},{S("Daybreak"),S("Peach / rose"),4,true} };
static const charade_file_entry files[]={ {S("assets"),1,true,false},{S("include"),2,true,false},{S("src"),3,true,false},{S("README.md"),4,false,false},{S("CMakeLists.txt"),5,false,false} };
static const char *doc="[09:41]  Session opened\n[09:42]  Connected to host\n[09:43]  Atlas ready\n[09:44]  Frame committed\n[09:45]  Resources cached\n[09:46]  No pending changes\n[09:47]  Standing by";
static void component(const char *name,charade_canvas *c,unsigned x,unsigned y,unsigned frame,unsigned total){
    double phase=(double)frame/(double)total; double ease=(1-cos(phase*6.283185307179586))*0.5;
    if(!strcmp(name,"spinner")){charade_spinner a;OK(charade_spinner_init(&a,spin_frames,10,100));a.style=accent;OK(charade_spinner_step(&a,frame*100));OK(charade_spinner_view(&a,c,x,y));}
    else if(!strcmp(name,"timer")){charade_timer_component a;OK(charade_timer_component_init(&a,1,5000,100));OK(charade_timer_component_start(&a));OK(charade_timer_component_step(&a,(uint64_t)frame*100));OK(charade_timer_component_view(&a,c,x,y));}
    else if(!strcmp(name,"stopwatch")){charade_stopwatch a;OK(charade_stopwatch_init(&a,2));OK(charade_stopwatch_start(&a));OK(charade_stopwatch_step(&a,(uint64_t)frame*100));OK(charade_stopwatch_view(&a,c,x,y));}
    else if(!strcmp(name,"progress")){charade_progress a;OK(charade_progress_init(&a,43));a.gradient=true;a.gradient_from=rgb(colors[0]);a.gradient_to=rgb(colors[4]);a.empty_style=fg(0x49445b);a.percent_style=normal;OK(charade_progress_set(&a,ease));OK(charade_progress_view(&a,c,x,y));unsigned n=(unsigned)(ease*38+0.5);for(unsigned i=0;i<n;++i)c->cells[y*c->stride+x+i].style=charade_style_fg(normal,dream((double)i/37));}
    else if(!strcmp(name,"tabs")){charade_tabs a;OK(charade_tabs_init(&a,tabs_names,4));a.active=(frame*4/total)%4;a.active_style=selected;a.inactive_style=muted;OK(charade_tabs_view(&a,c,x,y));unsigned at=x;for(size_t i=0;i<a.active;++i)at+=(unsigned)tabs_names[i].len+4;band(c,at,y,(unsigned)tabs_names[a.active].len+2);}
    else if(!strcmp(name,"paginator")){charade_paginator a;OK(charade_paginator_init(&a,7,1));a.active_style=accent;a.inactive_style=fg(0x69627e);OK(charade_paginator_set_page(&a,(frame*7/total)%7));OK(charade_paginator_view(&a,c,x,y));}
    else if(!strcmp(name,"cursor")){charade_cursor a;OK(charade_cursor_init(&a));a.style=selected;OK(charade_cursor_focus(&a,true));OK(charade_cursor_step(&a,frame*100));text(c,x,y,"hello",normal);OK(charade_cursor_view(&a,c,x+5,y," ",1));}
    else if(!strcmp(name,"textinput")){charade_textinput a;char b[128];const char *s="straylight";size_t n=(size_t)(frame*12/total);if(n>strlen(s))n=strlen(s);OK(charade_textinput_init(&a,b,sizeof b));a.width=29;a.prompt=(charade_str)S("› ");a.prompt_style=accent;a.text_style=normal;a.placeholder_style=muted;a.placeholder=(charade_str)S("Search");a.cursor.style=selected;OK(charade_textinput_set(&a,s,n));OK(charade_cursor_focus(&a.cursor,true));OK(charade_cursor_step(&a.cursor,frame*100));border(c,x,y,34,3);OK(charade_textinput_view(&a,c,x+2,y+1));}
    else if(!strcmp(name,"textarea")){charade_textarea a;char b[256];const char *s="A little less ordinary.\nOne frame at a time.\nDream in color.";OK(charade_textarea_init(&a,b,sizeof b));a.width=31;a.height=4;a.text_style=normal;a.cursor.style=selected;OK(charade_textarea_set(&a,s,strlen(s)));OK(charade_cursor_focus(&a.cursor,true));OK(charade_cursor_step(&a.cursor,frame*100));border(c,x,y,35,6);OK(charade_textarea_view(&a,c,x+2,y+1));}
    else if(!strcmp(name,"list")){charade_list a;size_t vis[4];OK(charade_list_init(&a,items,4,vis,4));a.width=36;a.height=4;a.title_style=normal;a.description_style=muted;a.selected_style=accent;a.status_style=muted;a.selected=frame*4/total;OK(charade_list_view(&a,c,x,y));}
    else if(!strcmp(name,"table")){charade_table a;OK(charade_table_init(&a,cols,4,rows,7));a.height=8;a.selected=frame*7/total;a.header_style=muted;a.row_style=normal;a.selected_style=selected;border(c,x,y,46,10);OK(charade_table_view(&a,c,x+2,y+1));band(c,x+1,y+2+(unsigned)a.selected,44);}
    else if(!strcmp(name,"viewport")){charade_viewport a;OK(charade_viewport_init(&a,30,4));a.style=normal;OK(charade_viewport_set_content(&a,doc,strlen(doc)));OK(charade_viewport_scroll(&a,0,(int32_t)(frame*4/total)));border(c,x,y,34,6);OK(charade_viewport_view(&a,c,x+2,y+1));}
    else if(!strcmp(name,"filepicker")){charade_filepicker a;OK(charade_filepicker_init(&a,files,5));a.height=5;a.directory_style=fg(0x94d0ff);a.file_style=normal;a.selected_style=accent;a.selected=frame*5/total;OK(charade_filepicker_view(&a,c,x,y));}
    else if(!strcmp(name,"help")){charade_help a;charade_key_binding b[3]={0};b[0].enabled=b[1].enabled=b[2].enabled=true;b[0].help_key=(charade_str)S("↑/↓");b[0].help_description=(charade_str)S("move");b[1].help_key=(charade_str)S("enter");b[1].help_description=(charade_str)S("select");b[2].help_key=(charade_str)S("esc");b[2].help_description=(charade_str)S("back");OK(charade_help_init(&a,b,3));a.width=43;a.key_style=accent;a.description_style=normal;a.separator_style=muted;OK(charade_help_view(&a,c,x,y));}
    else CHECK(0);
}
static void kitchen(charade_canvas *c,unsigned f,unsigned n){
    component("tabs",c,3,1,f,n);component("table",c,3,3,f,n);component("filepicker",c,52,4,f,n);
    component("list",c,3,14,f,n);component("viewport",c,43,13,f,n);
    component("textarea",c,3,20,f,n);component("textinput",c,43,20,f,n);
    component("progress",c,43,24,f,n);component("stopwatch",c,43,26,f,n);
    component("timer",c,60,26,f,n);component("spinner",c,77,26,f,n);
    component("paginator",c,3,28,f,n);component("cursor",c,35,28,f,n);component("help",c,3,30,f,n);
}
static charade_status sink(void *ctx,const char *s,size_t n){esc_terminal_write(ctx,(const uint8_t *)s,n);return CHARADE_OK;}
static void run(const char *dir,const char *name,unsigned cols_,unsigned rows_,unsigned frames,unsigned font_size){
    EGL(P,eglGetPlatformDisplay,(U,P,const I *));EGL(U,eglInitialize,(P,I *,I *));EGL(U,eglBindAPI,(U));EGL(U,eglChooseConfig,(P,const I *,P *,I,I *));EGL(P,eglCreatePbufferSurface,(P,P,const I *));EGL(P,eglCreateContext,(P,P,P,const I *));EGL(U,eglMakeCurrent,(P,P,P,P));EGL(U,eglDestroyContext,(P,P));EGL(U,eglDestroySurface,(P,P));EGL(U,eglTerminate,(P));
    esc_font_set *font=esc_font_set_default((float)font_size,1);CHECK(font);float cw,ch;esc_font_set_metrics(font,&cw,&ch,NULL);I w=(I)(cw*cols_),h=(I)(ch*rows_);
    P d=eglGetPlatformDisplay(0x31dd,NULL,NULL);CHECK(d&&eglInitialize(d,NULL,NULL)&&eglBindAPI(0x30a2));I ca[]={0x3033,1,0x3040,8,0x3024,8,0x3023,8,0x3022,8,0x3021,8,0x3038};P cfg=NULL;I count=0;CHECK(eglChooseConfig(d,ca,&cfg,1,&count)&&count);I sa[]={0x3057,w,0x3056,h,0x3038},ga[]={0x3098,3,0x30fb,3,0x30fd,1,0x3038};P surf=eglCreatePbufferSurface(d,cfg,sa),ctx=eglCreateContext(d,cfg,NULL,ga);CHECK(surf&&ctx&&eglMakeCurrent(d,surf,surf,ctx));
    GL(void,glReadPixels,(I,I,I,I,U,U,void *));GL(U,glGetError,(void));GL(const unsigned char *,glGetString,(U));
    esc_options opt;esc_options_default(&opt);opt.cols=(I)cols_;opt.rows=(I)rows_;opt.color_bg=0x262334ff;opt.color_fg=0xece7f4ff;opt.cursor_blink=false;esc_terminal *t=esc_terminal_create(&opt);CHECK(t);esc_terminal_set_fonts(t,font);
    esc_renderer *r=esc_renderer_gl_create();CHECK(r);esc_renderer_opts ro={0};ro.fonts=font;ro.framebuffer_width=w;ro.framebuffer_height=h;ro.device_pixel_ratio=1;ro.cell_width_px=cw;ro.cell_height_px=ch;ro.antialias=true;ro.use_linear_blending=true;CHECK((ro.gl_loader=loader)!=NULL);CHECK(r->vt->init(r->self,&ro));esc_terminal_attach_renderer(t,r);
    size_t nc=(size_t)cols_*rows_;charade_cell *front=calloc(nc,sizeof *front),*back=calloc(nc,sizeof *back);char *out=malloc(1024*1024);uint8_t *pix=malloc((size_t)w*h*4);CHECK(front&&back&&out&&pix);charade_caps caps={0};caps.utf8=true;caps.color=CHARADE_PROFILE_TRUECOLOR;charade_screen screen;OK(charade_screen_init(&screen,front,back,cols_,rows_,0,out,1024*1024,caps,sink,t));OK(charade_screen_set_cursor(&screen,0,0,false,CHARADE_CURSOR_BLOCK));
    for(unsigned f=0;f<frames;++f){OK(charade_screen_begin(&screen,bg(normal,0x262334)));charade_canvas *c=charade_screen_canvas(&screen);if(!strcmp(name,"kitchen"))kitchen(c,f,frames);else component(name,c,3,2,f,frames);OK(charade_screen_present(&screen));esc_terminal_set_time(t,(float)f*0.1f);esc_terminal_render(t);CHECK(!glGetError());glReadPixels(0,0,w,h,0x1908,0x1401,pix);CHECK(!glGetError());char path[1024];int k=snprintf(path,sizeof path,"%s/%s-%03u.ppm",dir,name,f);CHECK(k>0&&(size_t)k<sizeof path);FILE *fp=fopen(path,"wb");CHECK(fp);fprintf(fp,"P6\n%d %d\n255\n",w,h);for(I yy=h;yy>0;--yy)for(I xx=0;xx<w;++xx)CHECK(fwrite(pix+4*((size_t)(yy-1)*w+xx),1,3,fp)==3);CHECK(!fclose(fp));}
    printf("%s %dx%d, %u frames, ObelMono %u px, %s\n",name,w,h,frames,font_size,glGetString(0x1f02));esc_terminal_attach_renderer(t,NULL);esc_terminal_destroy(t);esc_renderer_gl_destroy(r);esc_font_set_destroy(font);free(front);free(back);free(out);free(pix);CHECK(eglMakeCurrent(d,NULL,NULL,NULL)&&eglDestroyContext(d,ctx)&&eglDestroySurface(d,surf)&&eglTerminate(d));
}
int main(int argc,char **argv){CHECK(argc==2||argc==3);lib=dlopen("libEGL.so.1",RTLD_NOW|RTLD_LOCAL);CHECK(lib);P v=dlsym(lib,"eglGetProcAddress");CHECK(v);_Static_assert(sizeof v==sizeof getproc,"ABI");memcpy(&getproc,&v,sizeof v);normal=fg(0xece7f4);muted=fg(0xaaa0bc);accent=fg(0xff6ad5);outline=fg(0x655c7a);selected=bg(fg(0x262334),0xad8cff);static const struct {const char *name;unsigned w,h,n;} demos[]={{"spinner",7,5,10},{"timer",18,5,51},{"stopwatch",18,5,30},{"progress",49,5,40},{"tabs",49,5,24},{"paginator",19,5,28},{"cursor",12,5,20},{"textinput",40,7,24},{"textarea",41,10,20},{"list",42,8,24},{"table",52,14,28},{"viewport",40,10,24},{"filepicker",25,9,25},{"help",49,5,1},{"kitchen",90,33,40}};for(size_t i=0;i<sizeof demos/sizeof demos[0];++i)if(argc==2||!strcmp(argv[2],demos[i].name))run(argv[1],demos[i].name,demos[i].w,demos[i].h,demos[i].n,i==14?24:32);CHECK(!dlclose(lib));return 0;}
