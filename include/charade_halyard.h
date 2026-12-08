/* charade_halyard.h -- optional zero-copy line views from StraylightRunMOO/halyard */
#ifndef CHARADE_HALYARD_H_INCLUDED
#define CHARADE_HALYARD_H_INCLUDED

#include "charade.h"
#include <halyard.h>

typedef struct charade_halyard_draw {
    charade_canvas *canvas;
    charade_style style;
    uint32_t first_line;
    uint32_t line_count;
    charade_status status;
} charade_halyard_draw;

static inline bool charade__halyard_line(size_t index, const char *text, size_t len,
                                       void *context)
{
    charade_halyard_draw *draw = (charade_halyard_draw *)context;
    if (index < draw->first_line) return true;
    if (draw->line_count >= draw->canvas->height) return false;
    draw->status = charade_canvas_draw_text(draw->canvas,0u,draw->line_count,
                                          text,len,draw->style,NULL);
    ++draw->line_count;
    return draw->status == CHARADE_OK;
}

/** Draw visible hard lines without extracting or copying the rope document. */
static inline charade_status charade_halyard_draw_lines(halyard_t *document,
                                                     charade_canvas *canvas,
                                                     uint32_t first_line,
                                                     charade_style style)
{
    charade_halyard_draw draw;
    if (document == NULL || canvas == NULL) return CHARADE_ERR_NULL;
    draw.canvas = canvas;
    draw.style = style;
    draw.first_line = first_line;
    draw.line_count = 0u;
    draw.status = CHARADE_OK;
    halyard_each_line(document,charade__halyard_line,&draw);
    return draw.status;
}

#endif /* CHARADE_HALYARD_H_INCLUDED */
