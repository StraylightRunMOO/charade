#include "charade.h"
#include <stddef.h>
#include <stdint.h>

int LLVMFuzzerTestOneInput(const uint8_t *data, size_t len)
{
    size_t offset = 0u;
    charade_input_parser parser;
    charade_msg messages[32];
    size_t written = 0u;
    while (offset < len) {
        charade_cluster cluster;
        if (charade_grapheme_next((const char *)data,len,offset,&cluster) != CHARADE_OK ||
            cluster.len == 0u) return 0;
        offset += cluster.len;
    }
    charade_input_init(&parser);
    (void)charade_input_feed(&parser,(const char *)data,len,messages,32u,&written);
    return 0;
}
