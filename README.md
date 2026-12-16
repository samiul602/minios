# MiniOS — a 32-bit x86 kernel from scratch, with a live OS dashboard

MiniOS is a small operating system kernel written from scratch in C and x86
assembly. It boots with GRUB (Multiboot) and runs in QEMU. It has hardware
interrupts, paging, a heap allocator, preemptive multitasking, a shell, and a
**live OS dashboard** that shows the scheduler and memory managers working in
real time.

> Bangla step-by-step guide (Windows setup, GitHub upload, demo):
> [docs/GUIDE_BN.md](docs/GUIDE_BN.md)

![Live dashboard](docs/screenshots/4-dashboard.png)

## Features

| Area | What MiniOS implements | File |
|---|---|---|
| Boot | Multiboot header, stack setup, jump to C | `src/boot.asm` |
| Segmentation | GDT with flat ring-0 code/data segments | `src/gdt.c` |
| Interrupts | IDT, 32 CPU exceptions, 8259 PIC remap, 16 IRQs, `int 0x80` yield | `src/idt.c`, `src/interrupts.asm` |
| Timer | 8253/8254 PIT at 100 Hz drives time and preemption | `src/timer.c` |
| Keyboard | PS/2 scancode set 1 driver, shift/caps, arrows, ring buffer, **blocking input** | `src/keyboard.c` |
| Screen | VGA text mode 80x25, colours, scrolling, hardware cursor | `src/vga.c` |
| Physical memory | Bitmap frame allocator (4 KB frames) | `src/pmm.c` |
| Virtual memory | Two-level paging, identity-mapped kernel, heap mapped on demand | `src/paging.c` |
| Heap | `kmalloc`/`kfree`: first-fit, block splitting, coalescing, grows via paging | `src/heap.c` |
| Multitasking | Kernel threads, context switch through the interrupt frame, preemptive round robin, adjustable time slice, sleep, blocked state | `src/task.c` |
| Fault isolation | A task that page-faults or divides by zero is killed; the OS keeps running | `src/idt.c` |
| Shell | `help ps mem run kill dashboard quantum uptime sleep echo about reboot halt`, command history | `src/shell.c` |
| **Live dashboard** | Per-task state & CPU%, 60-second CPU load graph, RAM and heap bars, kernel event log; start/kill tasks and change the time slice live | `src/dashboard.c` |
| Demo programs | `counter`, `spinner`, `primes`, `memhog`, `crash`, `divzero` | `src/programs.c` |

About 2,000 lines of commented C and assembly.

## Quick start on Windows

