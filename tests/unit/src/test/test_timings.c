// Copyright 2024-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <stdarg.h>

#include "unity_fixture.h"

#include "camera_conv.h"
#include "camera_isp.h"
#include "helpers.h"

// defined in lib_camera/src/isp/*.S
extern void raw8_block_to_yuv422(int8_t *dst, int8_t *src, unsigned img_width, unsigned line_size);
extern void split_chans_4ln_raw8_to_rgb(int8_t *img_ptr, int8_t *tmp_buff,
  unsigned img_ln, unsigned img_width, unsigned tmp_width);

// Unity
TEST_GROUP_RUNNER(timings) {
  printf("\n\nTimings table (approximate):\n");
  printf("| Cycles per Byte | Cycles per pixel | API name\n");
  RUN_TEST_CASE(timings, timing__yuv);
  RUN_TEST_CASE(timings, timing__gs);
  RUN_TEST_CASE(timings, timing__yuv_paths);
}
TEST_GROUP(timings);
TEST_SETUP(timings) { fflush(stdout); printf("-----------------|------------------|---------\n");}
TEST_TEAR_DOWN(timings) {}

// Tests
TEST(timings, timing__yuv)
{
  // Define number of tests
  const unsigned num_tests_timing = 10;
  const unsigned bpp = 3; // num bytes in rgb
  color_table_t ct_timing_array[num_tests_timing];
  fill_color_table_uint8(&ct_timing_array[0], num_tests_timing, RGB_TO_YUV);
    
  // VPU conversion
  unsigned start = measure_time();
  for(size_t i = 0; i < num_tests_timing; i++)
  {
    camera_rgb_to_yuv(
      ct_timing_array[i].R, 
      ct_timing_array[i].G, 
      ct_timing_array[i].B);
  }
  unsigned vpu_conv_time = measure_time() - start;

  // Non VPU conversion
  start = measure_time();
  for (size_t i = 0; i < num_tests_timing; i++)
  {
    rgbToYuv(
      ct_timing_array[i].R, 
      ct_timing_array[i].G, 
      ct_timing_array[i].B);
  }
  unsigned non_vpu_conv_time = measure_time() - start;

  // Compare the time
  static const char func_name[] = "camera_rgb_to_yuv";
  PRINT_TIME(func_name, vpu_conv_time, num_tests_timing, bpp);

  static const char func_name2[] = "naive float";
  PRINT_TIME(func_name2, non_vpu_conv_time, num_tests_timing, bpp);
}

TEST(timings, timing__gs)
{
  const unsigned num_pix = 64;
  const unsigned bpp = 3; // num bytes in rgb
  ALIGNED_4
  int8_t img[num_pix * 3];
  int8_t gs_img[num_pix];

  unsigned start = measure_time();
  camera_rgb_to_greyscale4(gs_img, img, num_pix);
  unsigned vpu4_time = measure_time() - start;

  start = measure_time();
  camera_rgb_to_greyscale16(gs_img, img, num_pix);
  unsigned vpu16_time = measure_time() - start;

  start = measure_time();
  rgb_to_greyscale_float(gs_img, img, num_pix);
  unsigned non_vpu_time = measure_time() - start;

  // Compare the time
  static const char func_name[] = "camera_rgb_to_greyscale4";
  PRINT_TIME(func_name, vpu4_time, num_pix, bpp);

  static const char func_name2[] = "camera_rgb_to_greyscale16";
  PRINT_TIME(func_name2, vpu16_time, num_pix, bpp);

  static const char func_name3[] = "naive float";
  PRINT_TIME(func_name3, non_vpu_time, num_pix, bpp);
}

// YUV2 output row: raw->yuv kernel vs raw->rgb2 + white balance + rgb->yuv
TEST(timings, timing__yuv_paths)
{
  #define YW 200  // output pixels per row
  #define YUV_ROW_BUDGET 5980  // 2 sensor lines of 29.9 us, in 10 ns ticks
  static int8_t raw[4][2 * YW] ALIGNED_8;
  static int8_t yuv[YW * 2] ALIGNED_8;
  static int8_t rgb[2 * YW * 3] ALIGNED_8;  // 2 output rows
  static uint32_t yuv_px[2 * YW];
  fill_array_rand_int8(&raw[0][0], sizeof(raw));

  // raw8_block_to_yuv422: 2 sensor rows -> 1 YUV row
  unsigned t0 = measure_time();
  raw8_block_to_yuv422(yuv, &raw[0][0], YW, 2 * YW);
  unsigned t_yuv = measure_time() - t0;


  // alternative: 4 sensor rows -> 2 RGB rows, WB, then RGB -> YUV per pixel
  image_cfg_t img = { .height = 2, .width = YW, .channels = 3, .size = sizeof(rgb), .ptr = rgb };
  t0 = measure_time();
  split_chans_4ln_raw8_to_rgb(rgb, &raw[0][0], 0, YW, 2 * YW);
  unsigned t1 = measure_time();
  camera_isp_white_balance_rows(&img, 0, 2);
  unsigned t2 = measure_time();
  for (unsigned i = 0; i < 2 * YW; i++) {
    yuv_px[i] = camera_rgb_to_yuv(rgb[3 * i], rgb[3 * i + 1], rgb[3 * i + 2]);
  }
  unsigned t3 = measure_time();

  // per output row, 10 ns ticks; budget is 2 sensor lines of 29.9 us in streaming mode
  printf("\nYUV2 row (%u px), ticks (10 ns) per output row:\n", YW);
  printf("  raw8_block_to_yuv422                %5u\n", t_yuv);
  printf("  raw -> rgb2                        %5u\n", (t1 - t0) / 2);
  printf("  white balance                      %5u\n", (t2 - t1) / 2);
  printf("  rgb -> yuv (camera_rgb_to_yuv)     %5u\n", (t3 - t2) / 2);
  printf("  total alternative                  %5u\n", (t3 - t0) / 2);
  printf("  budget (2 x 29.9 us)               %5u\n", YUV_ROW_BUDGET);
  (void)yuv_px;

  // streaming mode uses raw8_block_to_yuv422: it must fit the line budget
  TEST_ASSERT_LESS_THAN_UINT32(YUV_ROW_BUDGET, t_yuv);
}
