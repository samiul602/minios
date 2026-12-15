; =============================================================================
; interrupts.asm - Low level CPU glue that cannot be written in C.
;
;  * gdt_flush : load the Global Descriptor Table and reload segment registers
;  * idt_load  : load the Interrupt Descriptor Table
;  * isrN/irqN : one small "stub" per interrupt vector. Every stub pushes the
;                interrupt number and jumps to common_stub.
;  * common_stub : saves ALL registers of the interrupted code on its stack,
;                calls the C function interrupt_dispatch(regs*), and then
;                restores registers from the pointer that C returned.
;
; THE TRICK FOR MULTITASKING: interrupt_dispatch() may return a *different*
; stack pointer (the saved registers of another task). We load that into ESP,
; so the "popa / iret" at the end resumes a different task. That is our whole
; context switch!
; =============================================================================

section .text

global gdt_flush
gdt_flush:
    mov  eax, [esp + 4]          ; argument: pointer to GDT descriptor
    lgdt [eax]
    mov  ax, 0x10                ; 0x10 = offset of our kernel DATA segment
    mov  ds, ax
    mov  es, ax
    mov  fs, ax
    mov  gs, ax
    mov  ss, ax
    jmp  0x08:.reload_cs         ; far jump reloads CS with kernel CODE (0x08)
.reload_cs:
    ret

global idt_load
idt_load:
    mov  eax, [esp + 4]
    lidt [eax]
    ret

; ---- Stub generators --------------------------------------------------------
; Some CPU exceptions push an error code automatically, others do not. To keep
; one common stack layout we push a dummy 0 for those that don't.
%macro ISR_NOERR 1
global isr%1
isr%1:
    push dword 0                 ; dummy error code
    push dword %1                ; interrupt number
    jmp  common_stub
%endmacro

%macro ISR_ERR 1
global isr%1
isr%1:
    push dword %1                ; CPU already pushed the error code
    jmp  common_stub
%endmacro

; Hardware IRQ 0..15 are remapped to vectors 32..47
%macro IRQ 2
global irq%1
irq%1:
    push dword 0
    push dword %2
    jmp  common_stub
%endmacro

; CPU exceptions 0..31
ISR_NOERR 0   ; divide by zero
ISR_NOERR 1   ; debug
ISR_NOERR 2   ; NMI
ISR_NOERR 3   ; breakpoint
ISR_NOERR 4   ; overflow
ISR_NOERR 5   ; bound range
ISR_NOERR 6   ; invalid opcode
ISR_NOERR 7   ; device not available
ISR_ERR   8   ; double fault
ISR_NOERR 9   ; coprocessor segment overrun
ISR_ERR   10  ; invalid TSS
ISR_ERR   11  ; segment not present
ISR_ERR   12  ; stack segment fault
ISR_ERR   13  ; general protection fault
ISR_ERR   14  ; page fault
ISR_NOERR 15
ISR_NOERR 16  ; x87 floating point
ISR_ERR   17  ; alignment check
ISR_NOERR 18  ; machine check
ISR_NOERR 19  ; SIMD floating point
ISR_NOERR 20
ISR_ERR   21
ISR_NOERR 22
ISR_NOERR 23
ISR_NOERR 24
ISR_NOERR 25
ISR_NOERR 26
ISR_NOERR 27
ISR_NOERR 28
ISR_ERR   29
ISR_ERR   30
ISR_NOERR 31

; Hardware interrupts
IRQ 0, 32     ; PIT timer
IRQ 1, 33     ; keyboard
IRQ 2, 34
IRQ 3, 35
IRQ 4, 36
IRQ 5, 37
IRQ 6, 38
IRQ 7, 39
IRQ 8, 40
IRQ 9, 41
IRQ 10, 42
IRQ 11, 43
IRQ 12, 44
IRQ 13, 45
IRQ 14, 46
IRQ 15, 47

; Software interrupt 0x80 - used by tasks to voluntarily give up the CPU
ISR_NOERR 128

extern interrupt_dispatch

common_stub:
    pusha                        ; push EAX,ECX,EDX,EBX,ESP,EBP,ESI,EDI
    push ds
    push es
    push fs
    push gs

    mov  ax, 0x10                ; make sure we use kernel data segments
    mov  ds, ax
    mov  es, ax
    mov  fs, ax
    mov  gs, ax

    push esp                     ; argument: pointer to the saved registers
    call interrupt_dispatch      ; returns (maybe another task's) regs pointer
    mov  esp, eax                ; <-- CONTEXT SWITCH happens here

    pop  gs
    pop  fs
    pop  es
    pop  ds
    popa
    add  esp, 8                  ; remove interrupt number + error code
    iret                         ; return to (possibly different) task

; Tables of stub addresses so C can fill the IDT in a loop
section .data
global isr_stub_table
isr_stub_table:
%assign i 0
%rep 32
    dd isr%+i
%assign i i+1
%endrep

global irq_stub_table
irq_stub_table:
%assign i 0
%rep 16
    dd irq%+i
%assign i i+1
%endrep

global isr_syscall_stub
isr_syscall_stub:
    dd isr128
