/* =============================================================================
 * kernel.c - kernel_main(): initialises every subsystem in the right order,
 * starts the first tasks and then becomes the IDLE task.
 * ========================================================================== */
#include "multiboot.h"
#include "vga.h"
#include "lib.h"
#include "gdt.h"
#include "idt.h"
#include "timer.h"
#include "keyboard.h"
#include "memory.h"
#include "task.h"
#include "shell.h"
#include "io.h"

extern uint8_t kernel_start[], kernel_end[];   /* from linker.ld */

static void ok(const char *what) {
    vga_set_color(WHITE, BLACK);   vga_puts("[ ");
    vga_set_color(LIGHT_GREEN, BLACK); vga_puts("OK");
    vga_set_color(WHITE, BLACK);   vga_puts(" ] ");
    vga_set_color(LIGHT_GREY, BLACK);
    vga_puts(what); vga_putc('\n');
}

void kernel_main(uint32_t magic, multiboot_info_t *mbi) {
    vga_init();
    vga_write_at(0, 0, " MiniOS booting...", ATTR(WHITE, BLUE));
    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("MiniOS v1.0 - 32-bit x86 hobby kernel\n\n");
    vga_set_color(LIGHT_GREY, BLACK);

    if (magic != MULTIBOOT_MAGIC) panic("Not loaded by a Multiboot bootloader");
    kprintf("Kernel loaded at 0x%x - 0x%x (%u KB)\n", (uint32_t)kernel_start,
            (uint32_t)kernel_end, (uint32_t)(kernel_end - kernel_start) / 1024);

    gdt_init();                ok("GDT: flat code/data segments loaded");
    idt_init();                ok("IDT: 32 exceptions + 16 IRQs, PIC remapped");

    uint32_t mem_kb = (mbi->flags & 1) ? mbi->mem_upper : 32 * 1024;
    pmm_init(mem_kb);
    kprintf("[INFO] RAM detected: %u MB\n", (mem_kb + 1024) / 1024);
    ok("PMM: bitmap frame allocator ready");
    paging_init();             ok("Paging enabled (CR0.PG=1), 0-4MB identity mapped");
    heap_init();               ok("Heap: kmalloc/kfree at 0x10000000");
    tasking_init();            ok("Scheduler: round robin, preemptive");
    timer_init();              ok("PIT timer: 100 Hz");
    keyboard_init();           ok("PS/2 keyboard driver");

    int shell = task_create("shell", shell_main);
    int bar   = task_create("statusbar", statusbar_main);
    task_set_system(shell);
    task_set_system(bar);

    __asm__ volatile ("sti");  /* interrupts ON: the timer starts scheduling */

    /* We are now task 0, the idle task. "hlt" sleeps the CPU until the
     * next interrupt, so an idle system uses (almost) no host CPU.       */
    for (;;) hlt();
}
