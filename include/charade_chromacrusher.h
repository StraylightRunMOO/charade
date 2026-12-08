/* charade_chromacrusher.h -- optional fast xterm matching via ChromaCrusher */
#ifndef CHARADE_CHROMACRUSHER_H_INCLUDED
#define CHARADE_CHROMACRUSHER_H_INCLUDED

#include "charade.h"
#include <ChromaCrusher.h>

/** Initialize a quantizer with caller-owned xterm-256 palette storage.
 *  Keep palette alive as required by the installed ChromaCrusher version. */
static inline int charade_cc_init_xterm(ChromaCrusherQuantizer *quantizer,
                                      ColorRGB *palette)
{
    unsigned i;
    if (quantizer == NULL || palette == NULL) return 0;
    for (i = 0u; i < 256u; ++i) {
        uint8_t r, g, b;
        charade_xterm256_rgb((uint8_t)i,&r,&g,&b);
        palette[i].r = r;
        palette[i].g = g;
        palette[i].b = b;
    }
    return cc_initialize(quantizer,palette);
}

/** Quantize one sRGB triplet. ChromaCrusher owns the SIMD dispatch policy. */
static inline uint8_t charade_cc_from_rgb(ChromaCrusherQuantizer *quantizer,
                                        uint8_t r, uint8_t g, uint8_t b)
{
    ColorRGB color;
    color.r = r;
    color.g = g;
    color.b = b;
    return cc_quantize(quantizer,&color);
}

#endif /* CHARADE_CHROMACRUSHER_H_INCLUDED */
