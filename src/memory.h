/* memory.h - physical memory manager, paging and the kernel heap. */
#ifndef MEMORY_H
#define MEMORY_H
#include <stdint.h>
#include <stddef.h>

#define PAGE_SIZE 4096

/* ---- Physical Memory Manager (pmm.c) ---- */
void     pmm_init(uint32_t mem_kb);
uint32_t pmm_alloc_frame(void);          /* returns physical address, 0 = none */
void     pmm_free_frame(uint32_t addr);
uint32_t pmm_total_frames(void);
uint32_t pmm_used_frames(void);

/* ---- Paging (paging.c) ---- */
void paging_init(void);
int  map_page(uint32_t virt, uint32_t phys);   /* 0 = ok */
uint32_t paging_mapped_pages(void);

/* ---- Heap (heap.c) ---- */
#define HEAP_START 0x10000000             /* heap lives at virtual 256 MB */
#define HEAP_MAX   (16 * 1024 * 1024)     /* can grow up to 16 MB        */
void   heap_init(void);
void  *kmalloc(size_t size);
void   kfree(void *ptr);

typedef struct {
    uint32_t heap_size;     /* bytes of virtual memory mapped for the heap */
    uint32_t used_bytes;    /* bytes handed out to callers                 */
    uint32_t free_bytes;
    uint32_t blocks_used, blocks_free;
    uint32_t allocs, frees; /* lifetime counters                           */
} heap_stats_t;
void heap_get_stats(heap_stats_t *s);

#endif
