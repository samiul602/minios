/* =============================================================================
 * shell.c - The command line interface. Runs as a normal task (pid 1).
 *
 * It reads a line from the keyboard (blocking -> uses no CPU while you think),
 * splits it into a command and an argument, and runs the matching function.
 * ========================================================================== */
#include "shell.h"
#include "vga.h"
#include "lib.h"
#include "keyboard.h"
#include "task.h"
#include "timer.h"
#include "memory.h"
#include "programs.h"
#include "io.h"

#define LINE_MAX 78
#define HISTORY  8

static char history[HISTORY][LINE_MAX];
static int  hist_count = 0;

/* ---------------------------------------------------------------- helpers */
static void print_color(uint8_t fg, const char *s) {
    vga_set_color(fg, BLACK);
    vga_puts(s);
    vga_set_color(LIGHT_GREY, BLACK);
}

static void format_uptime(char *buf, int n) {
    uint32_t s = timer_ticks() / TIMER_HZ;
    snprintf(buf, n, "%02u:%02u:%02u", s / 3600, (s / 60) % 60, s % 60);
}

/* Read one line with backspace and up/down history support. */
static void read_line(char *line) {
    int len = 0, hpos = hist_count;
    line[0] = 0;
    for (;;) {
        int c = kbd_getchar();
        if (c == '\n') { vga_putc('\n'); break; }
        if (c == '\b') {
            if (len > 0) { len--; line[len] = 0; vga_backspace(); }
        } else if (c == KEY_UP || c == KEY_DOWN) {
            if (c == KEY_UP && hpos > 0) hpos--;
            else if (c == KEY_DOWN && hpos < hist_count) hpos++;
            else continue;
            while (len > 0) { len--; vga_backspace(); }        /* erase */
            if (hpos < hist_count) strcpy(line, history[hpos % HISTORY]);
            else line[0] = 0;
            len = strlen(line);
            vga_puts(line);
        } else if (c >= 32 && c < 127 && len < LINE_MAX - 1) {
            line[len++] = (char)c; line[len] = 0;
            vga_putc((char)c);
        }
    }
    if (len > 0) strcpy(history[hist_count++ % HISTORY], line);
}

/* ---------------------------------------------------------------- commands */
static void cmd_help(const char *arg) {
    (void)arg;
    print_color(YELLOW, "MiniOS commands:\n");
    kprintf("  help              show this help\n");
    kprintf("  clear             clear the screen\n");
    kprintf("  ps                list processes (tasks)\n");
    kprintf("  mem               physical memory, paging and heap info\n");
    kprintf("  run <program>     start a program as a new task (run = list)\n");
    kprintf("  kill <pid>        terminate a task\n");
    print_color(LIGHT_GREEN, "  dashboard         LIVE OS dashboard (also: top)\n");
    kprintf("  quantum <ticks>   set scheduler time slice (1 tick = 10 ms)\n");
    kprintf("  sleep <ms>        make the shell sleep\n");
    kprintf("  uptime            time since boot\n");
    kprintf("  echo <text>       print text\n");
    kprintf("  about             about this OS\n");
    kprintf("  reboot / halt     restart or power off\n");
}

