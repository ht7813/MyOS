// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "stdlib.h"
unsigned long cpu_freq_init(void);
unsigned long get_cpu_freq(void);
uint64_t rdtsc(void);
