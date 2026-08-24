// SPDX-License-Identifier: GPL-2.0-only
#include "alloc.h"
#include "kernel.h"

#define HEAP_START  0x200000  // 2MB 开始
#define HEAP_SIZE   (4 * 1024 * 1024)  // 4MB 堆

static uint8_t heap[HEAP_SIZE];
static size_t heap_used = 0;

// 简单的内存分配器
void* kmalloc(size_t size) {
    // 对齐到 8 字节
    size = (size + 7) & ~7;
    
    if (heap_used + size > HEAP_SIZE) {
        return NULL;
    }
    
    void *ptr = &heap[heap_used];
    heap_used += size;
    return ptr;
}