1. Install **QEMU for Windows**: <https://qemu.weilnetz.de/w64/> (keep the default folder `C:\Program Files\qemu`).
2. Double-click **`run.bat`**. It boots `prebuilt\minios.iso`, so you can try MiniOS without building.
3. *(Optional)* To compile it yourself, install **Docker Desktop** (<https://www.docker.com/products/docker-desktop/>), start it, then double-click **`build.bat`**. It creates `build\minios.iso`, and `run.bat` uses that from then on. Docker is not needed just to run MiniOS.

On Linux/macOS/WSL: `./build.sh` (Docker) or `make && make run` (needs `gcc-multilib nasm grub-pc-bin xorriso mtools qemu-system-x86`).

GitHub Actions (`.github/workflows/build.yml`) also builds the ISO on every push.

## Try this in MiniOS

```
help                 list commands
run                  list demo programs
run spinner          start a CPU-bound task
run primes           another CPU-bound task -> they share the CPU 50/50
run counter          a task that mostly sleeps -> ~0% CPU
run memhog           allocates and frees 1.5 MB in a loop
ps                   process table
mem                  frames, pages and heap
dashboard            live view (keys: s p c m x k + - q)
quantum 1            10 ms time slice -> more context switches
run crash            page fault -> only that task is killed
kill <pid>           stop a task
```

## How it works (short)

**Boot.** GRUB loads `kernel.bin` at 1 MB and jumps to `_start` (`boot.asm`) in
32-bit protected mode. `_start` sets up a stack and calls `kernel_main`.

**Interrupts.** `kernel_main` loads a GDT and an IDT, and remaps the PIC so IRQ
0–15 become vectors 32–47. Every interrupt enters a small assembly stub that
pushes all registers and calls `interrupt_dispatch(regs*)`.

**Context switching.** `interrupt_dispatch` returns a `regs*`. The stub loads
it into `ESP` and then pops registers and does `iret`. If the scheduler returns
another task's saved `regs*`, the CPU resumes that task. A new task gets a fake
interrupt frame on its own stack, so its first "return from interrupt" jumps
to its entry function.

**Scheduling.** The PIT fires 100 times a second. Each tick charges one tick
of CPU time to the running task. When its time slice (default 5 ticks = 50 ms)
runs out, the scheduler picks the next READY task in round-robin order.
Sleeping tasks are woken when their time comes. Tasks waiting for the keyboard
are BLOCKED and use no CPU until IRQ1 wakes them. The idle task (pid 0) runs
`hlt` when nothing else is ready. Every second the scheduler computes CPU% per
task, and the dashboard plots it.

**Memory.** The PMM tracks 4 KB frames in a bitmap. Paging identity-maps the
first 4 MB (kernel, VGA). The heap lives at virtual `0x10000000`. When
`kmalloc` cannot find a free block, it takes frames from the PMM and maps them
there, so you can watch RAM usage rise in the dashboard. Any other address is
unmapped, so a bad pointer causes a page fault (`run crash`).

## Development stages

MiniOS was built in six stages. Each one builds and boots on its own, and
the commit history follows them. A Bangla explanation of every stage is in
[`docs/stages/`](docs/stages).

| Stage | Adds | Guide |
|---|---|---|
| 1 | Boot: Multiboot header, stack, jump to C, write to VGA memory | [STAGE1_BN](docs/stages/STAGE1_BN.md) |
| 2 | VGA driver, `kprintf`, PS/2 keyboard (polling) | [STAGE2_BN](docs/stages/STAGE2_BN.md) |
| 3 | GDT, IDT, PIC, CPU exceptions, PIT timer, interrupt-driven keyboard | [STAGE3_BN](docs/stages/STAGE3_BN.md) |
| 4 | Frame allocator, paging, `kmalloc`/`kfree` | [STAGE4_BN](docs/stages/STAGE4_BN.md) |
| 5 | Tasks, context switch, preemptive round-robin scheduler | [STAGE5_BN](docs/stages/STAGE5_BN.md) |
| 6 | Full shell, live OS dashboard, crash isolation | [STAGE6_BN](docs/stages/STAGE6_BN.md) |

## Limitations and future work

- All tasks run in ring 0 (kernel threads). There is no user mode or system-call boundary yet.
- No file system and no disk driver.
- The heap never gives physical frames back to the PMM when it shrinks.
- Single CPU only. The "lock" is disabling interrupts.

## Project layout

```
src/            kernel source (C + NASM)
iso/boot/grub/  GRUB menu config
prebuilt/       ready-made minios.iso and kernel.bin
docs/           Bangla guides (GUIDE_BN.md, stages/) and screenshots
Makefile        build rules
Dockerfile      build environment used by build.bat / build.sh
build.bat       build on Windows (Docker Desktop)
run.bat         run on Windows (QEMU)
```

## Screenshots

| Boot | Shell |
|---|---|
| ![](docs/screenshots/1-boot.png) | ![](docs/screenshots/2-help.png) |
| **ps and mem** | **Crash isolation** |
| ![](docs/screenshots/3-ps-mem.png) | ![](docs/screenshots/5-crash-isolation.png) |
| **Kernel panic (kernel-level fault)** | |
| ![](docs/screenshots/6-kernel-panic.png) | |
