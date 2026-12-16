/* =============================================================================
 * dashboard.c - LIVE OS DASHBOARD (the unique feature of MiniOS).
 *
 * A full-screen view, redrawn 5 times per second, that shows the inside of
 * the OS while it runs:
 *   - every task with its state, CPU% (with a bar) and context switches
 *   - a 60-second CPU load graph computed by the scheduler
 *   - physical frame usage (PMM) and kernel heap usage (kmalloc)
 * You can start / kill programs and change the scheduler time slice from
 * inside the dashboard and immediately SEE the effect.
 * ========================================================================== */
#include "shell.h"
#include "vga.h"
#include "lib.h"
#include "keyboard.h"
#include "task.h"
#include "timer.h"
#include "memory.h"
#include "programs.h"

#define FULL  ((char)0xDB)     /* CP437 full block   */
#define HALF  ((char)0xDC)     /* CP437 lower half   */
#define SHADE ((char)0xB0)     /* CP437 light shade  */

static const uint8_t BG     = BLACK;
static uint8_t txt(uint8_t fg) { return ATTR(fg, BG); }

static void text(int x, int y, uint8_t fg, const char *fmt, ...) {
    char buf[81];
    va_list ap; va_start(ap, fmt);
    vsnprintf(buf, sizeof buf, fmt, ap);
    va_end(ap);
    vga_write_at(x, y, buf, txt(fg));
}

/* Draw a horizontal bar of `width` cells filled `percent` %. */
static void bar(int x, int y, int width, uint32_t percent, uint8_t fg) {
    int filled = percent * width / 100;
    for (int i = 0; i < width; i++)
        vga_put_at(x + i, y, i < filled ? FULL : SHADE,
                   i < filled ? txt(fg) : txt(DARK_GREY));
}

static uint8_t state_color(task_state_t s) {
    switch (s) {
    case TASK_RUNNING:  return LIGHT_GREEN;
    case TASK_READY:    return YELLOW;
    case TASK_SLEEPING: return LIGHT_BLUE;
    case TASK_BLOCKED:  return LIGHT_MAGENTA;
    default:            return DARK_GREY;
    }
}

static void draw(void) {
    for (int y = 1; y < VGA_HEIGHT; y++) vga_fill_row(y, ' ', txt(LIGHT_GREY));

    uint32_t s = timer_ticks() / TIMER_HZ;
    vga_fill_row(1, ' ', ATTR(BLACK, CYAN));
    char head[81];
    snprintf(head, sizeof head,
             " LIVE OS DASHBOARD   up %02u:%02u:%02u   ticks %u   ctx-switches %u   slice %ums",
             s / 3600, (s / 60) % 60, s % 60, timer_ticks(), sched_switches,
             sched_quantum * 1000 / TIMER_HZ);
    vga_write_at(0, 1, head, ATTR(BLACK, CYAN));

    /* ---- process table ---- */
    text(1, 3, WHITE, "PID NAME        STATE    CPU%%  CPU USAGE             SWITCHES  PROGRESS");
    int row = 4;
    for (int i = 0; i < MAX_TASKS && row < 13; i++) {
        task_t *t = task_get(i);
        if (t->state == TASK_UNUSED) continue;
        text(1, row, LIGHT_GREY, "%-3d %-11s", t->pid, t->name);
        text(17, row, state_color(t->state), "%-8s", task_state_name(t->state));
        text(26, row, WHITE, "%3u%%", t->cpu_percent);
        bar(32, row, 20, t->cpu_percent, t->pid == 0 ? DARK_GREY : LIGHT_GREEN);
        text(54, row, LIGHT_GREY, "%8u  %u", t->switches, t->progress);
        row++;
    }

    /* ---- CPU load history graph (4 rows high, 60 seconds wide) ---- */
    text(1, 14, WHITE, "CPU LOAD - last 60 seconds (computed by the scheduler)");
    uint32_t pos = sched_history_pos;
    for (int col = 0; col < 60; col++) {
        int idx = (int)pos - 60 + col;
        uint32_t v = idx >= 0 ? sched_cpu_history[idx % 60] : 0;
        int units = v * 8 / 100;               /* 0..8 half-rows */
        for (int r = 0; r < 4; r++) {          /* r=0 is bottom row */
            int y = 18 - r;
            int u = units - r * 2;
            char c = u >= 2 ? FULL : (u == 1 ? HALF : ' ');
            uint8_t col_fg = v > 75 ? LIGHT_RED : (v > 40 ? YELLOW : LIGHT_GREEN);
            vga_put_at(6 + col, y, c, txt(col_fg));
        }
    }
    text(0, 15, DARK_GREY, "100%%"); text(1, 18, DARK_GREY, " 0%%");
    uint32_t now = pos ? sched_cpu_history[(pos - 1) % 60] : 0;
    text(68, 16, WHITE, "now: %3u%%", now);

    /* ---- memory ---- */
    uint32_t tot = pmm_total_frames(), used = pmm_used_frames();
    text(1, 20, WHITE, "RAM  ");
    bar(6, 20, 30, used * 100 / tot, LIGHT_CYAN);
    text(37, 20, LIGHT_GREY, "%u / %u KB  (%u of %u frames)", used * 4, tot * 4, used, tot);

    heap_stats_t h; heap_get_stats(&h);
    text(1, 21, WHITE, "HEAP ");
    bar(6, 21, 30, h.heap_size ? h.used_bytes * 100 / h.heap_size : 0, LIGHT_MAGENTA);
    text(37, 21, LIGHT_GREY, "%u / %u KB  blocks %u used %u free",
         h.used_bytes / 1024, h.heap_size / 1024, h.blocks_used, h.blocks_free);

    /* ---- latest kernel events (e.g. a crashed task) ---- */
    text(1, 22, LIGHT_RED, "%s", klog_get(0));

    /* ---- keys ---- */
    vga_fill_row(23, ' ', ATTR(BLACK, LIGHT_GREY));
    vga_write_at(0, 23,
        " [s]pinner [p]rimes [c]ounter [m]emhog [x]crash [k]ill last [+/-]slice [q]uit",
        ATTR(BLACK, LIGHT_GREY));
}

static int spawn(const char *name) {
    const program_t *p = program_find(name);
    return p ? task_create(p->name, p->entry) : -1;
}

static void kill_last(void) {      /* kill the most recently started task */
    int best = -1;
    for (int i = 0; i < MAX_TASKS; i++) {
        task_t *t = task_get(i);
        if (t->state != TASK_UNUSED && t->state != TASK_ZOMBIE && !t->system &&
            t->pid > best) best = t->pid;
    }
    if (best > 0) task_kill(best);
}

void dashboard_run(void) {
    vga_hide_cursor(1);
    dashboard_active = 1;
    for (;;) {
        draw();
        task_sleep(200);                     /* refresh 5 times per second */
        int c;
        while ((c = kbd_poll()) >= 0) {
            switch (c) {
            case 'q': case 'Q': case 27:
                dashboard_active = 0;
                vga_hide_cursor(0);
                vga_clear();
                return;
            case 's': spawn("spinner"); break;
            case 'p': spawn("primes");  break;
            case 'c': spawn("counter"); break;
            case 'm': spawn("memhog");  break;
            case 'x': spawn("crash");   break;
            case 'k': kill_last();      break;
            case '+': if (sched_quantum < 100) sched_quantum++; break;
            case '-': if (sched_quantum > 1)   sched_quantum--; break;
            }
        }
    }
}
