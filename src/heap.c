/* =============================================================================
 * heap.c - kmalloc()/kfree(): the kernel's dynamic memory allocator.
 *
 * The heap is a linked list of blocks. Every block starts with a header:
 *
 *   [header | user data ........][header | user data ...]...
 *
 * kmalloc: "first fit" - walk the list, take the first free block that is
 *          big enough, SPLIT it if much bigger. If none fits, GROW the heap
 *          by asking the PMM for physical frames and mapping them with paging.
 * kfree:   mark the block free and MERGE (coalesce) it with free neighbours,
 *          which fights fragmentation.
 * ========================================================================== */
#include "memory.h"
#include "lib.h"
#include "io.h"

#define MAGIC 0xC0FFEE42u
#define ALIGN(n) (((n) + 15) & ~15u)

typedef struct block {
    uint32_t magic;          /* detects corruption / bad kfree()        */
    uint32_t size;           /* size of the data area in bytes          */
    uint32_t free;
    struct block *next;
} block_t;

#define HDR ALIGN(sizeof(block_t))

static block_t *heap_head = 0;
static uint32_t heap_end = HEAP_START;      /* first unmapped address */
static uint32_t n_allocs = 0, n_frees = 0;

/* Map more pages at the end of the heap. Returns bytes added. */
static uint32_t grow(uint32_t bytes) {
    uint32_t added = 0;
    while (added < bytes) {
        if (heap_end >= HEAP_START + HEAP_MAX) break;
        uint32_t frame = pmm_alloc_frame();
        if (!frame) break;
        map_page(heap_end, frame);
        heap_end += PAGE_SIZE;
        added += PAGE_SIZE;
    }
    return added;
}

void heap_init(void) {
    grow(16 * PAGE_SIZE);                       /* start with 64 KB */
    heap_head = (block_t *)HEAP_START;
    heap_head->magic = MAGIC;
    heap_head->size  = heap_end - HEAP_START - HDR;
    heap_head->free  = 1;
    heap_head->next  = 0;
}

static void split(block_t *b, uint32_t size) {
    if (b->size >= size + HDR + 32) {           /* worth splitting? */
        block_t *nb = (block_t *)((uint8_t *)b + HDR + size);
        nb->magic = MAGIC;
        nb->size  = b->size - size - HDR;
        nb->free  = 1;
        nb->next  = b->next;
        b->next   = nb;
        b->size   = size;
    }
}

void *kmalloc(size_t req) {
    if (req == 0) return 0;
    uint32_t size = ALIGN(req);
    uint32_t f = irq_save();

    for (;;) {
        block_t *last = 0;
        for (block_t *b = heap_head; b; b = b->next) {
            if (b->free && b->size >= size) {
                split(b, size);
                b->free = 0;
                n_allocs++;
                irq_restore(f);
                return (uint8_t *)b + HDR;
            }
            last = b;
        }
        /* Nothing fits: grow the heap and retry. */
        uint32_t need = size + HDR;
        uint32_t old_end = heap_end;
        if (grow(need) == 0) { irq_restore(f); return 0; }  /* out of memory */
        if (last->free) {
            last->size += heap_end - old_end;   /* extend last free block */
        } else {
            block_t *nb = (block_t *)old_end;
            nb->magic = MAGIC;
            nb->size  = heap_end - old_end - HDR;
            nb->free  = 1;
            nb->next  = 0;
            last->next = nb;
        }
    }
}

void kfree(void *ptr) {
    if (!ptr) return;
    block_t *b = (block_t *)((uint8_t *)ptr - HDR);
    if (b->magic != MAGIC || b->free) return;   /* invalid or double free */
    uint32_t f = irq_save();
    b->free = 1;
    n_frees++;
    /* Coalesce: merge every pair of adjacent free blocks. */
    for (block_t *c = heap_head; c && c->next; ) {
        if (c->free && c->next->free &&
            (uint8_t *)c + HDR + c->size == (uint8_t *)c->next) {
            c->size += HDR + c->next->size;
            c->next = c->next->next;
        } else {
            c = c->next;
        }
    }
    irq_restore(f);
}

void heap_get_stats(heap_stats_t *s) {
    uint32_t f = irq_save();
    memset(s, 0, sizeof(*s));
    s->heap_size = heap_end - HEAP_START;
    for (block_t *b = heap_head; b; b = b->next) {
        if (b->free) { s->blocks_free++; s->free_bytes += b->size; }
        else         { s->blocks_used++; s->used_bytes += b->size; }
    }
    s->allocs = n_allocs;
    s->frees  = n_frees;
    irq_restore(f);
}
