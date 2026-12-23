#ifndef LIONDEN_PANEL_MATH_H
#define LIONDEN_PANEL_MATH_H

#include <float.h>
#include <limits.h>
#include <stdint.h>

/* The hardware bottom framebuffer is exactly 320x240. Always clip before
 * forming a framebuffer pointer, including for unexpected media metadata. */
static inline int lionden_clip_panel_rect(int *x, int *y, int *w, int *h)
{
    if (*w <= 0 || *h <= 0) return 0;
    int64_t right = (int64_t)*x + *w, bottom = (int64_t)*y + *h;
    int left = *x < 0 ? 0 : *x, top = *y < 0 ? 0 : *y;
    if (right > 320) right = 320;
    if (bottom > 240) bottom = 240;
    if (left >= right || top >= bottom) return 0;
    *x = left; *y = top;
    *w = (int)(right - left); *h = (int)(bottom - top);
    return 1;
}

/* Clamp before converting to an integer, even if a demuxer reports an
 * invalid duration, huge seek value, NaN or infinity. */
static inline int lionden_timeline_px(double seconds, double duration, int width)
{
    if (width <= 0 || !(duration > 0) || duration > DBL_MAX ||
        !(seconds >= 0) || seconds > DBL_MAX) return 0;
    if (seconds >= duration) return width;
    return (int)((seconds / duration) * width);
}

static inline int lionden_display_seconds(double seconds)
{
    if (!(seconds >= 0) || seconds > INT_MAX) return 0;
    return (int)seconds;
}

#endif
