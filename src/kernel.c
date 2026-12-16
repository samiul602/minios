/* =============================================================================
 * kernel.c - STAGE 5: multitasking and the round-robin scheduler.
 *
 * New in this stage:
 *   task.c     : task table, context switching, preemptive round robin
 *   programs.c : demo programs that run as separate tasks
 *   timer.c    : every tick now calls the scheduler
 *   keyboard.c : a task waiting for a key is BLOCKED (uses no CPU)
 *
 * After boot, kernel_main() starts two tasks - the command loop ("shell")
 * and the "statusbar" - and then itself becomes task 0, the IDLE task.
 * Try: run spinner, run primes, run counter, ps, quantum 1, kill <pid>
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
#include "task.h"
#include "programs.h"
#include "io.h"

extern uint8_t kernel_start[], kernel_end[];   /* from linker.ld */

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
        int c = kbd_getchar();          /* task sleeps here (BLOCKED) */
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

/* ---------------------------------------------------------------- commands */
static void cmd_ps(void) {
    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("PID  NAME        STATE    CPU%%  CPU-TIME  SWITCHES  PROGRESS\n");
    vga_set_color(LIGHT_GREY, BLACK);
    for (int i = 0; i < MAX_TASKS; i++) {
        task_t *t = task_get(i);
        if (t->state == TASK_UNUSED) continue;
        kprintf("%-4d %-11s %-8s %3u%%  %6u.%02us %9u  %u\n",
                t->pid, t->name, task_state_name(t->state), t->cpu_percent,
                t->cpu_ticks / TIMER_HZ, t->cpu_ticks % TIMER_HZ,
                t->switches, t->progress);
    }
    kprintf("context switches: %u   time slice: %u ticks (%u ms)\n",
            sched_switches, sched_quantum, sched_quantum * 1000 / TIMER_HZ);
}

static void cmd_mem(void) {
    heap_stats_t h;
    heap_get_stats(&h);
    uint32_t tot = pmm_total_frames(), used = pmm_used_frames();
    kprintf("RAM  : %u / %u KB used (%u of %u frames)\n", used * 4, tot * 4, used, tot);
    kprintf("heap : %u KB, used %u KB in %u blocks, free %u KB in %u blocks\n",
            h.heap_size / 1024, h.used_bytes / 1024, h.blocks_used,
            h.free_bytes / 1024, h.blocks_free);
}

static void cmd_run(const char *name) {
    if (!*name) {
        for (int i = 0; i < program_count; i++)
            kprintf("  %-9s %s\n", programs[i].name, programs[i].description);
        return;
    }
    const program_t *p = program_find(name);
    if (!p) { kprintf("run: unknown program '%s'\n", name); return; }
    int pid = task_create(p->name, p->entry);
    if (pid < 0) kprintf("run: cannot create task (table full)\n");
    else kprintf("started '%s' as pid %d\n", p->name, pid);
}

static void run_command(char *cmd) {
    char *arg = cmd;                        /* split "command argument" */
    while (*arg && *arg != ' ') arg++;
    if (*arg) *arg++ = 0;

    if (strcmp(cmd, "help") == 0) {
        kprintf("commands: ps, run [program], kill <pid>, quantum <ticks>,\n");
        kprintf("          mem, uptime, sleep <ms>, help\n");
    } else if (strcmp(cmd, "ps") == 0) {
        cmd_ps();
    } else if (strcmp(cmd, "run") == 0) {
        cmd_run(arg);
    } else if (strcmp(cmd, "kill") == 0) {
        int r = task_kill(atoi(arg));
        kprintf(r == 0 ? "killed\n" : r == -2 ? "kill: system task\n" : "kill: no such pid\n");
    } else if (strcmp(cmd, "quantum") == 0) {
        int q = atoi(arg);
        if (q >= 1 && q <= 100) sched_quantum = q;
        kprintf("time slice: %u ticks (%u ms)\n", sched_quantum, sched_quantum * 10);
    } else if (strcmp(cmd, "mem") == 0) {
        cmd_mem();
    } else if (strcmp(cmd, "uptime") == 0) {
        kprintf("%u ticks\n", timer_ticks());
    } else if (strcmp(cmd, "sleep") == 0) {
        task_sleep(atoi(arg));          /* this task SLEEPS, others keep running */
    } else if (*cmd) {
        kprintf("unknown command '%s' - type 'help'\n", cmd);
    }
}

