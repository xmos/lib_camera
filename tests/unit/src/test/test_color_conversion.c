// Copyright 2020-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#include <stdint.h>
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <assert.h>
#include <stdarg.h>
#include <math.h>

#include "unity_fixture.h"

#include "camera_conv.h"
#include "helpers.h"

// defined in raw8_block_to_yuv422.S
extern void raw8_block_to_yuv422(
    int8_t *dst,
    int8_t *src,
    unsigned img_width,
    unsigned line_size
);


#define INV_DELTA 20  // error allowed in YUV RGB color conversion 
#define num_tests 3

// Define color conversion table and initialize random
color_table_t ct_test_vector[num_tests];

// Unity
TEST_GROUP_RUNNER(color_conversion) {
  RUN_TEST_CASE(color_conversion, conversion__yuv_to_rgb);
  RUN_TEST_CASE(color_conversion, conversion__rgb_to_yuv);
  RUN_TEST_CASE(color_conversion, conversion__rgb_to_gs);
  RUN_TEST_CASE(color_conversion, conversion__raw_to_yuv2);
  RUN_TEST_CASE(color_conversion, conversion__raw_to_yuv2_flat);
  RUN_TEST_CASE(color_conversion, conversion__raw_to_yuv2_color_bars);
}
TEST_GROUP(color_conversion);
TEST_SETUP(color_conversion) { fflush(stdout); print_separator("color_conversion");}
TEST_TEAR_DOWN(color_conversion) {}

// Tests
TEST(color_conversion, conversion__yuv_to_rgb)
{
  // initialize with random values
  fill_color_table_uint8(&ct_test_vector[0], num_tests, YUV_TO_RGB);

  for(size_t i = 0; i < num_tests; i++)
  {
    // Define color table 
    color_table_t ct_ref = ct_test_vector[i];
    color_table_t ct_result = {0};

    // Test the converison
    yuv_to_rgb_ct(&ct_ref, &ct_result);

    printColorTable(&ct_ref, 1);
    printColorTable(&ct_result, 0);

    // Ensure conversion is correct
    TEST_ASSERT_INT_WITHIN(INV_DELTA, ct_ref.R, ct_result.R);
    TEST_ASSERT_INT_WITHIN(INV_DELTA, ct_ref.G, ct_result.G);
    TEST_ASSERT_INT_WITHIN(INV_DELTA, ct_ref.B, ct_result.B);
  }
}

TEST(color_conversion, conversion__rgb_to_yuv)
{
  // initialize with random values
  fill_color_table_uint8(&ct_test_vector[0], num_tests, RGB_TO_YUV);

  for(size_t i = 0; i < num_tests; i++)
  {
    // Define color table 
    color_table_t ct_ref = ct_test_vector[i];
    color_table_t ct_result = {0};

    // Test the converison
    rgb_to_yuv_ct(&ct_ref, &ct_result);

    printColorTable(&ct_ref, 1);
    printColorTable(&ct_result, 0);

    // Printing the extracted bytes
    TEST_ASSERT_INT_WITHIN(INV_DELTA, ct_ref.Y, ct_result.Y);
    TEST_ASSERT_INT_WITHIN(INV_DELTA, ct_ref.U, ct_result.U);
    TEST_ASSERT_INT_WITHIN(INV_DELTA, ct_ref.V, ct_result.V);
  }
}

TEST(color_conversion, conversion__rgb_to_gs)
{
  const unsigned num_pix = 32;
  ALIGNED_4
  int8_t img[num_tests][num_pix * 3];
  int8_t gs_img4[num_pix];
  int8_t gs_img16[num_pix];
  int8_t gs_img_ref[num_pix];

  fill_array_rand_int8((int8_t *)img, num_tests * num_pix * 3);

  for(unsigned i = 0; i < num_tests; i++) {
    camera_rgb_to_greyscale4(gs_img4, &img[i][0], num_pix);
    camera_rgb_to_greyscale16(gs_img16, &img[i][0], num_pix);
    rgb_to_greyscale_float(gs_img_ref, &img[i][0], num_pix);

    for(unsigned j = 0; j < num_pix; j++) {
      TEST_ASSERT_INT8_WITHIN(1, gs_img4[j], gs_img_ref[j]);
      TEST_ASSERT_INT8_WITHIN(1, gs_img16[j], gs_img_ref[j]);
    }
  }
}

