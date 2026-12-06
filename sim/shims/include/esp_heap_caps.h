#pragma once
#include <stdlib.h>
#include <stddef.h>
#define MALLOC_CAP_SPIRAM (1 << 10)
#define MALLOC_CAP_INTERNAL (1 << 11)
#define MALLOC_CAP_8BIT (1 << 2)
#define MALLOC_CAP_DMA (1 << 3)
#define MALLOC_CAP_DEFAULT (1 << 12)
typedef struct { size_t total_free_bytes, total_allocated_bytes, largest_free_block, minimum_free_bytes; } multi_heap_info_t;
static inline void* heap_caps_malloc(size_t n, unsigned caps) { (void)caps; return malloc(n); }
static inline void* heap_caps_calloc(size_t c, size_t n, unsigned caps) { (void)caps; return calloc(c, n); }
static inline void heap_caps_free(void* p) { free(p); }
static inline size_t heap_caps_get_free_size(unsigned caps) { (void)caps; return 256 * 1024; }
static inline void heap_caps_get_info(multi_heap_info_t* i, unsigned caps) { (void)caps; i->total_free_bytes = 256 * 1024; i->total_allocated_bytes = 0; i->largest_free_block = 128 * 1024; i->minimum_free_bytes = 0; }
