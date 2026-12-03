// Copyright 2025-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#pragma once

#include <stdint.h>
#include <stdlib.h>

#include "camera.h"  // ALIGNED_4

extern const int8_t kernels_yuv422[16*32];
extern const int16_t kernels_yuv422_sat[16];
extern const int8_t kernels_yuv422_wb_g[32];
extern const int8_t kernels_yuv422_wb_k[32];
