/* charade_notcurses.h -- optional Notcurses renderer for charade.h (MIT) */
#ifndef CHARADE_NOTCURSES_H_INCLUDED
#define CHARADE_NOTCURSES_H_INCLUDED

#include "charade.h"
#include <notcurses/notcurses.h>
#include <string.h>

/** Borrowed Notcurses renderer state; initialization occurs outside frame loops. */
typedef struct charade_notcurses {
    struct notcurses *nc;
    struct ncplane *plane;
} charade_notcurses;

/** Start Notcurses on the standard plane. Returns CHARADE_ERR_IO on startup failure. */
static inline charade_status charade_notcurses_init(charade_notcurses *state,
                                                 bool alternate_screen)
{
    notcurses_options options;
    if (state == NULL) return CHARADE_ERR_NULL;
    memset(&options,0,sizeof(options));
    options.flags = NCOPTION_SUPPRESS_BANNERS;
    if (!alternate_screen) options.flags |= NCOPTION_NO_ALTERNATE_SCREEN;
    state->nc = notcurses_init(&options,NULL);
    if (state->nc == NULL) return CHARADE_ERR_IO;
    state->plane = notcurses_stdplane(state->nc);
    if (state->plane == NULL) {
        (void)notcurses_stop(state->nc);
        state->nc = NULL;
        return CHARADE_ERR_IO;
    }
    return CHARADE_OK;
}

/** Render every non-continuation cell. This is the simple correctness backend;
 *  use the ANSI differential renderer when output bandwidth is the bottleneck. */
static inline charade_status charade_notcurses_present(charade_notcurses *state,
                                                    const charade_canvas *canvas)
{
    uint32_t y;
    if (state == NULL || canvas == NULL || state->nc == NULL || state->plane == NULL) {
        return CHARADE_ERR_NULL;
    }
    ncplane_erase(state->plane);
    for (y = 0u; y < canvas->height; ++y) {
        uint32_t x;
        const charade_cell *row = canvas->cells + (size_t)y * canvas->stride;
        for (x = 0u; x < canvas->width; ++x) {
            const charade_cell *cell = &row[x];
            unsigned styles = 0u;
            uint8_t r = 0u, g = 0u, b = 0u;
            char text[CHARADE_CELL_TEXT_CAP + 1u];
            if (cell->continuation) continue;
            if ((cell->style.attrs & CHARADE_ATTR_BOLD) != 0u) styles |= NCSTYLE_BOLD;
            if ((cell->style.attrs & CHARADE_ATTR_ITALIC) != 0u) styles |= NCSTYLE_ITALIC;
            if ((cell->style.attrs & CHARADE_ATTR_UNDERLINE) != 0u) styles |= NCSTYLE_UNDERLINE;
            if ((cell->style.attrs & CHARADE_ATTR_STRIKE) != 0u) styles |= NCSTYLE_STRUCK;
            if ((cell->style.attrs & CHARADE_ATTR_REVERSE) != 0u) styles |= NCSTYLE_REVERSE;
            if ((cell->style.attrs & CHARADE_ATTR_CONCEAL) != 0u) styles |= NCSTYLE_INVIS;
            if ((cell->style.attrs & CHARADE_ATTR_BLINK) != 0u) styles |= NCSTYLE_BLINK;
            if ((cell->style.attrs & CHARADE_ATTR_FAINT) != 0u) styles |= NCSTYLE_DIM;
            (void)ncplane_set_styles(state->plane,styles);
            if (cell->style.fg.kind != CHARADE_COLOR_DEFAULT) {
                if (cell->style.fg.kind == CHARADE_COLOR_RGB) {
                    r = cell->style.fg.r; g = cell->style.fg.g; b = cell->style.fg.b;
                } else {
                    charade_xterm256_rgb(cell->style.fg.index,&r,&g,&b);
                }
                if (ncplane_set_fg_rgb8(state->plane,r,g,b) < 0) return CHARADE_ERR_IO;
            } else if (ncplane_set_fg_default(state->plane) < 0) {
                return CHARADE_ERR_IO;
            }
            if (cell->style.bg.kind != CHARADE_COLOR_DEFAULT) {
                if (cell->style.bg.kind == CHARADE_COLOR_RGB) {
                    r = cell->style.bg.r; g = cell->style.bg.g; b = cell->style.bg.b;
                } else {
                    charade_xterm256_rgb(cell->style.bg.index,&r,&g,&b);
                }
                if (ncplane_set_bg_rgb8(state->plane,r,g,b) < 0) return CHARADE_ERR_IO;
            } else if (ncplane_set_bg_default(state->plane) < 0) {
                return CHARADE_ERR_IO;
            }
            if (cell->len != 0u) {
                memcpy(text,cell->text,cell->len);
                text[cell->len] = '\0';
                if (ncplane_putstr_yx(state->plane,(int)y,(int)x,text) < 0) {
                    return CHARADE_ERR_IO;
                }
            }
        }
    }
    return notcurses_render(state->nc) == 0 ? CHARADE_OK : CHARADE_ERR_IO;
}

/** Query standard-plane dimensions. */
static inline charade_status charade_notcurses_size(const charade_notcurses *state,
                                                 uint32_t *width, uint32_t *height)
{
    unsigned w, h;
    if (state == NULL || state->plane == NULL || width == NULL || height == NULL) {
        return CHARADE_ERR_NULL;
    }
    ncplane_dim_yx(state->plane,&h,&w);
    *width = w;
    *height = h;
    return CHARADE_OK;
}

/** Stop Notcurses and clear borrowed pointers. */
static inline charade_status charade_notcurses_shutdown(charade_notcurses *state)
{
    int result;
    if (state == NULL) return CHARADE_ERR_NULL;
    if (state->nc == NULL) return CHARADE_OK;
    result = notcurses_stop(state->nc);
    state->nc = NULL;
    state->plane = NULL;
    return result == 0 ? CHARADE_OK : CHARADE_ERR_IO;
}

#endif /* CHARADE_NOTCURSES_H_INCLUDED */
