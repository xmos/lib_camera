// Copyright 2023-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#pragma once

#include <stdint.h>

#include "camera_api.h"


C_API_START

/** 
 * @defgroup camera_utils Utility functions for camera operations
 * @{
 */

void hwtimer_delay_ticks(unsigned ticks);
void hwtimer_delay_milliseconds(unsigned delay);
void hwtimer_delay_seconds(unsigned int delay);
void xmemcpy(void* dst, const void* src, unsigned bytes);

/// @} endgroup camera_utils

C_API_END
