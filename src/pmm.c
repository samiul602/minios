/* =============================================================================
 * pmm.c - Physical Memory Manager.
 *
 * RAM is divided into 4 KB "frames". We keep one BIT per frame in a bitmap:
 * 1 = used, 0 = free. pmm_alloc_frame() searches for a 0 bit, sets it and
 * returns the frame's physical address.
 *
 * The first 4 MB (BIOS area, VGA memory, our kernel code) are always marked
 * as used, so nobody can allocate them.
 * ========================================================================== */
#include "memory.h"
#include "lib.h"
#include "io.h"

#define MAX_MEMORY  (128u * 1024 * 1024)           /* we manage up to 128 MB */
#define MAX_FRAMES  (MAX_MEMORY / PAGE_SIZE)

static uint32_t bitmap[MAX_FRAMES / 32];
static uint32_t total_frames = 0, used_frames = 0;

static inline void set_bit(uint32_t f)   { bitmap[f / 32] |=  (1u << (f % 32)); }
static inline void clear_bit(uint32_t f) { bitmap[f / 32] &= ~(1u << (f % 32)); }
static inline int  test_bit(uint32_t f)  { return bitmap[f / 32] & (1u << (f % 32)); }

void pmm_init(uint32_t mem_kb) {
    uint32_t mem_bytes = (mem_kb + 1024) * 1024;   /* mem_upper starts at 1MB */
    if (mem_bytes > MAX_MEMORY) mem_bytes = MAX_MEMORY;
    total_frames = mem_bytes / PAGE_SIZE;

    memset(bitmap, 0xFF, sizeof(bitmap));          /* everything used...   */
    used_frames = total_frames;
    for (uint32_t f = (4 * 1024 * 1024) / PAGE_SIZE; f < total_frames; f++) {
        clear_bit(f);                              /* ...except above 4 MB */
        used_frames--;
    }
}

uint32_t pmm_alloc_frame(void) {
    uint32_t fl = irq_save();
    for (uint32_t i = 0; i < total_frames / 32; i++) {
        if (bitmap[i] == 0xFFFFFFFF) continue;     /* skip full words fast */
        for (int b = 0; b < 32; b++) {
            uint32_t f = i * 32 + b;
            if (!test_bit(f)) {
                set_bit(f);
                used_frames++;
                irq_restore(fl);
                return f * PAGE_SIZE;
            }
        }
    }
    irq_restore(fl);
    return 0;                                      /* out of memory */
}

void pmm_free_frame(uint32_t addr) {
    uint32_t f = addr / PAGE_SIZE;
    uint32_t fl = irq_save();
    if (f < total_frames && test_bit(f)) { clear_bit(f); used_frames--; }
    irq_restore(fl);
}

uint32_t pmm_total_frames(void) { return total_frames; }
uint32_t pmm_used_frames(void)  { return used_frames; }
