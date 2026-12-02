#pragma once
/* 128x64 monochrome framebuffer in SSD1306 page format (buf[page * 128 + x], bit 0 = top row of the page),
 * so the driver can send it unchanged. 5x7 font, upper case only, drawn at an integer scale. */
#include <stdint.h>
#include <stdbool.h>

#define GFX_W 128
#define GFX_H 64

typedef struct { uint8_t buf[GFX_W * GFX_H / 8]; } scale_fb_t;

void scale_fb_clear(scale_fb_t *fb);
void scale_fb_pixel(scale_fb_t *fb, int x, int y, bool on);
bool scale_fb_get(const scale_fb_t *fb, int x, int y);
void scale_fb_rect(scale_fb_t *fb, int x, int y, int w, int h, bool fill);   /* outline or filled */
void scale_fb_invert(scale_fb_t *fb, int x, int y, int w, int h);

/* Draw text, lower case is shown as upper case. '~' draws a down arrow, '^' an up arrow.
 * Each character advances 6 * scale pixels. Returns the width drawn. */
int scale_fb_text(scale_fb_t *fb, int x, int y, int scale, const char *s);
int scale_fb_text_width(const char *s, int scale);
