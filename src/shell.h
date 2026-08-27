// SPDX-License-Identifier: GPL-2.0-only
#pragma once
#include "kernel.h"
#include "text_terminal.h"

typedef struct
{
    KernelBootInfo* boot_info;
    TextTerminal* term;
    KernelConfig* config;
} ShellContext;

void shell_main(ShellContext* _ctx);