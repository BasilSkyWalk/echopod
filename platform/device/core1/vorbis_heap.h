#pragma once

#include <stdint.h>

void vorbis_heap_add(void *start, uint32_t capacity);
void vorbis_heap_reset(void);
uint32_t vorbis_heap_peak(void);
