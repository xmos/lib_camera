// Copyright 2023-2025 XMOS LIMITED.
// This Software is subject to the terms of the XMOS Public Licence: Version 1.

#include <stdio.h>
#include <stdlib.h> 
#include <stdint.h>

#include <xs1.h>
#include <platform.h>

extern "C" {
  void app();
}

int main(void)
{
  par{
    on tile[1]: app();
  }
  return 0;
}
