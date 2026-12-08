/* P1 differential tests. All storage caller-owned, deterministic random seed. */
#include "charade.h"
#include "charade_compose.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define CHECK(e) do { if (!(e)) { fprintf(stderr,"%s:%d: %s\n",__FILE__,__LINE__,#e); return 1; } } while (0)
static uint32_t seed=UINT32_C(0x98cfd4a1);
static uint32_t rnd(void) { seed^=seed<<13;seed^=seed>>17;seed^=seed<<5;return seed; }
static bool equal(const charade_cell *a,const charade_cell *b)
{
    return a->len==b->len && a->width==b->width && a->continuation==b->continuation &&
           charade_style_equal(a->style,b->style) && memcmp(a->text,b->text,a->len)==0;
}
static int compare(const charade_cell *a,const charade_cell *b,size_t n)
{
    for(size_t i=0;i<n;++i) CHECK(equal(a+i,b+i));
    return 0;
}
static int populate(charade_canvas *c)
{
    charade_style s=charade_style_new();
    CHECK(charade_canvas_clear_transparent(c)==CHARADE_OK);
    for(unsigned i=0;i<60;++i) {
        uint32_t x=rnd()%c->width,y=rnd()%c->height; s.fg=charade_color_ansi((uint8_t)(rnd()%16));
        const char *t;size_t n;
        switch(rnd()%4) {case 0:t="界";n=3;break;case 1:t="e\xcc\x81";n=3;break;case 2:t="a";n=1;break;default:t=" ";n=1;break;}
        CHECK(charade_canvas_put(c,x,y,t,n,s)==CHARADE_OK);
    }
    return 0;
}
static int randomized(void)
{
    enum {W=19,H=7,S=23};
    charade_cell a[S*H],b[S*H],src[S*H]; charade_canvas ca,cb,cs,va,vb,vs;
    uint32_t owners[W*H],expected[W*H],order[1]; charade_style style=charade_style_new();
    memset(a,0,sizeof a);memset(b,0,sizeof b);memset(src,0,sizeof src);
    CHECK(charade_canvas_init(&ca,a,W,H,S)==CHARADE_OK && charade_canvas_init(&cb,b,W,H,S)==CHARADE_OK && charade_canvas_init(&cs,src,W,H,S)==CHARADE_OK);
    for(unsigned it=0;it<5000;++it) {
        CHECK(populate(&ca)==0 && populate(&cs)==0 && charade_canvas_clone(&cb,&ca)==CHARADE_OK);
        uint32_t x=rnd()%W,y=rnd()%H,w=1+rnd()%(W-x),h=1+rnd()%(H-y);
        CHECK(charade_canvas_window(&va,&ca,(charade_rect){x,y,w,h})==CHARADE_OK && charade_canvas_window(&vb,&cb,(charade_rect){x,y,w,h})==CHARADE_OK);
        style.fg=charade_color_ansi((uint8_t)(rnd()%16));
        const char *t=(it&1u)?"界":"q";uint32_t step=(it&1u)?2u:1u;size_t len=(it&1u)?3u:1u;
        CHECK(charade_canvas_fill(&va,(charade_rect){0,0,w,h},t,len,style)==CHARADE_OK);
        for(uint32_t j=0;j<h;++j) for(uint32_t i=0;i<w;i+=step) {
            bool tail=step==2u && i+1u==w;
            CHECK(charade_canvas_put(&vb,i,j,tail?" ":t,tail?1u:len,style)==CHARADE_OK);
        }
        CHECK(compare(a,b,S*H)==0);
        /* Compose a clipped, possibly transparent subview over a subview of dst. */
        uint32_t sx=rnd()%W,sy=rnd()%H,sw=1+rnd()%(W-sx),sh=1+rnd()%(H-sy);
        CHECK(charade_canvas_window(&vs,&cs,(charade_rect){sx,sy,sw,sh})==CHARADE_OK);
        int32_t dx=(int32_t)(rnd()%(2*W))-W,dy=(int32_t)(rnd()%(2*H))-H;
        charade_layer layer={&vs,dx,dy,0,1,true};charade_compositor comp;
        CHECK(charade_compositor_init(&comp,&layer,1,order,1)==CHARADE_OK);
        CHECK(charade_compositor_compose_indexed(&comp,&va,owners,W*H)==CHARADE_OK);
        for(size_t k=0;k<(size_t)w*h;++k) expected[k]=UINT32_MAX;
        for(uint32_t j=0;j<sh;++j) for(uint32_t i=0;i<sw;++i) {
            const charade_cell *c=vs.cells+(size_t)j*S+i;
            int64_t tx=(int64_t)dx+i,ty=(int64_t)dy+j;
            if(c->continuation||!c->len||tx<0||ty<0||ty>=h||tx>=w||(c->width==2u&&(i+1u>=sw||tx+1>=w))) continue;
            charade_cell *row=vb.cells+(size_t)ty*S;uint32_t k=(uint32_t)tx;
            for(uint32_t z=0;z<c->width;++z) {
                uint32_t q=k+z;
                if(row[q].continuation && q>0) expected[(size_t)ty*w+q-1u]=UINT32_MAX;
                else if(row[q].width==2u && q+1u<w) expected[(size_t)ty*w+q+1u]=UINT32_MAX;
            }
            for(uint32_t z=0;z<c->width;++z) expected[(size_t)ty*w+k+z]=0u;
            CHECK(charade_canvas_put(&vb,k,(uint32_t)ty,c->text,c->len,c->style)==CHARADE_OK);
        }
        CHECK(compare(a,b,S*H)==0 && memcmp(owners,expected,(size_t)w*h*sizeof(*owners))==0);
    }
    return 0;
}
static charade_extent slow_measure(const char *p,size_t n)
{
    charade_extent e={0,1}; uint32_t line=0;size_t i=0;
    while(i<n) {
        charade_cluster c;
        if(p[i]=='\r'||p[i]=='\n') {if(line>e.width)e.width=line;line=0;++e.height;if(p[i++]=='\r'&&i<n&&p[i]=='\n')++i;continue;}
        if(p[i]=='\t'){line+=4u-line%4u;++i;continue;}
        if(charade_grapheme_next(p,n,i,&c)!=CHARADE_OK)break;
        if(c.width>0)line+=(uint32_t)c.width;
        i+=c.len;
    }
    if(line>e.width)e.width=line;
    return e;
}
static int ascii_boundaries(void)
{
    const char *parts[]={"abcdef", "\xcc\x81", "界", "\xe2\x80\x8d", "\xef\xb8\x8f", "\xff", "\r\n", "\t", "\033", "x"};
    for(unsigned it=0;it<10000;++it){char b[128];size_t n=0;for(unsigned j=0;j<10;++j){const char *p=parts[rnd()%10];size_t k=strlen(p);memcpy(b+n,p,k);n+=k;}charade_extent a=charade_text_measure(b,n),s=slow_measure(b,n);CHECK(a.width==s.width && a.height==s.height);}
    return 0;
}
typedef struct capture {char bytes[2048];size_t len,calls;} capture;
static charade_status writer(void *ctx,const char *p,size_t n){capture *c=ctx;if(n>sizeof c->bytes)return CHARADE_ERR_CAPACITY;memcpy(c->bytes,p,n);c->len=n;++c->calls;return CHARADE_OK;}
static int renderer(void)
{
    charade_screen screen;charade_cell a[8],b[8];char out[2048],exact[2048];capture cap={0};charade_caps caps={0};charade_style style=charade_style_new();
    CHECK(charade_screen_init(&screen,a,b,4,2,0,out,sizeof out,caps,writer,&cap)==CHARADE_OK);
    CHECK(charade_screen_present(&screen)==CHARADE_OK);size_t n=cap.len;memcpy(exact,cap.bytes,n);
    CHECK(charade_screen_init(&screen,a,b,4,2,0,out,n,caps,writer,&cap)==CHARADE_OK);
    CHECK(charade_screen_present(&screen)==CHARADE_OK && cap.len==n && memcmp(cap.bytes,exact,n)==0);
    screen.output_cap=sizeof out;
    size_t calls=cap.calls;uint64_t bytes=screen.emitted_bytes;
    CHECK(charade_screen_present(&screen)==CHARADE_OK && cap.calls==calls && screen.emitted_bytes==bytes && screen.changed_cells==0);
    CHECK(charade_screen_set_cursor(&screen,2,1,true,CHARADE_CURSOR_BAR)==CHARADE_OK);
    CHECK(charade_screen_present(&screen)==CHARADE_OK && cap.calls==calls+1);
    CHECK(charade_screen_present(&screen)==CHARADE_OK && cap.calls==calls+1);
    CHECK(charade_screen_set_cursor(&screen,0,0,false,CHARADE_CURSOR_BAR)==CHARADE_OK);
    CHECK(charade_screen_present(&screen)==CHARADE_OK && cap.calls==calls+2);
    screen.back.cells[0].text[0]='\033';screen.front.cells[0].text[0]='\033';
    CHECK(charade_screen_present(&screen)==CHARADE_ERR_INVALID_ARGUMENT && cap.calls==calls+2);
    CHECK(charade_screen_begin(&screen,style)==CHARADE_OK);
    CHECK(charade_screen_present(&screen)==CHARADE_ERR_INVALID_ARGUMENT);
    CHECK(charade_screen_invalidate(&screen)==CHARADE_OK && charade_screen_present(&screen)==CHARADE_OK);
    return 0;
}
int main(void){if(randomized()||ascii_boundaries()||renderer())return EXIT_FAILURE;puts("P1: 5000 differential fills/compositions/ownership maps, 10000 text measurements, exact-capacity and no-op renderer passed");return EXIT_SUCCESS;}
