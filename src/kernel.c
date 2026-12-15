/* =============================================================================
 * kernel.c - STAGE 4: memory management.
 *
 * New in this stage:
 *   pmm.c    : physical memory manager (bitmap of 4 KB frames)
 *   paging.c : virtual memory - page directory / page tables, CR3, CR0.PG
 *   heap.c   : kmalloc() / kfree() on top of paging
 *
 * Try: mem, alloc 100, alloc 300, free, mem, heaptest, pagefault
 * ========================================================================== */
#include <stdint.h>
#include "vga.h"
#include "lib.h"
#include "gdt.h"
#include "idt.h"
#include "timer.h"
#include "keyboard.h"
#include "memory.h"
#include "multiboot.h"

extern uint8_t kernel_start[], kernel_end[];   /* from linker.ld */

/* Blocks allocated with the "alloc" command, so "free" can release them */
#define MAX_ALLOCS 32
static void *allocs[MAX_ALLOCS];
static int   alloc_count = 0;

static void ok(const char *what) {
    vga_set_color(WHITE, BLACK);       vga_puts("[ ");
    vga_set_color(LIGHT_GREEN, BLACK); vga_puts("OK");
    vga_set_color(WHITE, BLACK);       vga_puts(" ] ");
    vga_set_color(LIGHT_GREY, BLACK);
    vga_puts(what); vga_putc('\n');
}

static void read_line(char *line, int max) {
    int len = 0;
    for (;;) {
        int c = kbd_getchar();
        if (c == '\n') { vga_putc('\n'); break; }
        if (c == '\b') {
            if (len > 0) { len--; vga_backspace(); }
        } else if (c >= 32 && c < 127 && len < max - 1) {
            line[len++] = (char)c;
            vga_putc((char)c);
        }
    }
    line[len] = 0;
}

static void cmd_mem(void) {
    heap_stats_t h;
    heap_get_stats(&h);
    uint32_t tot = pmm_total_frames(), used = pmm_used_frames();
    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("Physical memory (4 KB frames, bitmap allocator)\n");
    vga_set_color(LIGHT_GREY, BLACK);
    kprintf("  total %u frames (%u KB)  used %u (%u KB)  free %u (%u KB)\n",
            tot, tot * 4, used, used * 4, tot - used, (tot - used) * 4);
    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("Paging\n");
    vga_set_color(LIGHT_GREY, BLACK);
    kprintf("  mapped pages: %u   kernel: 0-4 MB identity   heap: 0x%x\n",
            paging_mapped_pages(), HEAP_START);
    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("Kernel heap (kmalloc / kfree, first-fit)\n");
    vga_set_color(LIGHT_GREY, BLACK);
    kprintf("  size %u KB  used %u KB in %u blocks  free %u KB in %u blocks\n",
            h.heap_size / 1024, h.used_bytes / 1024, h.blocks_used,
            h.free_bytes / 1024, h.blocks_free);
    kprintf("  lifetime: %u allocations, %u frees\n", h.allocs, h.frees);
}

/* Allocate N KB with kmalloc and fill it, so the pages are really used. */
static void cmd_alloc(int kb) {
    if (kb <= 0 || alloc_count >= MAX_ALLOCS) { kprintf("usage: alloc <KB>\n"); return; }
    void *p = kmalloc(kb * 1024);
    if (!p) { kprintf("kmalloc failed: out of memory\n"); return; }
    memset(p, 0xAB, kb * 1024);
    allocs[alloc_count++] = p;
    kprintf("kmalloc(%d KB) = 0x%x  (block #%d)\n", kb, (uint32_t)p, alloc_count);
}

static void cmd_free(void) {
    if (alloc_count == 0) { kprintf("nothing to free\n"); return; }
    void *p = allocs[--alloc_count];
    kfree(p);
    kprintf("kfree(0x%x)\n", (uint32_t)p);
}

