# MiniOS

A small 32-bit x86 operating system kernel written from scratch in C and
assembly, booted with GRUB and run in QEMU.

## Progress

- [x] **Stage 1 - Boot:** Multiboot header, stack setup, jump to C, write to VGA memory
- [ ] Stage 2 - VGA driver and keyboard
- [ ] Stage 3 - GDT, IDT, interrupts and timer
- [ ] Stage 4 - Physical memory, paging and heap
- [ ] Stage 5 - Multitasking and scheduler
- [ ] Stage 6 - Shell, live OS dashboard, fault isolation

## Build and run (Windows)

1. Install Docker Desktop and QEMU for Windows.
2. Double-click `build.bat` (creates `build\minios.iso`).
3. Double-click `run.bat`.

Linux/macOS: `make && make run`.
