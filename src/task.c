/* =============================================================================
 * task.c - Multitasking: tasks, context switching and the scheduler.
 *
 * Every task has its own kernel stack. When a task is interrupted, the
 * interrupt stub saves all its registers ON ITS OWN STACK and gives us a
 * pointer to them (regs_t*). To switch tasks we simply remember that pointer
 * in the task table and return the saved pointer of the next task; the stub
 * then restores the registers of the next task and "iret"s into it.
 *
 * Scheduling policy: ROUND ROBIN with a time quantum.
 *   - The PIT fires 100 times per second (1 tick = 10 ms).
 *   - A task may run for `sched_quantum` ticks, then it is PREEMPTED and the
 *     next READY task in the table gets the CPU.
 *   - Sleeping / blocked tasks are skipped until they are woken up.
 *   - Task 0 ("idle") runs only when nobody else is ready; it halts the CPU.
 * ========================================================================== */
#include "task.h"
#include "memory.h"
#include "lib.h"
#include "io.h"
#include "timer.h"

static task_t tasks[MAX_TASKS];
static int current = 0;                 /* index of the running task    */
static int next_pid = 1;
static uint32_t slice_left = 0;

volatile uint32_t sched_quantum = 5;    /* 5 ticks = 50 ms time slice   */
volatile uint32_t sched_switches = 0;
volatile uint32_t sched_cpu_history[60];
volatile uint32_t sched_history_pos = 0;
static uint32_t last_sample_tick = 0;

const char *task_state_name(task_state_t s) {
    switch (s) {
    case TASK_READY:    return "READY";
    case TASK_RUNNING:  return "RUNNING";
    case TASK_SLEEPING: return "SLEEP";
    case TASK_BLOCKED:  return "BLOCKED";
    case TASK_ZOMBIE:   return "ZOMBIE";
    default:            return "-";
    }
}

task_t *task_current(void) { return &tasks[current]; }
task_t *task_get(int i)    { return (i >= 0 && i < MAX_TASKS) ? &tasks[i] : 0; }

/* The code that kmalloc'ed task 0 runs on is the boot stack: kernel_main()
 * simply becomes the idle task.                                           */
void tasking_init(void) {
    memset(tasks, 0, sizeof(tasks));
    tasks[0].pid = 0;
    strcpy(tasks[0].name, "idle");
    tasks[0].state = TASK_RUNNING;
    tasks[0].system = 1;
    current = 0;
    slice_left = sched_quantum;
}

/* If a task's main function returns, it "returns" here. */
static void task_trampoline_exit(void) { task_exit(); }

int task_create(const char *name, void (*entry)(void)) {
    uint8_t *stack = kmalloc(STACK_SIZE);
    if (!stack) return -1;

    uint32_t f = irq_save();
    int slot = -1;
    for (int i = 1; i < MAX_TASKS; i++)
        if (tasks[i].state == TASK_UNUSED) { slot = i; break; }
    if (slot < 0) { irq_restore(f); kfree(stack); return -1; }

    task_t *t = &tasks[slot];
    memset(t, 0, sizeof(*t));
    t->pid = next_pid++;
    strncpy(t->name, name, NAME_LEN - 1);
    t->stack = stack;
    t->start_tick = timer_ticks();

    /* Build a FAKE interrupt frame at the top of the new stack, exactly as
     * if this task had been interrupted right before its first instruction.
     * The first time the scheduler picks it, common_stub will "restore" these
     * values and iret will jump to entry() with interrupts enabled.       */
    uint32_t *top = (uint32_t *)(stack + STACK_SIZE);
    *--top = (uint32_t)task_trampoline_exit;   /* return address of entry() */
    regs_t *r = (regs_t *)((uint8_t *)top - sizeof(regs_t));
    memset(r, 0, sizeof(*r));
    r->gs = r->fs = r->es = r->ds = 0x10;      /* kernel data segment    */
    r->cs = 0x08;                              /* kernel code segment    */
    r->eip = (uint32_t)entry;                  /* start here             */
    r->eflags = 0x202;                         /* IF=1: interrupts on    */
    t->regs = r;
    t->state = TASK_READY;

    irq_restore(f);
    return t->pid;
}

