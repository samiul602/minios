; =============================================================================
; boot.asm - The very first code of MiniOS that runs.
;
; GRUB (or QEMU's -kernel option) loads our kernel using the "Multiboot"
; standard. Multiboot requires a small header near the start of the file so
; the bootloader can recognise us as a kernel. When GRUB jumps here the CPU is
; already in 32-bit protected mode, but we have NO stack yet, so the first
; thing we do is set one up and then call our C function kernel_main().
; =============================================================================

MBALIGN  equ 1 << 0              ; ask GRUB to align loaded modules on 4KB
MEMINFO  equ 1 << 1              ; ask GRUB to give us a memory map/size
FLAGS    equ MBALIGN | MEMINFO
MAGIC    equ 0x1BADB002          ; "magic number" that marks a Multiboot header
CHECKSUM equ -(MAGIC + FLAGS)    ; MAGIC + FLAGS + CHECKSUM must equal 0

section .multiboot
align 4
    dd MAGIC
    dd FLAGS
    dd CHECKSUM

; Reserve 16 KB for the boot stack (stacks grow downwards on x86).
section .bss
align 16
stack_bottom:
    resb 16384
stack_top:

section .text
global _start
extern kernel_main

_start:
    mov  esp, stack_top          ; now C code can use the stack
    push ebx                     ; arg 2: pointer to the Multiboot info struct
    push eax                     ; arg 1: magic value (0x2BADB002 if OK)
    call kernel_main             ; jump into C - should never return

    cli                          ; if it ever returns: disable interrupts
.hang:
    hlt                          ; and halt the CPU forever
    jmp .hang
