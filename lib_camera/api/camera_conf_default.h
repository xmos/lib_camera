// Copyright 2025-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#pragma once

#include "sensor_wrapper.h"  // binning_t, centralise_t, orientation_t

#ifdef __camera_conf_h_exists__
#include "camera_conf.h"
#endif

/**
 * @addtogroup camera_main
 * @{
 */

// High-Level Sensor Configuration
#ifndef SENSOR_WIDTH
#define SENSOR_WIDTH        800 ///< Sensor width in pixels
#endif

#ifndef SENSOR_HEIGHT
#define SENSOR_HEIGHT       800 ///< Sensor height in pixels
#endif

#ifndef CONFIG_FLIP
#define CONFIG_FLIP         FLIP_NONE ///< Flip mode: FLIP_NONE, FLIP_VERTICAL
#endif

#ifndef CONFIG_BINNING
#define CONFIG_BINNING      BINNING_ON ///< Binning mode: BINNING_ON or BINNING_OFF
#endif

#ifndef CONFIG_CENTRALISE
#define CONFIG_CENTRALISE   CENTRALISE_ON ///< Centralise mode: CENTRALISE_ON or CENTRALISE_OFF
#endif

#ifndef CONFIG_APPLY_AWB
#define CONFIG_APPLY_AWB    (1) ///< Apply White Balance: 0 skip, 1 apply
#endif

#ifndef CONFIG_APPLY_AE
#define CONFIG_APPLY_AE     (1) ///< Apply Auto Exposure: 0 to skip, 1 apply once, 2 continuous
#endif

#ifndef CONFIG_STREAMING
#define CONFIG_STREAMING    (0) ///< Sensor mode: 0 start/stop the sensor per capture, 1 continuous streaming
#endif

#ifndef CONFIG_STREAMING_FPS
#define CONFIG_STREAMING_FPS (30) ///< Target frame rate in streaming mode (caps the exposure time)
#endif

#ifndef CONFIG_STREAMING_PCK_DIV
#define CONFIG_STREAMING_PCK_DIV (5) ///< Pixel clock divider: 5 = 29.9 us/line, 10 = 59.9 us/line
#endif

#ifndef CONFIG_STREAMING_LINE_LENGTH
#define CONFIG_STREAMING_LINE_LENGTH (3448) ///< Line length (>= 3448), 6896 doubles the line time
#endif

// MIPI ports and clock block (see the Resource Usage section)
#ifndef CAMERA_PORT_MIPI_CLK
#define CAMERA_PORT_MIPI_CLK XS1_PORT_1O ///< MIPI clock port
#endif

#ifndef CAMERA_PORT_MIPI_RXA
#define CAMERA_PORT_MIPI_RXA XS1_PORT_1E ///< MIPI active port
#endif

#ifndef CAMERA_PORT_MIPI_RXV
#define CAMERA_PORT_MIPI_RXV XS1_PORT_1I ///< MIPI valid port
#endif

#ifndef CAMERA_PORT_MIPI_RXD
#define CAMERA_PORT_MIPI_RXD XS1_PORT_8A ///< MIPI data port
#endif

#ifndef CAMERA_CLKBLK_MIPI
#define CAMERA_CLKBLK_MIPI XS1_CLKBLK_1 ///< MIPI clock block
#endif

/// @} addtogroup camera_main
