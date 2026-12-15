/* =============================================================================
 * paging.c - Virtual memory with x86 two-level paging.
 *
 * A 32-bit virtual address is split into:
 *    [ 10 bits: page directory index | 10 bits: page table index | 12 bits offset ]
 * The CPU walks Page Directory -> Page Table -> physical frame for every
 * memory access (the MMU does this in hardware). CR3 holds the address of the
 * page directory; setting bit 31 of CR0 turns paging on.
 *
 * Our layout:
 *   0 MB  ..  4 MB    identity mapped (virtual == physical): kernel, VGA
 *   256 MB .. 272 MB  kernel heap. Pages here are mapped ON DEMAND to free
 *                     physical frames from the PMM when the heap grows.
 * Everything else is unmapped: touching it causes a PAGE FAULT (int 14).
 * ========================================================================== */
#include "memory.h"
#include "lib.h"

#define PRESENT  0x1
#define WRITABLE 0x2

#define HEAP_TABLES (HEAP_MAX / (4 * 1024 * 1024))   /* 4 tables x 4 MB */

static uint32_t page_directory[1024]              __attribute__((aligned(4096)));
static uint32_t first_table[1024]                 __attribute__((aligned(4096)));
static uint32_t heap_tables[HEAP_TABLES][1024]    __attribute__((aligned(4096)));
static uint32_t mapped_pages = 0;

void paging_init(void) {
    memset(page_directory, 0, sizeof(page_directory));
    memset(heap_tables, 0, sizeof(heap_tables));

    /* Identity map the first 4 MB */
    for (int i = 0; i < 1024; i++)
        first_table[i] = (i * PAGE_SIZE) | PRESENT | WRITABLE;
    page_directory[0] = (uint32_t)first_table | PRESENT | WRITABLE;
    mapped_pages = 1024;

    /* Install (empty) page tables for the heap region */
    for (int t = 0; t < HEAP_TABLES; t++)
        page_directory[(HEAP_START >> 22) + t] =
            (uint32_t)heap_tables[t] | PRESENT | WRITABLE;

    /* Load CR3 and switch paging on (CR0.PG = bit 31) */
    __asm__ volatile ("mov %0, %%cr3" : : "r"(page_directory));
    uint32_t cr0;
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr0));
    cr0 |= 0x80000000;
    __asm__ volatile ("mov %0, %%cr0" : : "r"(cr0));
}

/* Map one 4 KB virtual page (inside the heap region) to a physical frame. */
int map_page(uint32_t virt, uint32_t phys) {
    if (virt < HEAP_START || virt >= HEAP_START + HEAP_MAX) return -1;
    uint32_t idx = (virt - HEAP_START) / PAGE_SIZE;
    heap_tables[idx / 1024][idx % 1024] = (phys & ~0xFFF) | PRESENT | WRITABLE;
    __asm__ volatile ("invlpg (%0)" : : "r"(virt) : "memory");  /* flush TLB */
    mapped_pages++;
    return 0;
}

uint32_t paging_mapped_pages(void) { return mapped_pages; }