/* Task 1: the command loop. */
static void shell_main(void) {
    char line[78];
    kprintf("\nType 'help'. Try: run spinner, run primes, run counter, ps\n\n");
    for (;;) {
        vga_set_color(LIGHT_GREEN, BLACK); vga_puts("minios> ");
        vga_set_color(LIGHT_GREY, BLACK);
        read_line(line, sizeof line);
        run_command(line);
    }
}

/* Task 2: redraws the status bar 10 times per second, at the same time
 * as the shell runs - visible proof that multitasking works.            */
static void statusbar_main(void) {
    char buf[81];
    static const char spin[4] = { '|', '/', '-', '\\' };
    for (uint32_t n = 0;; n++) {
        int ntasks = 0;
        for (int i = 0; i < MAX_TASKS; i++)
            if (task_get(i)->state != TASK_UNUSED) ntasks++;
        uint32_t s = timer_ticks() / TIMER_HZ;
        snprintf(buf, sizeof buf,
                 " %c MiniOS | up %02u:%02u:%02u | tasks %d | cpu %3u%% | switches %u",
                 spin[n % 4], s / 3600, (s / 60) % 60, s % 60, ntasks,
                 100 - task_get(0)->cpu_percent, sched_switches);
        vga_fill_row(0, ' ', ATTR(WHITE, BLUE));
        vga_write_at(0, 0, buf, ATTR(WHITE, BLUE));
        task_current()->progress = n;
        task_sleep(100);
    }
}

void kernel_main(uint32_t magic, multiboot_info_t *mbi) {
    vga_init();
    vga_write_at(0, 0, " MiniOS booting...", ATTR(WHITE, BLUE));
    vga_set_color(LIGHT_CYAN, BLACK);
    kprintf("MiniOS v0.5 - stage 5: multitasking\n\n");
    vga_set_color(LIGHT_GREY, BLACK);

    if (magic != MULTIBOOT_MAGIC) panic("Not loaded by a Multiboot bootloader");
    kprintf("Kernel loaded at 0x%x - 0x%x (%u KB)\n", (uint32_t)kernel_start,
            (uint32_t)kernel_end, (uint32_t)(kernel_end - kernel_start) / 1024);

    gdt_init();      ok("GDT: flat code/data segments loaded");
    idt_init();      ok("IDT: 32 exceptions + 16 IRQs, PIC remapped");

    uint32_t mem_kb = (mbi->flags & 1) ? mbi->mem_upper : 32 * 1024;
    pmm_init(mem_kb);
    kprintf("[INFO] RAM detected: %u MB\n", (mem_kb + 1024) / 1024);
    ok("PMM: bitmap frame allocator ready");
    paging_init();   ok("Paging enabled (CR0.PG=1), 0-4MB identity mapped");
    heap_init();     ok("Heap: kmalloc/kfree at 0x10000000");
    tasking_init();  ok("Scheduler: round robin, preemptive");
    timer_init();    ok("PIT timer: 100 Hz");
    keyboard_init(); ok("PS/2 keyboard driver (IRQ1)");

    int shell = task_create("shell", shell_main);
    int bar   = task_create("statusbar", statusbar_main);
    task_set_system(shell);           /* these two cannot be killed */
    task_set_system(bar);

    __asm__ volatile ("sti");  /* interrupts ON: the timer starts scheduling */

    /* We are now task 0, the idle task. It only runs when no other task is
     * ready; "hlt" sleeps the CPU until the next interrupt.               */
    for (;;) hlt();
}
