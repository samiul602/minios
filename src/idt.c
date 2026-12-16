/* =============================================================================
 * idt.c - Interrupt Descriptor Table, PIC setup and the interrupt dispatcher.
 *
 * Interrupt = "stop what you are doing and run this function". Sources:
 *   - CPU exceptions (0..31): divide by zero, page fault, ...
 *   - hardware IRQs  (32..47): timer, keyboard ... delivered by the 8259 PIC
 *   - software int   (0x80)  : a task calls "int $0x80" to yield the CPU
 *
 * The IDT tells the CPU which stub (interrupts.asm) to run for each vector.
 * ========================================================================== */
#include "idt.h"
#include "io.h"
#include "lib.h"
#include "vga.h"
#include "task.h"

struct idt_entry {
    uint16_t base_low;
    uint16_t selector;      /* code segment to run the handler in (0x08) */
    uint8_t  zero;
    uint8_t  flags;         /* 0x8E = present, ring 0, 32-bit interrupt gate */
    uint16_t base_high;
} __attribute__((packed));

struct idt_ptr { uint16_t limit; uint32_t base; } __attribute__((packed));

static struct idt_entry idt[256];
static struct idt_ptr   idtp;
static irq_handler_t    irq_handlers[16];

extern uint32_t isr_stub_table[32];
extern uint32_t irq_stub_table[16];
extern uint32_t isr_syscall_stub;
extern void idt_load(uint32_t);

static void idt_set(int n, uint32_t handler) {
    idt[n].base_low  = handler & 0xFFFF;
    idt[n].base_high = (handler >> 16) & 0xFFFF;
    idt[n].selector  = 0x08;
    idt[n].zero      = 0;
    idt[n].flags     = 0x8E;
}

/* The two 8259 PICs by default deliver IRQ 0-7 on vectors 8-15, which clash
 * with CPU exceptions. We "remap" them to vectors 32-47.                    */
static void pic_remap(void) {
    outb(0x20, 0x11); io_wait();   /* ICW1: start init, expect ICW4 */
    outb(0xA0, 0x11); io_wait();
    outb(0x21, 0x20); io_wait();   /* ICW2: master offset = 32      */
    outb(0xA1, 0x28); io_wait();   /*       slave offset  = 40      */
    outb(0x21, 0x04); io_wait();   /* ICW3: slave on IRQ2           */
    outb(0xA1, 0x02); io_wait();
    outb(0x21, 0x01); io_wait();   /* ICW4: 8086 mode               */
    outb(0xA1, 0x01); io_wait();
    outb(0x21, 0x00);              /* unmask all IRQs               */
    outb(0xA1, 0x00);
}

void idt_init(void) {
    idtp.limit = sizeof(idt) - 1;
    idtp.base  = (uint32_t)&idt;
    memset(idt, 0, sizeof(idt));
    pic_remap();
    for (int i = 0; i < 32; i++) idt_set(i, isr_stub_table[i]);
    for (int i = 0; i < 16; i++) idt_set(32 + i, irq_stub_table[i]);
    idt_set(0x80, isr_syscall_stub);
    idt_load((uint32_t)&idtp);
}

void irq_install(int irq, irq_handler_t h) { irq_handlers[irq] = h; }

static const char *exception_names[32] = {
    "Divide by zero", "Debug", "NMI", "Breakpoint", "Overflow",
    "Bound range exceeded", "Invalid opcode", "Device not available",
    "Double fault", "Coprocessor overrun", "Invalid TSS",
    "Segment not present", "Stack fault", "General protection fault",
    "Page fault", "Reserved", "x87 FPU error", "Alignment check",
    "Machine check", "SIMD FPU error", "Virtualization", "Control protection",
    "Reserved", "Reserved", "Reserved", "Reserved", "Reserved", "Reserved",
    "Hypervisor injection", "VMM communication", "Security", "Reserved"
};

/* A CPU exception happened. If a normal task caused it, we kill only that
 * task (like a "segmentation fault" on Linux) and keep the OS running.
 * If the kernel core itself (idle task) faults, we have to panic.         */
static regs_t *handle_exception(regs_t *r) {
    char msg[128];
    uint32_t cr2 = 0;
    if (r->int_no == 14) __asm__ volatile ("mov %%cr2, %0" : "=r"(cr2));

    task_t *t = task_current();
    if (t && t->pid != 0) {
        if (r->int_no == 14)
            snprintf(msg, sizeof msg, "[kernel] task %d (%s) killed: page fault at 0x%x",
                     t->pid, t->name, cr2);
        else
            snprintf(msg, sizeof msg, "[kernel] task %d (%s) killed: %s",
                     t->pid, t->name, exception_names[r->int_no]);
        klog_event(msg);
        if (!dashboard_active) {           /* print it on the console too */
            vga_set_color(LIGHT_RED, BLACK);
            kprintf("\n%s\n", msg);
            vga_set_color(LIGHT_GREY, BLACK);
        }
        return task_kill_current(r);   /* switch to another task */
    }
    snprintf(msg, sizeof msg, "%s (int %d, err 0x%x, eip 0x%x, cr2 0x%x)",
             exception_names[r->int_no], r->int_no, r->err_code, r->eip, cr2);
    panic(msg);
    return r;
}

/* Called from common_stub for EVERY interrupt. Returns the register frame
 * that should be resumed (this is how a task switch is performed).        */
regs_t *interrupt_dispatch(regs_t *r) {
    if (r->int_no < 32)
        return handle_exception(r);

    if (r->int_no == 0x80)               /* voluntary yield */
        return schedule(r);

    if (r->int_no >= 32 && r->int_no < 48) {
        int irq = r->int_no - 32;
        /* Tell the PIC we handled it ("End Of Interrupt") */
        if (irq >= 8) outb(0xA0, 0x20);
        outb(0x20, 0x20);
        if (irq_handlers[irq]) return irq_handlers[irq](r);
    }
    return r;
}