/* Every second, compute CPU% of every task (ticks used in the last second). */
static void sample_cpu_usage(void) {
    uint32_t now = timer_ticks();
    if (now - last_sample_tick < TIMER_HZ) return;
    uint32_t elapsed = now - last_sample_tick;
    last_sample_tick = now;
    for (int i = 0; i < MAX_TASKS; i++) {
        task_t *t = &tasks[i];
        if (t->state == TASK_UNUSED) continue;
        t->cpu_percent = (t->cpu_ticks - t->last_ticks) * 100 / elapsed;
        if (t->cpu_percent > 100) t->cpu_percent = 100;
        t->last_ticks = t->cpu_ticks;
    }
    sched_cpu_history[sched_history_pos % 60] = 100 - tasks[0].cpu_percent;
    sched_history_pos++;
}

/* THE SCHEDULER. Saves the current task's registers and chooses the next. */
regs_t *schedule(regs_t *r) {
    uint32_t now = timer_ticks();
    tasks[current].regs = r;
    if (tasks[current].state == TASK_RUNNING)
        tasks[current].state = TASK_READY;

    /* Wake up sleepers whose time has come, free finished tasks */
    for (int i = 1; i < MAX_TASKS; i++) {
        task_t *t = &tasks[i];
        if (t->state == TASK_SLEEPING && (int32_t)(now - t->wake_tick) >= 0)
            t->state = TASK_READY;
        if (t->state == TASK_ZOMBIE && i != current) {
            kfree(t->stack);              /* safe: we are not on it */
            t->state = TASK_UNUSED;
        }
    }

    /* Round robin: look at the tasks AFTER the current one, wrapping around */
    int next = 0;                         /* default: idle */
    for (int k = 1; k <= MAX_TASKS; k++) {
        int i = (current + k) % MAX_TASKS;
        if (i != 0 && tasks[i].state == TASK_READY) { next = i; break; }
    }

    if (next != current) sched_switches++;
    current = next;
    tasks[current].state = TASK_RUNNING;
    tasks[current].switches++;
    slice_left = sched_quantum;
    return tasks[current].regs;
}

/* Called by the timer on every tick (100 Hz). */
regs_t *scheduler_tick(regs_t *r) {
    tasks[current].cpu_ticks++;
    sample_cpu_usage();

    /* Is there a sleeper that should wake up now? Then don't let idle wait. */
    if (current == 0) {
        for (int i = 1; i < MAX_TASKS; i++)
            if (tasks[i].state == TASK_READY ||
                (tasks[i].state == TASK_SLEEPING &&
                 (int32_t)(timer_ticks() - tasks[i].wake_tick) >= 0))
                return schedule(r);
        return r;
    }
    if (slice_left > 0) slice_left--;
    if (slice_left == 0) return schedule(r);    /* time slice over: PREEMPT */
    return r;
}

/* Give up the CPU voluntarily: software interrupt 0x80 -> schedule(). */
void task_yield(void) { __asm__ volatile ("int $0x80"); }

void task_sleep(uint32_t ms) {
    uint32_t f = irq_save();
    uint32_t t = ms * TIMER_HZ / 1000;
    tasks[current].wake_tick = timer_ticks() + (t ? t : 1);
    tasks[current].state = TASK_SLEEPING;
    task_yield();
    irq_restore(f);
}

void task_exit(void) {
    __asm__ volatile ("cli");
    tasks[current].state = TASK_ZOMBIE;
    task_yield();                         /* never returns */
    for (;;) hlt();
}

/* Kill another task by pid. Its stack is freed by the scheduler later. */
int task_kill(int pid) {
    uint32_t f = irq_save();
    for (int i = 1; i < MAX_TASKS; i++) {
        if (tasks[i].state != TASK_UNUSED && tasks[i].state != TASK_ZOMBIE &&
            tasks[i].pid == pid) {
            if (tasks[i].system) { irq_restore(f); return -2; }  /* protected */
            tasks[i].state = TASK_ZOMBIE;
            irq_restore(f);
            if (i == current) task_yield();
            return 0;
        }
    }
    irq_restore(f);
    return -1;
}

void task_set_system(int pid) {
    for (int i = 0; i < MAX_TASKS; i++)
        if (tasks[i].pid == pid && tasks[i].state != TASK_UNUSED) tasks[i].system = 1;
}

/* Used by the exception handler: the running task crashed. */
regs_t *task_kill_current(regs_t *r) {
    tasks[current].state = TASK_ZOMBIE;
    return schedule(r);
}

void task_block_keyboard(void) {
    tasks[current].state = TASK_BLOCKED;
    task_yield();
}

void task_wake_keyboard(void) {
    for (int i = 1; i < MAX_TASKS; i++)
        if (tasks[i].state == TASK_BLOCKED) tasks[i].state = TASK_READY;
}
