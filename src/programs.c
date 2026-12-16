/* =============================================================================
 * programs.c - Demo programs (each runs as its own task).
 *
 * They are designed to show OS concepts clearly in `ps` and in `dashboard`:
 *   counter : mostly SLEEPS        -> uses ~0% CPU (I/O-bound like behaviour)
 *   spinner : never sleeps         -> CPU-bound, gets preempted by the timer
 *   primes  : CPU-bound math       -> with spinner, CPU is shared fairly
 *   memhog  : allocates & frees    -> heap and physical frames go up/down
 *   crash   : bad pointer          -> page fault, kernel kills only this task
 *   divzero : divides by zero      -> CPU exception, task killed
 * Each program writes a number into task->progress that `ps` displays.
 * ========================================================================== */
#include "programs.h"
#include "task.h"
#include "memory.h"
#include "lib.h"

static void prog_counter(void) {
    task_t *me = task_current();
    for (;;) { me->progress++; task_sleep(500); }
}

static void prog_spinner(void) {
    task_t *me = task_current();
    for (;;) {
        for (volatile int i = 0; i < 100000; i++) { }   /* burn CPU */
        me->progress++;
    }
}

static void prog_primes(void) {
    task_t *me = task_current();
    for (uint32_t n = 2;; n++) {
        int prime = 1;
        for (uint32_t d = 2; d * d <= n; d++)
            if (n % d == 0) { prime = 0; break; }
        if (prime) me->progress = n;         /* largest prime found so far */
    }
}

#define HOG_BLOCKS 48
static void prog_memhog(void) {
    task_t *me = task_current();
    void *blocks[HOG_BLOCKS];
    for (;;) {
        for (int i = 0; i < HOG_BLOCKS; i++) {     /* allocate 48 x 32 KB */
            blocks[i] = kmalloc(32 * 1024);
            if (blocks[i]) memset(blocks[i], 0xAB, 32 * 1024);  /* touch it */
            me->progress = (i + 1) * 32;            /* KB held */
            task_sleep(100);
        }
        for (int i = 0; i < HOG_BLOCKS; i++) {     /* then free everything */
            kfree(blocks[i]);
            me->progress = (HOG_BLOCKS - i - 1) * 32;
            task_sleep(60);
        }
    }
}

static void prog_crash(void) {
    task_sleep(1000);
    volatile uint32_t *bad = (uint32_t *)0xDEADB000;   /* not mapped! */
    *bad = 42;                                         /* -> page fault */
}

static void prog_divzero(void) {
    task_sleep(1000);
    volatile int zero = 0;
    volatile int x = 10 / zero;                        /* -> exception 0 */
    (void)x;
}

const program_t programs[] = {
    { "counter", prog_counter, "sleeps 0.5s, counts up (low CPU)" },
    { "spinner", prog_spinner, "busy loop forever (CPU-bound)" },
    { "primes",  prog_primes,  "finds prime numbers (CPU-bound)" },
    { "memhog",  prog_memhog,  "allocates 1.5 MB then frees it, repeats" },
    { "crash",   prog_crash,   "touches unmapped memory -> page fault" },
    { "divzero", prog_divzero, "divides by zero -> CPU exception" },
};
const int program_count = sizeof(programs) / sizeof(programs[0]);

const program_t *program_find(const char *name) {
    for (int i = 0; i < program_count; i++)
        if (strcmp(programs[i].name, name) == 0) return &programs[i];
    return 0;
}
