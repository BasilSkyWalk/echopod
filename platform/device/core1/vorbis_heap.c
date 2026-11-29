#include "vorbis_heap.h"

#include <stddef.h>
#include <stdint.h>

enum {
    HEAP_ALIGNMENT = 8,
    SPLIT_SLACK = 16,
    MAX_ARENAS = 4
};

typedef struct Block {
    uint32_t size;
    uint32_t used;
} Block;

typedef struct Arena {
    uint8_t *start;
    uint32_t capacity;
    uint32_t top;
} Arena;

static Arena arenas[MAX_ARENAS];
static uint32_t arena_count;
static uint32_t heap_in_use;
static uint32_t heap_peak;

void *malloc(size_t size);
void *calloc(size_t count, size_t size);
void *realloc(void *pointer, size_t size);
void free(void *pointer);

void vorbis_heap_add(void *start, uint32_t capacity)
{
    uintptr_t first = ((uintptr_t)start + HEAP_ALIGNMENT - 1) & ~(uintptr_t)(HEAP_ALIGNMENT - 1);
    uint32_t lost = (uint32_t)(first - (uintptr_t)start);
    if (arena_count < MAX_ARENAS && capacity > lost + sizeof(Block)) {
        uint32_t usable = (capacity - lost) & ~(uint32_t)(HEAP_ALIGNMENT - 1);
        arenas[arena_count++] = (Arena){(uint8_t *)first, usable, 0};
    }
}

void vorbis_heap_reset(void)
{
    for (uint32_t index = 0; index < arena_count; index++) {
        arenas[index].top = 0;
    }
    heap_in_use = 0;
}

uint32_t vorbis_heap_peak(void)
{
    return heap_peak;
}

static void *take(Block *block, uint32_t need)
{
    if (block->size >= need + SPLIT_SLACK) {
        Block *rest = (Block *)((uint8_t *)block + need);
        rest->size = block->size - need;
        rest->used = 0;
        block->size = need;
    }
    block->used = 1;
    heap_in_use += block->size;
    heap_peak = heap_in_use > heap_peak ? heap_in_use : heap_peak;
    return (uint8_t *)block + sizeof(Block);
}

static void *arena_take(Arena *arena, uint32_t need)
{
    uint32_t at = 0;
    while (at < arena->top) {
        Block *block = (Block *)(arena->start + at);
        if (!block->used && block->size >= need) {
            return take(block, need);
        }
        at += block->size;
    }
    if (need > arena->capacity - arena->top) {
        return NULL;
    }
    Block *block = (Block *)(arena->start + arena->top);
    block->size = need;
    arena->top += need;
    return take(block, need);
}

void *malloc(size_t size)
{
    if (size == 0 || size > UINT32_MAX / 2) {
        return NULL;
    }
    uint32_t need = (uint32_t)((size + HEAP_ALIGNMENT - 1) & ~(size_t)(HEAP_ALIGNMENT - 1)) +
                    (uint32_t)sizeof(Block);
    for (uint32_t index = 0; index < arena_count; index++) {
        void *pointer = arena_take(&arenas[index], need);
        if (pointer != NULL) {
            return pointer;
        }
    }
    return NULL;
}

static Arena *arena_of(const uint8_t *pointer)
{
    for (uint32_t index = 0; index < arena_count; index++) {
        if (pointer >= arenas[index].start && pointer < arenas[index].start + arenas[index].top) {
            return &arenas[index];
        }
    }
    return NULL;
}

static void coalesce(Arena *arena)
{
    uint32_t at = 0;
    while (at < arena->top) {
        Block *block = (Block *)(arena->start + at);
        if (!block->used) {
            while (at + block->size < arena->top &&
                   !((Block *)(arena->start + at + block->size))->used) {
                block->size += ((Block *)(arena->start + at + block->size))->size;
            }
            if (at + block->size == arena->top) {
                arena->top = at;
                return;
            }
        }
        at += block->size;
    }
}

void free(void *pointer)
{
    if (pointer == NULL) {
        return;
    }
    Block *block = (Block *)((uint8_t *)pointer - sizeof(Block));
    Arena *arena = arena_of((const uint8_t *)block);
    if (arena == NULL || !block->used) {
        return;
    }
    block->used = 0;
    heap_in_use -= block->size;
    coalesce(arena);
}

void *calloc(size_t count, size_t size)
{
    if (size != 0 && count > SIZE_MAX / size) {
        return NULL;
    }
    uint8_t *block = malloc(count * size);
    for (size_t index = 0; block != NULL && index < count * size; index++) {
        block[index] = 0;
    }
    return block;
}

void *realloc(void *pointer, size_t size)
{
    if (pointer == NULL) {
        return malloc(size);
    }
    Block *block = (Block *)((uint8_t *)pointer - sizeof(Block));
    uint32_t room = block->size - (uint32_t)sizeof(Block);
    if (room >= size) {
        return pointer;
    }
    uint8_t *moved = malloc(size);
    if (moved != NULL) {
        for (uint32_t index = 0; index < room; index++) {
            moved[index] = ((const uint8_t *)pointer)[index];
        }
        free(pointer);
    }
    return moved;
}
