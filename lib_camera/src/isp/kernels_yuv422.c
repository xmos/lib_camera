// Copyright 2025-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#include <stdint.h>
#include "kernels_yuv.h"

// BT.601 x128, U and V rows sum to 0 (grey -> neutral chroma), Y row sums to 128 (full range)
static const int8_t a = 38, b = 75, c = 15;
static const int8_t d = -22, e = -42, f = 64;
static const int8_t g = 64, h = -54, i = -10;

// white balance gains in Q6 and offsets k = 128 - 128 / gain (signed int8 domain)
#define WB_GR   98   // 1.531
#define WB_GG   64   // 1.0
#define WB_GB   102  // 1.594
#define WB_KR   44
#define WB_KG   0
#define WB_KB   48

// block in vR: row 0 is R G R G ..., row 1 is G B G B ...
const int8_t kernels_yuv422_wb_g[32] ALIGNED_4 = {
    WB_GR, WB_GG, WB_GR, WB_GG, WB_GR, WB_GG, WB_GR, WB_GG,
    WB_GR, WB_GG, WB_GR, WB_GG, WB_GR, WB_GG, WB_GR, WB_GG,
    WB_GG, WB_GB, WB_GG, WB_GB, WB_GG, WB_GB, WB_GG, WB_GB,
    WB_GG, WB_GB, WB_GG, WB_GB, WB_GG, WB_GB, WB_GG, WB_GB,
};
const int8_t kernels_yuv422_wb_k[32] ALIGNED_4 = {
    WB_KR, WB_KG, WB_KR, WB_KG, WB_KR, WB_KG, WB_KR, WB_KG,
    WB_KR, WB_KG, WB_KR, WB_KG, WB_KR, WB_KG, WB_KR, WB_KG,
    WB_KG, WB_KB, WB_KG, WB_KB, WB_KG, WB_KB, WB_KG, WB_KB,
    WB_KG, WB_KB, WB_KG, WB_KB, WB_KG, WB_KB, WB_KG, WB_KB,
};

const int8_t kernels_yuv422[16*32] ALIGNED_4 = {
    // kernels_yuv_v6
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, g, h, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, i, 0, 0,
    // kernels_yuv_y7
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, a, b,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, c,
    // kernels_yuv_u6
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, d, e, 0, 0,
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, f, 0, 0,
    // kernels_yuv_y6
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, a, b, 0, 0,   
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, c, 0, 0,
    // kernels_yuv_v4
    0, 0, 0, 0, 0, 0, 0, 0, g, h, 0, 0, 0, 0, 0, 0,  
    0, 0, 0, 0, 0, 0, 0, 0, 0, i, 0, 0, 0, 0, 0, 0, 
    // kernels_yuv_y5
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, a, b, 0, 0, 0, 0, 
    0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, c, 0, 0, 0, 0,  
    // kernels_yuv_u4
    0, 0, 0, 0, 0, 0, 0, 0, d, e, 0, 0, 0, 0, 0, 0,  
    0, 0, 0, 0, 0, 0, 0, 0, 0, f, 0, 0, 0, 0, 0, 0,
    // kernels_yuv_y4
    0, 0, 0, 0, 0, 0, 0, 0, a, b, 0, 0, 0, 0, 0, 0,  
    0, 0, 0, 0, 0, 0, 0, 0, 0, c, 0, 0, 0, 0, 0, 0,
    // kernels_yuv_v2
    0, 0, 0, 0, g, h, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 
    0, 0, 0, 0, 0, i, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 
    // kernels_yuv_y3
    0, 0, 0, 0, 0, 0, a, b, 0, 0, 0, 0, 0, 0, 0, 0, 
    0, 0, 0, 0, 0, 0, 0, c, 0, 0, 0, 0, 0, 0, 0, 0, 
    // kernels_yuv_u2
    0, 0, 0, 0, d, e, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 
    0, 0, 0, 0, 0, f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    // kernels_yuv_y2
    0, 0, 0, 0, a, b, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 
    0, 0, 0, 0, 0, c, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    // kernels_yuv_v0,
    g, h, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, i, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    // kernels_yuv_y1, 
    0, 0, a, b, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, 0, 0, c, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    // kernels_yuv_u0, 
    d, e, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, f, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    // kernels_yuv_y0,
    a, b, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0, c, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};

const int16_t kernels_yuv422_sat[16] ALIGNED_4 = {
    7,7,7,7,
    7,7,7,7,
    7,7,7,7,
    7,7,7,7,
};
