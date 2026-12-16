# MiniOS

A small 32-bit x86 operating system kernel written from scratch in C and
assembly, booted with GRUB and run in QEMU.

## Progress

- [x] **Stage 1 - Boot:** Multiboot header, stack setup, jump to C, write to VGA memory
- [x] **Stage 2 - VGA driver and keyboard:** colours, scrolling, cursor, `kprintf`, PS/2 keyboard (polling)
- [x] **Stage 3 - GDT, IDT, interrupts and timer:** PIC remap, CPU exceptions, PIT at 100 Hz, interrupt-driven keyboard
- [x] **Stage 4 - Physical memory, paging and heap:** bitmap frame allocator, two-level paging, `kmalloc`/`kfree` (first fit, split, coalesce, grows on demand)
- [x] **Stage 5 - Multitasking and scheduler:** kernel threads, context switch via the interrupt frame, preemptive round robin with adjustable time slice, sleep and blocked states, per-task CPU%
- [x] **Stage 6 - Shell, live OS dashboard, fault isolation:** full shell with history, real-time `dashboard` (per-task CPU%, 60 s CPU graph, RAM/heap bars, live controls), crashing tasks are killed while the OS keeps running

## Run (Windows)

1. Install QEMU for Windows: <https://qemu.weilnetz.de/w64/>
2. Double-click `run.bat`. It boots `prebuilt\minios.iso`.

## Build (optional)

You only need this if you want to compile the code yourself.
GitHub Actions also builds the ISO automatically on every push.

- Windows: install Docker Desktop, then double-click `build.bat` (creates `build\minios.iso`, which `run.bat` then uses).

Linux/macOS: `make && make run`.