/* Allocate and free in a pattern that shows splitting and coalescing. */
static void cmd_heaptest(void) {
    void *a = kmalloc(1000), *b = kmalloc(2000), *c = kmalloc(3000);
    kprintf("a=0x%x b=0x%x c=0x%x\n", (uint32_t)a, (uint32_t)b, (uint32_t)c);
    kfree(b);
    void *d = kmalloc(500);
    kprintf("free(b); d=kmalloc(500) = 0x%x  (reuses b's hole: first fit)\n", (uint32_t)d);
    kfree(a); kfree(c); kfree(d);
    heap_stats_t h; heap_get_stats(&h);
    kprintf("freed all -> %u free block(s): neighbours were merged\n", h.blocks_free);
}

static void run_command(const char *cmd) {
    if (strcmp(cmd, "help") == 0) {
        kprintf("commands: help, uptime, wait, div0,\n");
        kprintf("          mem, alloc <KB>, free, heaptest, pagefault\n");
    } else if (strcmp(cmd, "mem") == 0) {
        cmd_mem();
    } else if (strncmp(cmd, "alloc ", 6) == 0) {
        cmd_alloc(atoi(cmd + 6));
    } else if (strcmp(cmd, "free") == 0) {
        cmd_free();
    } else if (strcmp(cmd, "heaptest") == 0) {
        cmd_heaptest();
    } else if (strcmp(cmd, "pagefault") == 0) {
        kprintf("writing to 0xDEADB000 (not mapped)...\n");
        *(volatile uint32_t *)0xDEADB000 = 42;   /* CPU raises exception 14 */
    } else if (strcmp(cmd, "uptime") == 0) {
        uint32_t t = timer_ticks();
        kprintf("%u ticks = %u.%02u seconds since boot\n", t, t / TIMER_HZ, t % TIMER_HZ);
    } else if (strcmp(cmd, "wait") == 0) {
        kprintf("sleeping 3 seconds with hlt (watch the status bar)...\n");
        timer_wait(3000);
        kprintf("done\n");
    } else if (strcmp(cmd, "div0") == 0) {
        volatile int zero = 0;
        kprintf("dividing by zero...\n");
        kprintf("%d\n", 10 / zero);          /* CPU raises exception 0 */
    } else if (*cmd) {
        kprintf("unknown command '%s' - type 'help'\n", cmd);
    }
}

void kernel_main(uint32_t magic, multiboot_info_t *mbi) {
    vga_init();
    vga_write_at(0, 0, " MiniOS booting...", ATTR(WHITE, BLUE));
    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("MiniOS v0.4 - stage 4: memory management\n\n");
    vga_set_color(LIGHT_GREY, BLACK);

    if (magic != MULTIBOOT_MAGIC) panic("Not loaded by a Multiboot bootloader");
    kprintf("Kernel loaded at 0x%x - 0x%x (%u KB)\n", (uint32_t)kernel_start,
            (uint32_t)kernel_end, (uint32_t)(kernel_end - kernel_start) / 1024);

    gdt_init();      ok("GDT: flat code/data segments loaded");
    idt_init();      ok("IDT: 32 exceptions + 16 IRQs, PIC remapped");

    /* GRUB tells us how much RAM there is (flags bit 0 = mem fields valid) */
    uint32_t mem_kb = (mbi->flags & 1) ? mbi->mem_upper : 32 * 1024;
    pmm_init(mem_kb);
    kprintf("[INFO] RAM detected: %u MB\n", (mem_kb + 1024) / 1024);
    ok("PMM: bitmap frame allocator ready");
    paging_init();   ok("Paging enabled (CR0.PG=1), 0-4MB identity mapped");
    heap_init();     ok("Heap: kmalloc/kfree at 0x10000000");

    timer_init();    ok("PIT timer: 100 Hz");
    keyboard_init(); ok("PS/2 keyboard driver (IRQ1)");

    __asm__ volatile ("sti");    /* enable interrupts: timer starts ticking */
    ok("Interrupts enabled (sti)");

    kprintf("\nType 'help'. Try: mem, alloc 500, mem, free, heaptest, pagefault\n\n");
    char line[78];
    for (;;) {
        vga_set_color(LIGHT_GREEN, BLACK); vga_puts("minios> ");
        vga_set_color(LIGHT_GREY, BLACK);
        read_line(line, sizeof line);
        run_command(line);
    }
}
