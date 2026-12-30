#pragma once
#include <stdint.h>

/* The renderer owns the current frame until the synchronous flip. The window
 * thread receives a snapshot under s_frame_lock and never reads guest RAM. */
enum { TA_BAND_X=208, TA_BAND_Y=316, TA_BAND_W=224, TA_BAND_H=84, TA_HD_W=1440, TA_HD_H=1080 };

typedef struct {
    int x, y, w, h;          /* ink bounds in the 1440x1080 viewport */
    uint32_t color;          /* original double-modulate tint and opacity */
} TaTitleRun;

typedef struct {
    TaTitleRun run[6];
    char text[3][16];
    uint32_t background[TA_BAND_H][TA_BAND_W];
    uint32_t glow[64][64];
    uint32_t surface;
    unsigned count;
} TaTitleFrame;

int ta_title_take(TaTitleFrame *out, uint32_t surface, uint32_t pitch);
