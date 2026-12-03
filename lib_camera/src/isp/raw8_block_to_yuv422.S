// Copyright 2025-2026 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

/*
 void raw8_block_to_yuv422(
    int8_t *dst,
    int8_t *src,
    unsigned img_width,
    unsigned line_size
 );

White balance on the raw block (per lane, saturated), then BT.601 in fixed point.
Clipping each channel after the white balance keeps saturated areas white, as in the RGB modes.
  raw = sat(raw + k)            vladd, k = 128 - 128 / gain
  raw = sat(raw * g >> 6)       vlmul, g = gain in Q6
  out = sat(M * raw >> 7)       vlmaccr x16 + vlsat
Adding k before the gain clips correctly at both ends: g * (x + k) = (x + 128) * gain - 128.
*/

.text
.issue_mode dual

#define FUNCTION_NAME   raw8_block_to_yuv422
#define NSTACKWORDS     16
#define STACK_VEC       (NSTACKWORDS - 12)
#define dst             r0
#define src             r1
#define img_width       r2
#define lns             r3 // line size

#define _16             r4
#define _32             r5
#define wb_k            r6
#define wb_g            r7

.align 16
.globl FUNCTION_NAME
.type FUNCTION_NAME, @function
.cc_top FUNCTION_NAME.func, FUNCTION_NAME

FUNCTION_NAME:
{ shr r2, img_width, 3    ; dualentsp NSTACKWORDS   }

std r4, r5, sp[0]
std r6, r7, sp[1]

ldaw r11, cp[kernels_yuv422_wb_k]
{ mov wb_k, r11           ;                         }
ldaw r11, cp[kernels_yuv422_wb_g]
{ mov wb_g, r11           ;                         }

ldc r11, 0x200
{ ldc _16, 16             ; vsetc r11               }

.loop_top:

  // make block 2x16 in stack
  { mov r5, src             ; ldaw r11, sp[STACK_VEC] }
  { add r5, r5, lns         ; vldc r5[0]              }
  { add r11, r11, _16       ; vstc r11[0]             }
  { add src, src, _16       ; vldc r5[0]              }
  { sub r11, r11, _16       ; vstc r11[0]             }

  // white balance in vR, then block to vC
  { ldc _32, 32             ; vldr r11[0]             }
  vladd wb_k[0]
  vlmul wb_g[0]
  vstr r11[0]
  vldc r11[0]
  vclrdr

  // unrolled loop
  ldaw r11, cp[kernels_yuv422]
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  { vlmaccr  r11[0]         ; add r11, r11, _32       }
  ldaw r11, cp[kernels_yuv422_sat]
  { mkmsk r5, _16           ; vlsat r11[0]            }
  vstrpv dst[0], r5  // result

  { sub r2, r2, 1           ;                         }
  { add dst, dst, _16       ; bt r2, .loop_top        }

ldd r4, r5, sp[0]
ldd r6, r7, sp[1]

retsp NSTACKWORDS

.cc_bottom FUNCTION_NAME.func
.set    FUNCTION_NAME.nstackwords, NSTACKWORDS; .globl  FUNCTION_NAME.nstackwords
.set    FUNCTION_NAME.maxcores,1; .global FUNCTION_NAME.maxcores
.set	FUNCTION_NAME.maxtimers,0; .globl FUNCTION_NAME.maxtimers
.set	FUNCTION_NAME.maxchanends,0; .globl	FUNCTION_NAME.maxchanends
.size FUNCTION_NAME, .-FUNCTION_NAME
