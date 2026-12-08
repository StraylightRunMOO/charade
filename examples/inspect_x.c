/* SPDX-License-Identifier: MIT
 * Offline capture inspector. Dedicated CHX stream; bounded local limits.
 * No terminal mode changes, no raw protocol bytes replayed to stdout.
 */
#define CHARADE_IMPLEMENTATION
#include "charade_x.h"
#include <stdio.h>
#define W 512u
#define H 256u
#define N (W*H)
#define STYLES 4096u
#define GLYPHS 4096u
#define PAINTS 1024u
static charade_cell8 grids[2][N];
static charade_x_style styles[2][STYLES];
static charade_glyph_entry glyphs[2][GLYPHS];
static charade_x_paint paints[2][PAINTS];
static uint64_t words[2200];
static charade_x_receiver receiver;
static charade_x_parser parser;
static int inspect(charade_x_mode mode,bool ansi){
    charade_x_limits l={CHARADE_X_FEATURES_P5,N,8u*1024u*1024u,STYLES,GLYPHS,PAINTS,CHARADE_X_RECORD_MAX,W,H,CHARADE_CELL_TEXT_CAP};
    charade_x_bank banks[2]={{styles[0],glyphs[0],paints[0],STYLES,GLYPHS,PAINTS},{styles[1],glyphs[1],paints[1],STYLES,GLYPHS,PAINTS}};
    charade_status st=charade_x_receiver_init(&receiver,l,grids[0],grids[1],N,banks);
    if(st==CHARADE_OK)st=charade_x_receiver_enable_sparse(&receiver,words,sizeof words/sizeof words[0]);
    if(st==CHARADE_OK)st=charade_x_parser_init(&parser,&receiver,mode);
    uint8_t buf[4096];uint64_t total=0;
    while(st==CHARADE_OK){size_t got=fread(buf,1,sizeof buf,stdin),used=0;if(!got)break;
        st=charade_x_feed(&parser,buf,got,&used);total+=used;}
    if(st==CHARADE_OK&&ferror(stdin))st=CHARADE_ERR_IO;
    if(st==CHARADE_OK)st=charade_x_finish(&parser);
    if(st!=CHARADE_OK||!receiver.seq){fprintf(stderr,"capture rejected at byte %llu: %s\n",(unsigned long long)total,st==CHARADE_OK?"no committed frame":charade_status_string(st));return 1;}
    fprintf(stderr,"CHX epoch=%u seq=%u grid=%ux%u styles=%zu glyphs=%zu paints=%zu bytes=%llu\n",(unsigned)receiver.epoch,(unsigned)receiver.seq,(unsigned)receiver.width,(unsigned)receiver.height,receiver.styles,receiver.glyphs,receiver.paints,(unsigned long long)total);
    const charade_x_bank *b=receiver.bank+receiver.active;uint16_t previous=UINT16_MAX;
    for(uint32_t y=0;y<receiver.height;++y){for(uint32_t x=0;x<receiver.width;++x){
        charade_cell8 c=receiver.front[(size_t)y*receiver.width+x];if(c.flags==CHARADE_CELL8_CONT)continue;
        if(ansi&&previous!=c.style){char bytes[128];charade_out out;charade_out_init(&out,bytes,sizeof bytes);
            st=charade_sgr(&out,b->styles[c.style].base,CHARADE_PROFILE_TRUECOLOR);if(st!=CHARADE_OK)return 1;
            if(fwrite(bytes,1,out.len,stdout)!=out.len)return 1;
            previous=c.style;}
        if(c.glyph&CHARADE_GLYPH_POOL){const charade_glyph_entry *g=b->glyphs+(c.glyph&~CHARADE_GLYPH_POOL);if(fwrite(g->text,1,g->len,stdout)!=g->len)return 1;}
        else {char txt[4];size_t n=charade_compact_scalar_utf8(c.glyph,txt);if(fwrite(txt,1,n,stdout)!=n)return 1;}}
        if(ansi){if(fputs("\033[0m",stdout)==EOF)return 1;previous=UINT16_MAX;}
        if(fputc('\n',stdout)==EOF)return 1;}
    return fflush(stdout)==0?0:1;
}
int main(int argc,char **argv){
    if(argc<2||argc>3||(strcmp(argv[1],"--binary")&&strcmp(argv[1],"--dcs"))||(argc==3&&strcmp(argv[2],"--ansi"))){fprintf(stderr,"usage: %s --binary|--dcs [--ansi] < capture\n",argv[0]);return 2;}
    return inspect(!strcmp(argv[1],"--binary")?CHARADE_X_MODE_BINARY:CHARADE_X_MODE_DCS,argc==3);
}