// ---- raw8_block_to_yuv422: white balance on raw (clipped), then BT.601 ----

#define YUV2_W  32            // output pixels (YUYV, 2 bytes each)
#define YUV2_LN (YUV2_W * 2)  // raw input row, downsampled by 2

static int clamp_i8(int x) { return x > 127 ? 127 : (x < -128 ? -128 : x); }

// bit exact model of the kernel white balance: vladd (sat), then vlmul (x * g + 32) >> 6,
// which saturates symmetrically (-127..127)
static int wb_vpu(int x, int k, int g) {
  int t = clamp_i8(x + k);
  int m = (t * g + 32) >> 6;
  return m > 127 ? 127 : (m < -127 ? -127 : m);
}

// bit exact model of vlmaccr + vlsat (>> 7, rounded)
static int bt601_vpu(int r, int g, int b, int cy, int cu, int cv) {
  return clamp_i8((cy * r + cu * g + cv * b + 64) >> 7);
}

// ideal white balance in the uint8 domain, as the RGB modes
static float wb_ideal(int x, float gain) {
  float t = (x + 128) * gain - 128;
  return t > 127 ? 127 : (t < -128 ? -128 : t);
}

static int bt601(float r, float g, float b, int cy, int cu, int cv) {
  return clamp_i8((int)lroundf((cy * r + cu * g + cv * b) / 128.0f));
}

// flat raw block: row 0 is R G R G ..., row 1 is G B G B ...
static void fill_block(int8_t src[2][YUV2_LN], int8_t r, int8_t g, int8_t b) {
  for (unsigned j = 0; j < YUV2_LN; j += 2) {
    src[0][j] = r; src[0][j + 1] = g;
    src[1][j] = g; src[1][j + 1] = b;
  }
}

TEST(color_conversion, conversion__raw_to_yuv2) // every value on every channel: bit exact model, close to ideal
{
  int8_t src[2][YUV2_LN] ALIGNED_8;
  int8_t dst[YUV2_W * 2] ALIGNED_8;
  const float gr = 98 / 64.0f, gb = 102 / 64.0f;
  unsigned vpu_mismatch = 0;
  int max_err = 0;

  for (unsigned it = 0; it < 64; it++) {
    for (unsigned j = 0; j < YUV2_LN; j++) {
      src[0][j] = (int8_t)((it * 64 + j * 37) & 0xFF);
      src[1][j] = (int8_t)((it * 64 + j * 53 + 11) & 0xFF);
    }
    raw8_block_to_yuv422(dst, &src[0][0], YUV2_W, YUV2_LN);

    for (unsigned blk = 0; blk < YUV2_W; blk++) {
      int r = src[0][2 * blk], g = src[0][2 * blk + 1], b = src[1][2 * blk + 1];
      int rv = wb_vpu(r, 44, 98), gv = wb_vpu(g, 0, 64), bv = wb_vpu(b, 48, 102);
      float rf = wb_ideal(r, gr), gf = g, bf = wb_ideal(b, gb);
      int y_out = dst[2 * blk];
      if (y_out != bt601_vpu(rv, gv, bv, 38, 75, 15)) vpu_mismatch++;
      int err = abs(y_out - bt601(rf, gf, bf, 38, 75, 15)); if (err > max_err) max_err = err;
      if ((blk & 1) == 0) { // U and V from the even block
        int u_out = dst[2 * blk + 1], v_out = dst[2 * blk + 3];
        if (u_out != bt601_vpu(rv, gv, bv, -22, -42, 64)) vpu_mismatch++;
        if (v_out != bt601_vpu(rv, gv, bv, 64, -54, -10)) vpu_mismatch++;
        err = abs(u_out - bt601(rf, gf, bf, -22, -42, 64)); if (err > max_err) max_err = err;
        err = abs(v_out - bt601(rf, gf, bf, 64, -54, -10)); if (err > max_err) max_err = err;
      }
    }
  }
  printf("raw8_block_to_yuv422: vpu model mismatches %u, max error vs ideal %d\n", vpu_mismatch, max_err);
  TEST_ASSERT_EQUAL_UINT(0, vpu_mismatch);
  TEST_ASSERT_INT_WITHIN(2, 0, max_err);
}

