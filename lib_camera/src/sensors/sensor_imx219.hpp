// Copyright 2023-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#pragma once

#ifdef __cplusplus

#include "camera_mipi.h"
#include "sensor_base.hpp"
#include "sensor_wrapper.h"


namespace sensor {

class IMX219 : public SensorBase {

  private:

    /**
     * @brief Sensor resolution, RAW format and binning mode
     */
    resolution_t frame_res;
    pixel_format_t pix_fmt;
    binning_t binning_2x2;

    uint16_t x_len;     ///< Output width in pixels (after binning)
    uint16_t y_len;     ///< Output height in pixels (after binning)
    uint16_t x_offset;  ///< First pixel array column read (full resolution, even)
    uint16_t y_offset;  ///< First pixel array row read (full resolution, even)

    uint16_t frame_length;    ///< Frame length in lines, 0 keeps the sensor default
    uint16_t max_exp_lines;   ///< Exposure cap in lines, 0xFFFF means no cap

    /**
     * @brief Computes `frame_length` and `max_exp_lines` for streaming mode.
     *
     * The frame length gives a frame period of 1 / CONFIG_STREAMING_FPS. It is never shorter
     * than the readout plus STREAMING_BLANK_LINES: if the target fps is not reachable the
     * sensor runs as fast as possible. Exposure is capped to frame_length - EXPOSURE_FL_MARGIN,
     * otherwise the sensor would extend the frame. Without CONFIG_STREAMING the sensor
     * defaults are kept and exposure is not capped.
     */
    void compute_streaming_timing();

    /**
     * @brief Get X and Y lenghts
     */
    void get_x_y_len();

    /**
     * @brief Calculates offsets
     *
     * @param centralise If set, offsets will be calculated to centralise the frame, otherwise will start from (0, 0)
     */
    void get_offsets_and_check_ranges(centralise_t centralize);

    /**
     * @brief Checks that given resolution, binning mode and offsets are within sensor limits
     */
    void check_ranges();

    /**
     * @brief Adjusts offsets so they will be even numbers
     */
    void adjust_offsets();

    /**
     * @brief Get pixel format register table
     *
     * @param format_regs Pointer to I2C line structure to fill
     */
    i2c_table_t get_pxl_fmt_table();

    /**
     * @brief Get resolution register table
     *
     * @param resolution_regs Pointer to I2C line structure to fill
     */
    i2c_table_t get_res_table();

    /**
     * @brief Get exposure gains register table
     *
     * @param dBGain      Exposure gain in dB, can enable different types of camera gain
     */
    i2c_table_t get_exp_gains_table(uint32_t dBGain);

  public:

    /**
     * @brief Construct new `IMX219`
     *
     * @param _conf       I2C master config to use for the sensor control
     * @param _res        Resolution config
     * @param _pix_fmt    RAW format
     * @param _binning    2x2 binning mode
     * @param _centralize If set, offsets will be calculated to centralise the frame, otherwise will start from (0, 0)
     * @note This will initialize I2C interface
     */
    IMX219(i2c_config_t _conf, resolution_t _res, pixel_format_t _pix_fmt, binning_t _binning, centralise_t _centralize);

    /**
     * @brief Construct new `IMX219`
     *
     * @param _conf       I2C master config to use for the sensor control
     * @param _res        Resolution config
     * @param _pix_fmt    RAW format
     * @param _binning    2x2 binning mode
     * @param _x_offset   X offset
     * @param _y_offset   Y offset
     * @note This will initialize I2C interface
     */
    IMX219(i2c_config_t _conf, resolution_t _res, pixel_format_t _pix_fmt, binning_t _binning, uint16_t _x_offset, uint16_t _y_offset);

    /**
     * @brief Initialise sensor
     *
     * @returns           0 if succeeded, -1 if failed
     */
    int initialize();

    /**
     * @brief Start data stream
     *
     * @returns           0 if succeeded, -1 if failed
     */
    int stream_start();

    /**
     * @brief Stop data stream
     *
     * @returns           0 if succeeded, -1 if failed
     */
    int stream_stop();

    /**
     * @brief Set sensor exposure
     *
     * @param dBGain      Exposure gain in dB, can enable different types of camera gain
     * @returns           0 if succeeded, -1 if failed
     */
    int set_exposure(uint32_t dBGain);

    /**
     * @brief Set sensor resolution, binning mode, and RAW format
     *
     * @returns           0 if succeeded, -1 if failed
     */
    int configure();

    /**
     * @brief Control thread intry, will initialise and configure sensor inside
     *
     * @param c_control   Control channel
     */
    void control(chanend_t c_control);

    /**
     * @brief Set sensor orientation
     *
     * @param orientation FLIP_NONE, FLIP_VERTICAL
     */
    int set_orientation(orientation_t orientation);

    /**
     * @brief Set sensor test pattern
     *
     * @param pattern     Test pattern to set
     */
    int set_test_pattern(uint16_t pattern);

    /**
     * @brief Check if sensor is connected
     *
     * @returns           0 if succeeded, -1 if failed
     */
    int check_sensor_is_connected();

}; // IMX219

} // sensor

#endif // __cplusplus