static void cmd_ps(const char *arg) {
    (void)arg;
    print_color(LIGHT_CYAN, "PID  NAME        STATE    CPU%  CPU-TIME  SWITCHES  PROGRESS\n");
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

static void cmd_mem(const char *arg) {
    (void)arg;
    heap_stats_t h;
    heap_get_stats(&h);
    uint32_t tot = pmm_total_frames(), used = pmm_used_frames();
    print_color(LIGHT_CYAN, "Physical memory (4 KB frames, bitmap allocator)\n");
    kprintf("  total %u frames (%u KB)   used %u (%u KB)   free %u (%u KB)\n",
            tot, tot * 4, used, used * 4, tot - used, (tot - used) * 4);
    print_color(LIGHT_CYAN, "Paging\n");
    kprintf("  mapped pages: %u   kernel: 0-4 MB identity   heap: 0x%x\n",
            paging_mapped_pages(), HEAP_START);
    print_color(LIGHT_CYAN, "Kernel heap (kmalloc / kfree, first-fit)\n");
    kprintf("  size %u KB   used %u KB in %u blocks   free %u KB in %u blocks\n",
            h.heap_size / 1024, h.used_bytes / 1024, h.blocks_used,
            h.free_bytes / 1024, h.blocks_free);
    kprintf("  lifetime: %u allocations, %u frees\n", h.allocs, h.frees);
}

static void cmd_run(const char *arg) {
    if (!*arg) {
        print_color(YELLOW, "Available programs:\n");
        for (int i = 0; i < program_count; i++)
            kprintf("  %-9s %s\n", programs[i].name, programs[i].description);
        return;
    }
    const program_t *p = program_find(arg);
    if (!p) { kprintf("run: unknown program '%s' (type 'run' for list)\n", arg); return; }
    int pid = task_create(p->name, p->entry);
    if (pid < 0) print_color(LIGHT_RED, "run: cannot create task (table full)\n");
    else kprintf("started '%s' as pid %d\n", p->name, pid);
}

static void cmd_kill(const char *arg) {
    int pid = atoi(arg);
    int r = task_kill(pid);
    if (r == 0)       kprintf("killed pid %d\n", pid);
    else if (r == -2) print_color(LIGHT_RED, "kill: that is a system task\n");
    else              kprintf("kill: no such pid %d\n", pid);
}

static void cmd_quantum(const char *arg) {
    int q = atoi(arg);
    if (q < 1 || q > 100) { kprintf("quantum is %u ticks. usage: quantum 1..100\n", sched_quantum); return; }
    sched_quantum = q;
    kprintf("time slice set to %d ticks (%d ms)\n", q, q * 1000 / TIMER_HZ);
}

static void cmd_uptime(const char *arg) {
    (void)arg;
    char b[16]; format_uptime(b, sizeof b);
    kprintf("up %s  (%u ticks at %d Hz)\n", b, timer_ticks(), TIMER_HZ);
}

static void cmd_about(const char *arg) {
    (void)arg;
    print_color(LIGHT_GREEN, "MiniOS");
    kprintf(" - a small 32-bit x86 kernel written from scratch in C/asm.\n");
    kprintf("Features: GDT/IDT, PIC+PIT interrupts, PS/2 keyboard, paging,\n");
    kprintf("bitmap frame allocator, kmalloc heap, preemptive round-robin\n");
    kprintf("multitasking, fault isolation and a live system dashboard.\n");
}

static void cmd_reboot(const char *arg) {
    (void)arg;
    outb(0x64, 0xFE);                 /* keyboard controller: pulse reset line */
}

static void cmd_halt(const char *arg) {
    (void)arg;
    kprintf("System halted. You can close QEMU now.\n");
    outw(0x604, 0x2000);              /* QEMU: ACPI power off */
    __asm__ volatile ("cli");
    for (;;) hlt();
}

static void cmd_clear(const char *a) { (void)a; vga_clear(); }
static void cmd_echo(const char *a)  { kprintf("%s\n", a); }
static void cmd_sleep(const char *a) { task_sleep(atoi(a)); }
static void cmd_dash(const char *a)  { (void)a; dashboard_run(); }

typedef struct { const char *name; void (*fn)(const char *); } command_t;
static const command_t commands[] = {
    {"help", cmd_help}, {"clear", cmd_clear}, {"ps", cmd_ps}, {"mem", cmd_mem},
    {"run", cmd_run}, {"kill", cmd_kill}, {"dashboard", cmd_dash},
    {"top", cmd_dash}, {"quantum", cmd_quantum}, {"uptime", cmd_uptime},
    {"echo", cmd_echo}, {"about", cmd_about}, {"sleep", cmd_sleep},
    {"reboot", cmd_reboot}, {"halt", cmd_halt},
};

static void execute(char *line) {
    while (*line == ' ') line++;
    if (!*line) return;
    char *arg = line;                       /* split "cmd arg" */
    while (*arg && *arg != ' ') arg++;
    if (*arg) { *arg++ = 0; while (*arg == ' ') arg++; }
    for (unsigned i = 0; i < sizeof(commands) / sizeof(commands[0]); i++)
        if (strcmp(line, commands[i].name) == 0) { commands[i].fn(arg); return; }
    kprintf("unknown command '%s' - type 'help'\n", line);
}

void shell_main(void) {
    char line[LINE_MAX];
    print_color(LIGHT_GREEN, "\nWelcome to MiniOS!");
    kprintf(" Type 'help' for commands, 'dashboard' for the live view.\n\n");
    for (;;) {
        print_color(LIGHT_GREEN, "minios");
        print_color(WHITE, "> ");
        read_line(line);
        execute(line);
    }
}

/* ---------------------------------------------------------- status bar task
 * A separate task that redraws row 0 ten times per second. It runs at the
 * same time as the shell - visible proof that multitasking works.        */
void statusbar_main(void) {
    char buf[81], up[16];
    static const char spin[4] = { '|', '/', '-', '\\' };
    for (uint32_t n = 0;; n++) {
        heap_stats_t h; heap_get_stats(&h);
        int ntasks = 0;
        for (int i = 0; i < MAX_TASKS; i++)
            if (task_get(i)->state != TASK_UNUSED) ntasks++;
        format_uptime(up, sizeof up);
        snprintf(buf, sizeof buf,
                 " %c MiniOS | up %s | tasks %d | cpu %3u%% | heap %u KB | ram %u/%u KB",
                 spin[n % 4], up, ntasks, 100 - task_get(0)->cpu_percent,
                 h.used_bytes / 1024, pmm_used_frames() * 4,
                 pmm_total_frames() * 4);
        vga_fill_row(0, ' ', ATTR(WHITE, BLUE));
        vga_write_at(0, 0, buf, ATTR(WHITE, BLUE));
        task_current()->progress = n;
        task_sleep(100);
    }
}
