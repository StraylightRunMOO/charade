#define CHARADE_IMPLEMENTATION
#include "charade_x.h"
#include <stdlib.h>
int LLVMFuzzerTestOneInput(const uint8_t *data,size_t n)
{
    if(!n)return 0;
    charade_cell8 f[64],s[64];charade_x_style styles[2][8];charade_glyph_entry glyphs[2][8];charade_x_paint paints[2][4];
    charade_x_bank banks[2]={{styles[0],glyphs[0],paints[0],8,8,4},{styles[1],glyphs[1],paints[1],8,8,4}};
    charade_x_limits l={CHARADE_X_FEATURES_P5,64,4096,8,8,4,128,8,8,CHARADE_CELL_TEXT_CAP};
    charade_x_receiver r;charade_x_parser p;uint64_t dw[8];
    if(charade_x_receiver_init(&r,l,f,s,64,banks)!=CHARADE_OK)abort();
    if(charade_x_receiver_enable_sparse(&r,dw,8)!=CHARADE_OK)abort();
    if(charade_x_parser_init(&p,&r,(data[0]&1u)?CHARADE_X_MODE_BINARY:CHARADE_X_MODE_DCS)!=CHARADE_OK)abort();
    for(size_t i=1;i<n;){size_t k=1u+data[0]%17u;if(k>n-i)k=n-i;size_t used=0;
        if(charade_x_feed(&p,data+i,k,&used)!=CHARADE_OK)break;
        if(used!=k)abort();
        i+=k;}
    (void)charade_x_finish(&p);
    if(r.seq){if(memcmp(r.front,r.stage,(size_t)r.width*r.height*sizeof(*f)))abort();if(r.width>8u||r.height>8u||r.styles>8u||r.glyphs>8u||r.paints>4u)abort();
        r.stage=r.front;r.sw=r.width;r.sh=r.height;r.staged=r.active;r.ss=r.styles;r.sg=r.glyphs;
        if(!charade_x_grid_valid(&r))abort();}
    return 0;
}