TEST(color_conversion, conversion__raw_to_yuv2_flat) // saturated sensor is white, black is black
{
  int8_t src[2][YUV2_LN] ALIGNED_8;
  int8_t dst[YUV2_W * 2] ALIGNED_8;
  const int8_t levels[] = {-128, -64, 0, 64, 127};
  for (unsigned l = 0; l < sizeof(levels); l++) {
    fill_block(src, levels[l], levels[l], levels[l]);
    raw8_block_to_yuv422(dst, &src[0][0], YUV2_W, YUV2_LN);
    printf("raw %4d -> Y %4d U %4d V %4d (uint8: Y %3d U %3d V %3d)\n",
      levels[l], dst[0], dst[1], dst[3], dst[0] + 128, dst[1] + 128, dst[3] + 128);
  }
  fill_block(src, 127, 127, 127);
  raw8_block_to_yuv422(dst, &src[0][0], YUV2_W, YUV2_LN);
  TEST_ASSERT_INT_WITHIN(1, 127, dst[0]);
  TEST_ASSERT_INT_WITHIN(1, 0, dst[1]);
  TEST_ASSERT_INT_WITHIN(1, 0, dst[3]);
  fill_block(src, -128, -128, -128);
  raw8_block_to_yuv422(dst, &src[0][0], YUV2_W, YUV2_LN);
  TEST_ASSERT_INT_WITHIN(1, -128, dst[0]);
  TEST_ASSERT_INT_WITHIN(1, 0, dst[1]);
  TEST_ASSERT_INT_WITHIN(1, 0, dst[3]);
}

TEST(color_conversion, conversion__raw_to_yuv2_color_bars) // fully on/off channels give BT.601 values
{
  int8_t src[2][YUV2_LN] ALIGNED_8;
  int8_t dst[YUV2_W * 2] ALIGNED_8;
  // R G B (1 = 255, 0 = 0) and expected Y U V (uint8, BT.601 full range)
  const struct { const char* name; int r, g, b; int y, u, v; } bars[] = {
    {"white",   1, 1, 1, 255, 128, 128},
    {"yellow",  1, 1, 0, 226,   1, 149},
    {"cyan",    0, 1, 1, 179, 171,   0},
    {"green",   0, 1, 0, 150,  44,  21},
    {"magenta", 1, 0, 1, 105, 212, 235},
    {"red",     1, 0, 0,  76,  85, 255},
    {"blue",    0, 0, 1,  29, 255, 107},
    {"black",   0, 0, 0,   0, 128, 128},
  };
  for (unsigned i = 0; i < sizeof(bars) / sizeof(bars[0]); i++) {
    fill_block(src, bars[i].r ? 127 : -128, bars[i].g ? 127 : -128, bars[i].b ? 127 : -128);
    raw8_block_to_yuv422(dst, &src[0][0], YUV2_W, YUV2_LN);
    int y = dst[0] + 128, u = dst[1] + 128, v = dst[3] + 128;
    printf("%-8s Y %3d U %3d V %3d (expected %3d %3d %3d)\n", bars[i].name, y, u, v, bars[i].y, bars[i].u, bars[i].v);
    TEST_ASSERT_INT_WITHIN(2, bars[i].y, y);
    TEST_ASSERT_INT_WITHIN(2, bars[i].u, u);
    TEST_ASSERT_INT_WITHIN(2, bars[i].v, v);
  }
}
