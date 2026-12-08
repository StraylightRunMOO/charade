/* charade_chroma.h -- optional perceptual color matching via StraylightRunMOO/chroma */
#ifndef CHARADE_CHROMA_H_INCLUDED
#define CHARADE_CHROMA_H_INCLUDED

#include "charade.h"
#include <chroma.h>

/** Precompute CIE Lab (D65) for the xterm-256 palette into caller storage. */
static inline void charade_chroma_xterm_lab(lab_t *restrict palette)
{
    unsigned i;
    if (palette == NULL) return;
    for (i = 0u; i < 256u; ++i) {
        uint8_t r, g, b;
        srgb_t srgb;
        xyz_t xyz;
        charade_xterm256_rgb((uint8_t)i,&r,&g,&b);
        srgb.r = (float)r / 255.0f;
        srgb.g = (float)g / 255.0f;
        srgb.b = (float)b / 255.0f;
        xyz = chroma_srgb_to_xyz(&srgb);
        palette[i] = chroma_xyz_to_lab(&xyz,NULL);
    }
}

/** Find the nearest cached xterm color with CIE76 Lab distance. */
static inline uint8_t charade_chroma_xterm_from_rgb(const lab_t *restrict palette,
                                                   uint8_t r, uint8_t g, uint8_t b)
{
    srgb_t srgb;
    xyz_t xyz;
    lab_t target;
    float best = 0.0f;
    uint8_t best_index = 16u;
    unsigned i;
    if (palette == NULL) return charade_xterm256_from_rgb(r,g,b);
    srgb.r = (float)r / 255.0f;
    srgb.g = (float)g / 255.0f;
    srgb.b = (float)b / 255.0f;
    xyz = chroma_srgb_to_xyz(&srgb);
    target = chroma_xyz_to_lab(&xyz,NULL);
    for (i = 16u; i < 256u; ++i) {
        float distance = chroma_delta_e76(&target,&palette[i]);
        if (i == 16u || distance < best) {
            best = distance;
            best_index = (uint8_t)i;
        }
    }
    return best_index;
}

#endif /* CHARADE_CHROMA_H_INCLUDED */
