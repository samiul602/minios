/* task.h - processes (kernel threads) and the round-robin scheduler. */
#ifndef TASK_H
#define TASK_H
#include <stdint.h>
#include "idt.h"

#define MAX_TASKS   16
#define STACK_SIZE  8192
#define NAME_LEN    16

typedef enum {
    TASK_UNUSED = 0,   /* free slot in the task table                  */
    TASK_READY,        /* can run, waiting for its turn                */
    TASK_RUNNING,      /* currently owns the CPU                       */
    TASK_SLEEPING,     /* waiting for a time (task_sleep)              */
    TASK_BLOCKED,      /* waiting for keyboard input                   */
    TASK_ZOMBIE        /* finished; its memory will be freed soon      */
} task_state_t;

typedef struct task {
    int          pid;
    char         name[NAME_LEN];
    task_state_t state;
    regs_t      *regs;          /* saved CPU state (on its own stack)  */
    uint8_t     *stack;         /* kmalloc'ed kernel stack             */
    uint32_t     wake_tick;     /* for TASK_SLEEPING                   */
    uint32_t     cpu_ticks;     /* total timer ticks spent running     */
    uint32_t     last_ticks;    /* cpu_ticks at last 1-second sample   */
    uint32_t     cpu_percent;   /* CPU usage during the last second    */
    uint32_t     switches;      /* how many times it was scheduled     */
    uint32_t     start_tick;
    volatile uint32_t progress; /* a number the program reports (ps)   */
    int          system;        /* 1 = core task, cannot be killed     */
} task_t;

void     tasking_init(void);
int      task_create(const char *name, void (*entry)(void));
int      task_kill(int pid);
void     task_set_system(int pid);
void     task_exit(void);
void     task_yield(void);
void     task_sleep(uint32_t ms);
task_t  *task_current(void);
task_t  *task_get(int index);         /* index 0..MAX_TASKS-1 */

/* used by interrupt handlers */
regs_t  *schedule(regs_t *r);
regs_t  *scheduler_tick(regs_t *r);
regs_t  *task_kill_current(regs_t *r);
void     task_block_keyboard(void);   /* call with interrupts disabled */
void     task_wake_keyboard(void);

/* scheduler statistics (for ps / dashboard) */
extern volatile uint32_t sched_quantum;      /* ticks per time slice     */
extern volatile uint32_t sched_switches;     /* total context switches   */
extern volatile uint32_t sched_cpu_history[60]; /* busy % per second     */
extern volatile uint32_t sched_history_pos;
const char *task_state_name(task_state_t s);

#endif
