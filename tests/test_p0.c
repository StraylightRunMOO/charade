/* P0 property/regression suite; fixed seeds, no hidden storage. */
#include "charade.h"
#include "charade_components.h"
#include "charade_flex.h"
#include "charade_compose.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <float.h>
#define REQUIRE(x) do { if (!(x)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#x); return 1; } } while (0)
static uint32_t rng = UINT32_C(0xa12f9831);
static uint32_t next(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static bool cells_valid(const charade_cell *a, uint32_t w, uint32_t h, uint32_t stride)
{
    uint32_t y,x;
    for (y=0;y<h;++y) for(x=0;x<w;++x) {
        const charade_cell *c=&a[(size_t)y*stride+x];
        if (c->continuation) {
            if (x==0 || c[-1].width!=2 || c[-1].continuation || c->len || c->width || !charade_style_equal(c[-1].style,c->style)) return false;
        } else if (c->len) {
            size_t at=0;
            if (c->width!=1 && c->width!=2) return false;
            if (c->width==2 && (x+1>=w || !c[1].continuation)) return false;
            while(at<c->len) { uint32_t cp; size_t used; if(charade_utf8_decode(c->text+at,c->len-at,&cp,&used)!=CHARADE_OK || charade_codepoint_width(cp)<0) return false; at+=used; }
        } else if (c->width) return false;
    }
    return true;
}
static int canvas_properties(void)
{
    enum { W=17,H=9,S=23 };
    charade_cell a[S*H], b[S*H]; charade_canvas c,d,v,u; charade_style style=charade_style_new();
    REQUIRE(charade_canvas_init(&c,a,W,H,S)==CHARADE_OK);
    REQUIRE(charade_canvas_init(&d,b,W,H,S)==CHARADE_OK);
    memset(a,0xa5,sizeof a); memset(b,0x5a,sizeof b);
    REQUIRE(charade_canvas_clear(&c,style)==CHARADE_OK);
    REQUIRE(charade_canvas_clear(&d,style)==CHARADE_OK);
    for(unsigned n=0;n<20000;++n) {
        uint32_t x=next()%(W+1),y=next()%(H+1),w=next()%(W-x+1),h=next()%(H-y+1);
        uint32_t vx=next()%(w+1),vy=next()%(h+1);
        REQUIRE(charade_canvas_window(&v,&c,(charade_rect){x,y,w,h})==CHARADE_OK);
        REQUIRE(charade_canvas_window(&u,&v,(charade_rect){vx,vy,w-vx,h-vy})==CHARADE_OK);
        style.fg=charade_color_ansi((uint8_t)(next()%16));
        switch(next()%8) {
        case 0: REQUIRE(charade_canvas_put(&u,0,0,"界",3,style)==CHARADE_OK); break;
        case 1: REQUIRE(charade_canvas_put(&u,0,0,"x",1,style)==CHARADE_OK); break;
        case 2: REQUIRE(charade_canvas_clear(&u,style)==CHARADE_OK); break;
        case 3: REQUIRE(charade_canvas_clear_transparent(&u)==CHARADE_OK); break;
        case 4: REQUIRE(charade_canvas_fill(&u,(charade_rect){0,0,w,h},"界",3,style)==CHARADE_OK); break;
        case 5: REQUIRE(charade_canvas_draw_text(&u,0,0,"a\t界\r\nb\xff",9,style,NULL)==CHARADE_OK); break;
        case 6: REQUIRE(charade_canvas_blit(&d,&u,x,y)==CHARADE_OK); break;
        case 7: REQUIRE(charade_canvas_clone(&d,&c)==CHARADE_OK); break;
        }
        REQUIRE(cells_valid(a,W,H,S)); REQUIRE(cells_valid(b,W,H,S));
        for(unsigned j=0;j<H;++j) for(unsigned i=W;i<S;++i) {
            const unsigned char *p=(const unsigned char*)&a[j*S+i],*q=(const unsigned char*)&b[j*S+i];
            for(size_t k=0;k<sizeof(charade_cell);++k) REQUIRE(p[k]==0xa5 && q[k]==0x5a);
        }
    }
    REQUIRE(charade_canvas_window(&v,&c,(charade_rect){W,H,0,0})==CHARADE_OK && v.cells==NULL);
    REQUIRE(charade_canvas_blit(&d,&c,UINT32_MAX,UINT32_MAX)==CHARADE_OK);
    REQUIRE(charade_canvas_init(&v,a,UINT32_MAX,UINT32_MAX,UINT32_MAX)==CHARADE_ERR_CAPACITY);
    REQUIRE(charade_canvas_clear(&c,style)==CHARADE_OK);
    REQUIRE(charade_canvas_put(&c,0,0,"x",1,style)==CHARADE_OK);
    REQUIRE(charade_canvas_put(&c,0,0,a[0].text,a[0].len,style)==CHARADE_OK && a[0].text[0]=='x');
    return 0;
}
static bool msg_equal(const charade_msg *a,const charade_msg *b)
{
    if(a->type!=b->type || a->flags!=b->flags) return false;
    switch(a->type) {
    case CHARADE_MSG_KEY: return a->as.key.code==b->as.key.code && a->as.key.rune==b->as.key.rune && a->as.key.mods==b->as.key.mods;
    case CHARADE_MSG_MOUSE: return a->as.mouse.x==b->as.mouse.x && a->as.mouse.y==b->as.mouse.y && a->as.mouse.kind==b->as.mouse.kind && a->as.mouse.button==b->as.mouse.button && a->as.mouse.mods==b->as.mouse.mods;
    case CHARADE_MSG_PASTE: return a->as.paste.len==b->as.paste.len && a->as.paste.truncated==b->as.paste.truncated && memcmp(a->as.paste.bytes,b->as.paste.bytes,a->as.paste.len)==0;
    case CHARADE_MSG_FOCUS: return a->as.focus.focused==b->as.focus.focused;
    case CHARADE_MSG_INTERRUPT: return true;
    default: return false;
    }
}
static int fragmentation(const char *bytes,size_t len,unsigned rounds)
{
    charade_msg ref[512], one; charade_input_parser p; size_t used,n;
    charade_input_init(&p);
    REQUIRE(charade_input_feed_ex(&p,bytes,len,&used,ref,512,&n)==CHARADE_OK && used==len);
    if(charade_input_flush(&p,&one)==CHARADE_OK) ref[n++]=one;
    for(unsigned r=0;r<rounds;++r) {
        size_t at=0,count=0;
        charade_input_init(&p);
        while(at<len) {
            charade_msg got[3]; size_t size=1+next()%23,cap=1+next()%3,written,consumed;
            if(size>len-at) size=len-at;
            charade_status st=charade_input_feed_ex(&p,bytes+at,size,&consumed,got,cap,&written);
            REQUIRE((st==CHARADE_OK || st==CHARADE_AGAIN) && consumed<=size && written<=cap && (consumed || written));
            for(size_t i=0;i<written;++i) { REQUIRE(count<n && msg_equal(&ref[count],&got[i])); ++count; }
            at+=consumed;
        }
        if(charade_input_flush(&p,&one)==CHARADE_OK) { REQUIRE(count<n && msg_equal(&ref[count],&one)); ++count; }
        REQUIRE(count==n);
    }
    return 0;
}
static int parser_properties(void)
{
    static const char seq[]="abc\xe2\x82\xac\xe2" "a\x03\t\r\033[A\033[1;5D\033OP\033[<0;12;5M\033[<0;12;5m\033[I\033[O\033[200~paste\033[20x\033[201~\033z\033\033";
    REQUIRE(fragmentation(seq,sizeof seq-1,500)==0);
    for(unsigned i=0;i<1500;++i) { char bytes[128]; size_t n=next()%sizeof bytes; for(size_t j=0;j<n;++j) bytes[j]=(char)next(); REQUIRE(fragmentation(bytes,n,4)==0); }
    {
        char bytes[80]; charade_input_parser p; charade_msg got[80]; size_t n;
        memset(bytes,'9',sizeof bytes); bytes[0]='\033';bytes[1]='[';bytes[78]='A';bytes[79]='x';
        charade_input_init(&p); REQUIRE(charade_input_feed(&p,bytes,sizeof bytes,got,80,&n)==CHARADE_OK);
        REQUIRE(n==1 && got[0].as.key.rune=='x');
    }
    {
        char bytes[CHARADE_PASTE_CAP+16]; charade_input_parser p; charade_msg got[4]; size_t n;
        memcpy(bytes,"\033[200~",6);memset(bytes+6,'x',CHARADE_PASTE_CAP+4);memcpy(bytes+CHARADE_PASTE_CAP+10,"\033[201~",6);
        charade_input_init(&p); REQUIRE(charade_input_feed(&p,bytes,sizeof bytes,got,4,&n)==CHARADE_OK);
        REQUIRE(n==1 && got[0].type==CHARADE_MSG_PASTE && got[0].as.paste.truncated && got[0].as.paste.len==CHARADE_PASTE_CAP);
    }
    return 0;
}
typedef struct sink { char bytes[4096]; size_t len,fail_at,calls; bool fail; } sink;
static charade_status write_sink(void *ctx,const char *data,size_t n)
{
    sink *s=ctx; ++s->calls;
    if(s->fail && s->fail_at<n) n=s->fail_at;
    if(n>sizeof s->bytes) return CHARADE_ERR_CAPACITY;
    memcpy(s->bytes,data,n); s->len=n;
    return s->fail?CHARADE_ERR_IO:CHARADE_OK;
}
static bool has(const sink *s,const char *needle)
{
    size_t n=strlen(needle); if(n>s->len) return false;
    for(size_t i=0;i<=s->len-n;++i) if(memcmp(s->bytes+i,needle,n)==0) return true;
    return false;
}
static int screen_properties(void)
{
    charade_screen screen; charade_cell a[20],b[20],c[24],d[24]; char out[4096]; sink sk={0}; charade_caps caps={0}; charade_style style=charade_style_new();
    caps.alternate_screen=true; caps.bracketed_paste=true;
    REQUIRE(charade_screen_init(&screen,a,b,5,4,0,out,sizeof out,caps,write_sink,&sk)==CHARADE_OK);
    REQUIRE(charade_screen_present(&screen)==CHARADE_OK && has(&sk,"\033[?1049h"));
    REQUIRE(charade_screen_invalidate(&screen)==CHARADE_OK);
    REQUIRE(charade_screen_present(&screen)==CHARADE_OK && !has(&sk,"\033[?1049h"));
    REQUIRE(charade_screen_set_cursor(&screen,4,3,true,CHARADE_CURSOR_BAR)==CHARADE_OK);
    REQUIRE(charade_screen_resize(&screen,c,23,d,24,8,3,0)==CHARADE_ERR_CAPACITY && screen.front.width==5 && screen.front_valid);
    REQUIRE(charade_screen_resize(&screen,c,24,d,24,8,3,0)==CHARADE_OK && !screen.front_valid && !screen.cursor_visible);
    REQUIRE(charade_screen_present(&screen)==CHARADE_OK && !has(&sk,"\033[?1049h"));
    REQUIRE(charade_screen_begin(&screen,style)==CHARADE_OK);
    REQUIRE(charade_canvas_put(&screen.back,0,0,"z",1,style)==CHARADE_OK);
    screen.back.cells[0].text[0]='\033';
    size_t calls=sk.calls;
    REQUIRE(charade_screen_present(&screen)==CHARADE_ERR_INVALID_ARGUMENT && sk.calls==calls);
    screen.back.cells[0].text[0]='z';
    REQUIRE(charade_screen_present(&screen)==CHARADE_OK);
    REQUIRE(charade_screen_begin(&screen,style)==CHARADE_OK);
    REQUIRE(charade_canvas_put(&screen.back,0,0,"Q",1,style)==CHARADE_OK);
    REQUIRE(charade_screen_invalidate(&screen)==CHARADE_OK);
    REQUIRE(charade_screen_present(&screen)==CHARADE_OK);
    size_t total=sk.len;
    for(size_t cut=0;cut<total;++cut) {
        charade_cell *front=screen.front.cells;
        uint64_t frame=screen.frame;
        REQUIRE(charade_screen_begin(&screen,style)==CHARADE_OK);
        REQUIRE(charade_canvas_put(&screen.back,0,0,"Q",1,style)==CHARADE_OK);
        REQUIRE(charade_screen_invalidate(&screen)==CHARADE_OK);
        sk.fail=true;sk.fail_at=cut;
        REQUIRE(charade_screen_present(&screen)==CHARADE_ERR_IO && screen.front.cells==front && screen.frame==frame && !screen.front_valid && screen.stream_uncertain);
        calls=sk.calls;
        REQUIRE(charade_screen_present(&screen)==CHARADE_ERR_STATE && charade_screen_shutdown(&screen)==CHARADE_ERR_STATE && sk.calls==calls);
        /* Simulated external terminal replacement/reset. */
        REQUIRE(charade_screen_recover(&screen)==CHARADE_OK);
        sk.fail=false;
        REQUIRE(charade_screen_present(&screen)==CHARADE_OK && has(&sk,"\033[?1049h"));
    }
    REQUIRE(charade_screen_shutdown(&screen)==CHARADE_OK);
    return 0;
}
static int block_and_edit(void)
{
    charade_canvas c;charade_cell a[10*4];charade_box_style box=charade_box_style_new();charade_style s=charade_style_new();
    REQUIRE(charade_canvas_init(&c,a,10,4,0)==CHARADE_OK);
    REQUIRE(charade_canvas_clear(&c,s)==CHARADE_OK);
    REQUIRE(charade_canvas_fill(&c,(charade_rect){0,0,10,4},"X",1,s)==CHARADE_OK);
    box.border_kind=CHARADE_BORDER_ASCII;box.padding[1]=1;
    REQUIRE(charade_canvas_draw_block(&c,(charade_rect){1,0,5,3},"abcdef",6,&box)==CHARADE_OK);
    REQUIRE(a[11].text[0]=='|' && a[12].text[0]=='a' && a[13].text[0]=='b' && a[14].text[0]==' ' && a[15].text[0]=='|' && a[16].text[0]=='X');
    box.border=charade_border_get(CHARADE_BORDER_ASCII);box.border.top=(charade_str){"界",3};
    REQUIRE(charade_canvas_draw_block(&c,(charade_rect){1,0,5,3},"x",1,&box)==CHARADE_ERR_INVALID_ARGUMENT);
    REQUIRE(charade_text_measure("a\rb\r\nc",6).height==3);
    {
        char buf[32];charade_textinput in;charade_msg msg={0};
        REQUIRE(charade_textinput_init(&in,buf,sizeof buf)==CHARADE_OK);
        REQUIRE(charade_textinput_set(&in,"safe",4)==CHARADE_OK);
        REQUIRE(charade_textinput_set(&in,"x\ny",3)==CHARADE_ERR_INVALID_ARGUMENT && in.len==4 && memcmp(buf,"safe",4)==0);
        msg.type=CHARADE_MSG_PASTE;msg.as.paste.len=3;memcpy(msg.as.paste.bytes,"x\ny",3);
        REQUIRE(charade_textinput_update(&in,&msg)==CHARADE_ERR_INVALID_ARGUMENT && in.len==4 && memcmp(buf,"safe",4)==0);
        msg.as.paste.len=sizeof msg.as.paste.bytes+1;
        REQUIRE(charade_textinput_update(&in,&msg)==CHARADE_ERR_CAPACITY);
    }
    return 0;
}
static int flex_properties(void)
{
    charade_flex_node nodes[9]; charade_flex_item items[8]; uint32_t stack[9]; charade_flex_work work={items,8,stack,9};
    for(unsigned k=0;k<5000;++k) {
        uint32_t width=1+next()%1000,x=0;unsigned n=1+next()%8;
        for(unsigned i=0;i<=n;++i) REQUIRE(charade_flex_node_init(&nodes[i])==CHARADE_OK);
        for(unsigned i=1;i<=n;++i) { nodes[i].grow=1+next()%20; REQUIRE(charade_flex_add_child(nodes,n+1,0,i)==CHARADE_OK); }
        REQUIRE(charade_flex_layout(nodes,n+1,0,(charade_rect){0,0,width,5},&work)==CHARADE_OK);
        for(unsigned i=1;i<=n;++i) { REQUIRE(nodes[i].rect.x==x); x+=nodes[i].rect.w; }
        REQUIRE(x==width);
    }
    for(unsigned i=0;i<3;++i) REQUIRE(charade_flex_node_init(&nodes[i])==CHARADE_OK);
    for(unsigned i=1;i<3;++i) { nodes[i].grow=DBL_MAX; REQUIRE(charade_flex_add_child(nodes,3,0,i)==CHARADE_OK); }
    REQUIRE(charade_flex_layout(nodes,3,0,(charade_rect){0,0,100,5},&work)==CHARADE_ERR_INVALID_ARGUMENT);
    return 0;
}
/* Independent minimal ANSI interpreter: CUP, ED2, SGR0/39/49/30..37/40..47,
 * default ASCII + one known wide glyph. Intentionally not a general emulator. */
typedef struct term_cell { uint32_t cp; unsigned fg,bg; bool continuation; } term_cell;
enum { TW=16, TH=6 };
typedef struct terminal { term_cell cells[TW*TH]; unsigned x,y,fg,bg; } terminal;
static void term_clear(terminal *t)
{
    for(size_t i=0;i<TW*TH;++i) t->cells[i]=(term_cell){' ',t->fg,t->bg,false};
}
static int term_feed(terminal *t,const char *p,size_t len)
{
    size_t i=0;
    while(i<len) {
        unsigned char ch=(unsigned char)p[i++];
        if(ch==27) {
            unsigned vals[2]={0,0}; unsigned n=0; bool priv=false;
            REQUIRE(i<len && p[i++]=='[');
            if(i<len && p[i]=='?') {priv=true;++i;}
            while(i<len && ((p[i]>='0' && p[i]<='9') || p[i]==';')) {
                if(p[i]==';') {++n; REQUIRE(n<2);}
                else vals[n]=vals[n]*10u+(unsigned)(p[i]-'0');
                ++i;
            }
            REQUIRE(i<len);
            ch=(unsigned char)p[i++];
            if(priv) { REQUIRE(ch=='h' || ch=='l'); continue; }
            if(ch=='H') {t->y=vals[0]?vals[0]-1:0;t->x=vals[1]?vals[1]-1:0;}
            else if(ch=='J') {REQUIRE(vals[0]==2);term_clear(t);}
            else if(ch=='m') {
                for(unsigned j=0;j<=n;++j) {
                    unsigned v=vals[j];
                    if(v==0) t->fg=t->bg=0;
                    else if(v==39) t->fg=0;
                    else if(v==49) t->bg=0;
                    else if(v>=30 && v<=37) t->fg=v-29;
                    else if(v>=40 && v<=47) t->bg=v-39;
                    else {fprintf(stderr,"unexpected SGR %u\n",v);return 1;}
                }
            } else {fprintf(stderr,"unexpected CSI %c\n",ch);return 1;}
        } else {
            uint32_t cp=ch;unsigned w=1;
            if(ch==0xe7) { REQUIRE(i+1<len && (unsigned char)p[i]==0x95 && (unsigned char)p[i+1]==0x8c); i+=2;cp=0x754c;w=2; }
            else REQUIRE(ch>=32 && ch<=126);
            REQUIRE(t->x+w<=TW && t->y<TH);
            term_cell *c=&t->cells[t->y*TW+t->x];
            /* Overwriting a wide half clears its orphan, independently of Charade. */
            for(unsigned j=0;j<w;++j) {
                term_cell *q=c+j;
                if(q->continuation && t->x+j>0) q[-1]=(term_cell){' ',t->fg,t->bg,false};
                else if(q->cp==0x754c && t->x+j+1<TW) q[1]=(term_cell){' ',t->fg,t->bg,false};
            }
            *c=(term_cell){cp,t->fg,t->bg,false};
            if(w==2)c[1]=(term_cell){0,t->fg,t->bg,true};
            t->x+=w;
        }
    }
    return 0;
}
static int renderer_roundtrip(void)
{
    terminal t={0}; charade_screen screen; charade_cell a[TW*TH],b[TW*TH],model[TW*TH]; charade_canvas m;char out[4096];sink sk={0};charade_caps caps={0};charade_style plain=charade_style_new();
    caps.color=CHARADE_PROFILE_ANSI16;
    REQUIRE(charade_screen_init(&screen,a,b,TW,TH,0,out,sizeof out,caps,write_sink,&sk)==CHARADE_OK);
    REQUIRE(charade_canvas_init(&m,model,TW,TH,0)==CHARADE_OK);
    REQUIRE(charade_canvas_clear(&m,plain)==CHARADE_OK);
    term_clear(&t);
    for(unsigned f=0;f<2000;++f) {
        for(unsigned j=0;j<1+f%20;++j) {
            uint32_t x=next()%TW,y=next()%TH;charade_style s=plain;
            if(next()&1u)s.fg=charade_color_ansi((uint8_t)(next()%8));
            if(next()&1u)s.bg=charade_color_ansi((uint8_t)(next()%8));
            if(next()%4==0) {REQUIRE(charade_canvas_put(&m,x,y,"界",3,s)==CHARADE_OK);}
            else {char ch=(char)(' '+next()%95); REQUIRE(charade_canvas_put(&m,x,y,&ch,1,s)==CHARADE_OK);}
        }
        REQUIRE(charade_canvas_clone(&screen.back,&m)==CHARADE_OK);
        if(f%31==0) REQUIRE(charade_screen_invalidate(&screen)==CHARADE_OK);
        sk.len=0;
        REQUIRE(charade_screen_present(&screen)==CHARADE_OK);
        REQUIRE(term_feed(&t,sk.bytes,sk.len)==0);
        for(size_t k=0;k<TW*TH;++k) {
            const charade_cell *c=&model[k]; const term_cell *q=&t.cells[k];
            uint32_t cp=0; size_t used;
            if(!c->continuation) REQUIRE(charade_utf8_decode(c->text,c->len,&cp,&used)==CHARADE_OK);
            REQUIRE(q->cp==cp && q->continuation==(c->continuation!=0));
            REQUIRE(q->fg==(c->style.fg.kind==CHARADE_COLOR_DEFAULT?0u:1u+c->style.fg.index));
            REQUIRE(q->bg==(c->style.bg.kind==CHARADE_COLOR_DEFAULT?0u:1u+c->style.bg.index));
        }
    }
    return 0;
}
typedef struct app { uint64_t now; unsigned keys,ticks,resizes,timer2; } app;
static charade_status app_poll(void *ctx,int timeout) {(void)ctx;(void)timeout;return CHARADE_OK;}
static charade_status app_read(void *ctx,char *p,size_t cap,size_t *n) {(void)ctx;memset(p,'a',cap);*n=cap;return CHARADE_OK;}
static uint64_t app_now(void *ctx) {return ((app*)ctx)->now;}
static charade_status app_init(void *m,charade_cmd_queue *q,void *ctx)
{
    (void)m;(void)ctx;
    charade_status status=charade_cmd_push(q,charade_cmd_every(1,1));
    return status==CHARADE_OK?charade_cmd_push(q,charade_cmd_every(2,1)):status;
}
static charade_status app_update(void *m,const charade_msg *msg,charade_cmd_queue *q,void *ctx)
{
    app *a=m;(void)q;(void)ctx;
    if(msg->type==CHARADE_MSG_KEY) ++a->keys;
    if(msg->type==CHARADE_MSG_TICK) {++a->ticks;if(msg->as.tick.id==2) ++a->timer2;}
    if(msg->type==CHARADE_MSG_RESIZE) ++a->resizes;
    return CHARADE_OK;
}
static charade_status app_view(void *m,charade_canvas *c,void *ctx) {(void)m;(void)c;(void)ctx;return CHARADE_OK;}
static int program_properties(void)
{
    app a={0};charade_program p;charade_program_config c={0};charade_cell f[8],b[8],nf[12],nb[12];charade_msg e[1];charade_cmd cmd[2];charade_timer t[2];char readbuf[8],out[1024];
    c.backend.ctx=&a;c.backend.poll=app_poll;c.backend.read=app_read;c.backend.monotonic_ms=app_now;c.model=&a;c.init=app_init;c.update=app_update;c.view=app_view;
    c.front_cells=f;c.back_cells=b;c.width=4;c.height=2;c.events=e;c.event_cap=1;c.commands=cmd;c.command_cap=2;c.timers=t;c.timer_cap=2;c.read_buffer=readbuf;c.read_cap=sizeof readbuf;c.output=out;c.output_cap=sizeof out;
    REQUIRE(charade_program_init(&p,&c)==CHARADE_OK);
    for(unsigned i=0;i<40;++i) {++a.now; REQUIRE(charade_program_step(&p,0)==CHARADE_OK);}
    REQUIRE(a.keys>=19 && a.ticks>=19 && a.timer2>=9 && a.ticks-a.timer2>=9);
    REQUIRE(charade_program_resize(&p,nf,12,nb,12,6,2,0)==CHARADE_OK);
    REQUIRE(charade_program_resize(&p,f,8,b,8,4,2,0)==CHARADE_ERR_CAPACITY && p.screen.back.width==6);
    REQUIRE(charade_program_step(&p,0)==CHARADE_OK && a.resizes==1 && p.screen.front.width==6);
    return 0;
}
static int painted_hit(void)
{
    charade_cell a[2],b[1],d[3]; charade_canvas low,high,dst; charade_compositor comp; uint32_t order[2],owners[3],x,y;uint64_t id; charade_style s=charade_style_new();
    REQUIRE(charade_canvas_init(&low,a,2,1,0)==CHARADE_OK && charade_canvas_clear(&low,s)==CHARADE_OK);
    REQUIRE(charade_canvas_init(&high,b,1,1,0)==CHARADE_OK && charade_canvas_clear(&high,s)==CHARADE_OK);
    REQUIRE(charade_canvas_init(&dst,d,3,1,0)==CHARADE_OK && charade_canvas_clear(&dst,s)==CHARADE_OK);
    REQUIRE(charade_canvas_put(&low,0,0,"界",3,s)==CHARADE_OK);
    REQUIRE(charade_canvas_put(&high,0,0,"X",1,s)==CHARADE_OK);
    charade_layer layers[2]={{&low,0,0,0,1,true},{&high,1,0,1,2,true}};
    REQUIRE(charade_compositor_init(&comp,layers,2,order,2)==CHARADE_OK);
    REQUIRE(charade_compositor_compose_indexed(&comp,&dst,owners,2)==CHARADE_ERR_CAPACITY);
    REQUIRE(charade_compositor_compose_indexed(&comp,&dst,owners,3)==CHARADE_OK);
    REQUIRE(d[0].text[0]==' ' && d[1].text[0]=='X');
    REQUIRE(charade_compositor_hit_painted(&comp,&dst,owners,3,0,0,&id,&x,&y)==CHARADE_AGAIN);
    REQUIRE(charade_compositor_hit_painted(&comp,&dst,owners,3,1,0,&id,&x,&y)==CHARADE_OK && id==2 && x==0);
    layers[1].visible=false; layers[0].x=2;
    REQUIRE(charade_canvas_clear(&dst,s)==CHARADE_OK && charade_compositor_compose_indexed(&comp,&dst,owners,3)==CHARADE_OK);
    REQUIRE(charade_compositor_hit_painted(&comp,&dst,owners,3,2,0,&id,&x,&y)==CHARADE_AGAIN);
    return 0;
}
int main(void)
{
    if(canvas_properties() || parser_properties() || screen_properties() || block_and_edit() || flex_properties() || renderer_roundtrip() || program_properties() || painted_hit()) return EXIT_FAILURE;
    puts("P0: 20000 canvas mutations, 6500 fragmented parser trials, partial-write injection, blocks/editors, 5000 flex layouts, 2000 ANSI round trips, program resize/fairness passed");
    return EXIT_SUCCESS;
}
