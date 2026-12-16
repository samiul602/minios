# MiniOS — বাংলা গাইড

এই গাইডে আছে: Windows-এ কীভাবে MiniOS চালাবে, কীভাবে নিজে build করবে, কীভাবে GitHub-এ upload করবে, আর প্রতিটা ফাইল কী কাজ করে।

---

## ১. প্রজেক্টটা আসলে কী?

MiniOS একটা ছোট **operating system kernel**, যেটা আমরা একদম শূন্য থেকে C আর assembly দিয়ে লিখেছি। Windows বা Linux-এর উপরে চলা কোনো সাধারণ প্রোগ্রাম না, এটা নিজেই সরাসরি (virtual) হার্ডওয়্যারের উপর boot হয়। আমরা এটাকে **QEMU** নামের একটা emulator-এ চালাই, যেটা একটা নকল কম্পিউটারের মতো কাজ করে।

Kernel-এ যা আছে:

- **Boot**: GRUB আমাদের kernel লোড করে, তারপর `boot.asm` stack বানিয়ে C কোডে যায়।
- **Interrupts**: GDT, IDT, PIC। Timer আর keyboard interrupt দিয়ে চলে।
- **Memory**: physical frame allocator (bitmap), paging (virtual memory), আর `kmalloc/kfree` heap।
- **Multitasking**: একসাথে অনেক task চলে। Timer প্রতি 10 ms-এ interrupt দেয়, আর scheduler **round robin** নিয়মে CPU এক task থেকে আরেক task-এ দেয় (preemptive)।
- **Shell**: `help`, `ps`, `mem`, `run`, `kill`, ইত্যাদি কমান্ড।
- **Unique feature, Live OS Dashboard**: `dashboard` কমান্ড দিলে পুরো স্ক্রিনে live দেখা যায় কোন task কতটুকু CPU নিচ্ছে, গত 60 সেকেন্ডের CPU load-এর গ্রাফ, RAM আর heap কতটুকু ব্যবহার হচ্ছে, আর কোন task crash করেছে। Dashboard-এর ভেতর থেকেই নতুন task চালানো, task kill করা, আর scheduler-এর time slice বদলানো যায়, এবং সাথে সাথে তার ফল দেখা যায়।
- **Fault isolation**: কোনো task ভুল memory access করলে (page fault) বা শূন্য দিয়ে ভাগ করলে, kernel শুধু সেই task-টাকে মেরে ফেলে, পুরো OS চলতে থাকে।

---

## ২. দ্রুত চালিয়ে দেখো (build ছাড়াই)

1. QEMU install করো: <https://qemu.weilnetz.de/w64/> থেকে সবচেয়ে নতুন `qemu-w64-setup-....exe` নামাও, তারপর install করো। Folder যেটা দেয় (`C:\Program Files\qemu`) সেটাই রেখে দিও।
2. zip ফাইলটা extract করো।
3. `minios` folder-এর ভেতরে **`run.bat`**-এ double-click করো।

একটা QEMU window খুলবে আর MiniOS boot হবে। `prebuilt\minios.iso` আগে থেকেই তৈরি করা আছে, তাই এখনই চালানো যাবে।

> QEMU window-এ ক্লিক করলে mouse আটকে যেতে পারে। ছাড়াতে **Ctrl + Alt + G** চাপো।

---

## ৩. নিজে build করো (ঐচ্ছিক)

শুধু চালানোর জন্য Docker লাগে না, `run.bat` আগে থেকে তৈরি ISO চালায়। প্রতিবার push করলে GitHub নিজেও build করে: repo-র **Actions** tab-এ যাও, শেষ run খোলো, তারপর **Artifacts** থেকে `minios-iso` নামাও।

