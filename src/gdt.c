/* =============================================================================
 * gdt.c - Global Descriptor Table.
 *
 * x86 "segmentation" is mostly a legacy feature, but in protected mode the CPU
 * still requires a GDT. We use the common "flat" model: code and data segments
 * both start at address 0 and cover the full 4 GB, so segmentation does
 * nothing and all real memory protection is done by PAGING instead.
 *
 *   index 0 (0x00) : null descriptor (required by the CPU)
 *   index 1 (0x08) : kernel code segment, ring 0
 *   index 2 (0x10) : kernel data segment, ring 0
 * ========================================================================== */
#include <stdint.h>
#include "gdt.h"

struct gdt_entry {
    uint16_t limit_low;
    uint16_t base_low;
    uint8_t  base_mid;
    uint8_t  access;        /* present, privilege ring, type (code/data) */
    uint8_t  granularity;   /* 4KB granularity, 32-bit, upper limit bits */
    uint8_t  base_high;
} __attribute__((packed));

struct gdt_ptr {
    uint16_t limit;
    uint32_t base;
} __attribute__((packed));

static struct gdt_entry gdt[3];
static struct gdt_ptr   gp;

extern void gdt_flush(uint32_t);   /* interrupts.asm */

static void set_entry(int i, uint32_t base, uint32_t limit,
                      uint8_t access, uint8_t gran) {
    gdt[i].base_low    = base & 0xFFFF;
    gdt[i].base_mid    = (base >> 16) & 0xFF;
    gdt[i].base_high   = (base >> 24) & 0xFF;
    gdt[i].limit_low   = limit & 0xFFFF;
    gdt[i].granularity = ((limit >> 16) & 0x0F) | (gran & 0xF0);
    gdt[i].access      = access;
}

void gdt_init(void) {
    gp.limit = sizeof(gdt) - 1;
    gp.base  = (uint32_t)&gdt;
    set_entry(0, 0, 0, 0, 0);                 /* null                    */
    set_entry(1, 0, 0xFFFFFFFF, 0x9A, 0xCF);  /* code: present,ring0,exec */
    set_entry(2, 0, 0xFFFFFFFF, 0x92, 0xCF);  /* data: present,ring0,rw   */
    gdt_flush((uint32_t)&gp);
}
