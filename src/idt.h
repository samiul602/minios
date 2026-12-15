#ifndef IDT_H
#define IDT_H
#include <stdint.h>

/* The exact layout of what common_stub (interrupts.asm) pushes on the stack.
 * Saving this structure = saving the complete CPU state of a task.        */
typedef struct regs {
    uint32_t gs, fs, es, ds;                          /* pushed by us     */
    uint32_t edi, esi, ebp, esp_dummy, ebx, edx, ecx, eax; /* by pusha    */
    uint32_t int_no, err_code;                        /* by the stub      */
    uint32_t eip, cs, eflags;                         /* by the CPU       */
} regs_t;

/* An IRQ handler gets the saved registers and returns the registers to
 * resume - usually the same pointer, or another task's after scheduling. */
typedef regs_t *(*irq_handler_t)(regs_t *r);

void idt_init(void);
void irq_install(int irq, irq_handler_t handler);

#endif