নিজের কম্পিউটারে compile করতে চাইলে **Docker Desktop** install করো (<https://www.docker.com/products/docker-desktop/>), সেটা চালু করো, তারপর `build.bat`-এ double-click দাও। এতে `build\minios.iso` তৈরি হবে, আর তখন থেকে `run.bat` সেটাই চালাবে।

---

## ৪. ধাপে ধাপে ব্যাখ্যা

প্রজেক্টটা ৬টা stage-এ বানানো হয়েছে, আর প্রতিটার বাংলা ব্যাখ্যা `docs/stages/` folder-এ আছে:

- `STAGE1_BN.md`: Boot
- `STAGE2_BN.md`: VGA + keyboard (polling)
- `STAGE3_BN.md`: GDT, IDT, interrupt, timer
- `STAGE4_BN.md`: Memory (PMM, paging, heap)
- `STAGE5_BN.md`: Multitasking + scheduler
- `STAGE6_BN.md`: Shell, live dashboard, crash isolation

---

## ৫. কোন ফাইল কী করে

| ফাইল | কাজ |
|---|---|
| `src/boot.asm` | Multiboot header (GRUB যেন চিনতে পারে), stack তৈরি, `kernel_main` call |
| `src/kernel.c` | সব কিছু ঠিক ক্রমে চালু করে, তারপর নিজে **idle task** হয়ে যায় (`hlt`) |
| `src/gdt.c` | Global Descriptor Table। flat memory model: code আর data segment দুটোই 0 থেকে 4 GB |
| `src/interrupts.asm` | প্রতিটা interrupt-এর ছোট stub। সব register stack-এ save করে C-কে call করে। **Context switch এখানেই হয়:** C যদি অন্য task-এর stack pointer ফেরত দেয়, `mov esp, eax` করে সেই task-এ চলে যায় |
| `src/idt.c` | IDT বানায়, PIC remap করে (IRQ 0–15 কে vector 32–47 এ সরায়), exception হলে task kill বা kernel panic |
| `src/timer.c` | PIT-কে প্রতি সেকেন্ডে 100 বার interrupt দিতে সেট করে। প্রতি tick-এ scheduler ডাকে |
| `src/keyboard.c` | Scancode থেকে ASCII, buffer। Input না থাকলে task **BLOCKED** হয়ে ঘুমায়, key এলে interrupt তাকে জাগায় |
| `src/vga.c` | স্ক্রিনে লেখা: `0xB8000` memory-তে সরাসরি character আর color লিখি |
| `src/pmm.c` | Physical memory: প্রতিটা 4 KB frame-এর জন্য একটা bit (1 = used, 0 = free) |
| `src/paging.c` | Virtual memory: page directory আর page table, CR3 load, CR0-এর PG bit চালু |
| `src/heap.c` | `kmalloc`/`kfree`: first-fit, বড় block ভাগ করা (split), পাশাপাশি free block জোড়া দেওয়া (coalesce), দরকার হলে নতুন page map করে heap বাড়ানো |
| `src/task.c` | Task table, task তৈরি (নকল interrupt frame বানিয়ে), **round robin scheduler**, sleep, kill, প্রতি সেকেন্ডে CPU% হিসাব |
| `src/shell.c` | Command line আর উপরের নীল status bar (এটাও একটা আলাদা task) |
| `src/dashboard.c` | **Live OS Dashboard** |
| `src/programs.c` | Demo program: `counter`, `spinner`, `primes`, `memhog`, `crash`, `divzero` |
| `src/lib.c` | আমাদের নিজের `printf`, `strcmp`, `memset` (kernel-এ কোনো C library থাকে না!) |

---

## ৬. Demo করার ক্রম (ভিডিওর জন্য)

1. Boot screen দেখাও: প্রতিটা `[ OK ]` লাইন একটা subsystem।
2. `help`, তারপর `run` (program list)।
3. `run counter`, `run spinner`, `run primes`, `run memhog`, তারপর `ps`। দেখাও spinner আর primes দুটোই প্রায় 50% CPU পাচ্ছে (round robin-এ সমান ভাগ), আর counter প্রায় 0% (বেশিরভাগ সময় ঘুমায়)।
4. `mem`: frame, page, heap।
5. **`dashboard`**:
   - `s` চাপো, আরেকটা spinner যোগ হবে। CPU তিন ভাগ হয়ে যাবে।
   - `-` কয়েকবার চাপো, time slice 50 ms থেকে 10 ms হবে, উপরে **ctx-switches** অনেক দ্রুত বাড়বে।
   - `m` (memhog) চাপো, RAM আর HEAP bar ওঠানামা করবে।
   - `x` (crash) চাপো, লাল লেখায় দেখাবে task page fault-এ মারা গেছে, কিন্তু OS চলছে।
   - `k` চাপলে সর্বশেষ task kill হবে। `q` দিয়ে বের হও।
6. `quantum 5` দিয়ে আবার আগের মতো করো, `halt`।

---

## ৭. Teacher প্রশ্ন করতে পারে এমন বিষয়

- **Context switch কীভাবে হয়?** Interrupt আসলে stub সব register task-এর নিজের stack-এ রাখে। Scheduler অন্য task-এর saved stack pointer ফেরত দেয়, stub সেটা ESP-তে বসিয়ে register pop করে `iret` করে। তাই CPU অন্য task চালাতে শুরু করে।
- **নতুন task প্রথমবার কীভাবে চলে?** তার stack-এ একটা নকল interrupt frame বানাই (EIP = function-এর ঠিকানা, EFLAGS-এ interrupt চালু)। Scheduler প্রথমবার তাকে বাছলে `iret` সরাসরি সেই function-এ যায়।
- **Preemptive কেন?** Task নিজে CPU না ছাড়লেও timer interrupt time slice শেষে জোর করে CPU কেড়ে নেয়।
- **CPU% কীভাবে মাপা হয়?** প্রতি tick-এ যে task চলছিল তার counter বাড়ে। প্রতি সেকেন্ডে (100 tick) পার্থক্য থেকে শতাংশ বের করি। Idle task-এর বাইরের সময়টাই CPU load।
- **Page fault হলে কী হয়?** অজানা address (যেমন `0xDEADB000`) map করা নেই, তাই CPU exception 14 দেয়, CR2 register-এ ভুল address থাকে। Kernel সেই task-কে ZOMBIE করে অন্য task চালায়।
- **সীমাবদ্ধতা:** সব task kernel mode (ring 0)-এ চলে, user mode নেই। File system নেই। Heap ছোট হলে physical frame ফেরত দেয় না। এগুলো ভবিষ্যতের কাজ হিসেবে বলা যায়।
