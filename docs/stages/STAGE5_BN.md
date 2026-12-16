# Stage 5: Multitasking + Scheduler (বাংলা গাইড)

## ক) ফাইল কপি করে push করা

`stage5.zip` Downloads-এ extract করো, তারপর:
```
robocopy "%USERPROFILE%\Downloads\stage5\minios" "D:\Projects\minios" /E
cd D:\Projects\minios
git add .
git commit -m "Stage 5: multitasking with preemptive round-robin scheduler"
git push
```
(PowerShell-এ `%USERPROFILE%`-এর বদলে `$env:USERPROFILE`।)

`run.bat` দিয়ে চালিয়ে এই ক্রমে চেষ্টা করো: `run`, `run spinner`, `run primes`, `run counter`, `run memhog`, `ps`, `quantum 1`, `kill 3`, `ps`, `mem`।

## খ) নতুন ও বদলানো ফাইল

| ফাইল | কাজ |
|---|---|
| `src/task.h` | **Task (process) struct:** pid, নাম, state, saved register-এর pointer, নিজস্ব stack, CPU-র হিসাব। State পাঁচ রকম: **READY** (চলতে পারে, পালার অপেক্ষায়), **RUNNING** (এখন CPU-তে), **SLEEP** (নির্দিষ্ট সময় পর্যন্ত ঘুমাচ্ছে), **BLOCKED** (keyboard input-এর অপেক্ষায়), **ZOMBIE** (শেষ হয়েছে, memory শিগগির ফেরত যাবে)। |
| `src/task.c` | পুরো multitasking এখানে (নিচে বিস্তারিত)। |
| `src/programs.c`, `programs.h` | Demo program, প্রতিটা আলাদা task হিসেবে চলে: `counter` (বেশিরভাগ সময় ঘুমায়), `spinner` ও `primes` (CPU-bound, কখনো CPU ছাড়ে না), `memhog` (memory নেয় আর ছাড়ে)। |
| `src/timer.c` | প্রতিটা tick-এ এখন `scheduler_tick()` ডাকে। |
| `src/keyboard.c` | Input না থাকলে task-কে **BLOCKED** করে। Key আসলে IRQ1 handler তাকে আবার READY করে। |
| `src/idt.c` | `int 0x80` এখন `schedule()` ডাকে: task স্বেচ্ছায় CPU ছেড়ে দেয় (yield)। |
| `src/kernel.c` | দুটো task চালু করে (`shell` আর `statusbar`), তারপর নিজেই **task 0 = idle** হয়ে যায়। |

## গ) Multitasking কীভাবে কাজ করে (ভিডিওর মূল অংশ)

**1. Context switch: পুরো চালাকি এক লাইনে।**
Stage 3-এর `common_stub` interrupt-এর সময় সব register task-এর **নিজের stack-এ** রাখে, তারপর `interrupt_dispatch(regs*)` call করে, তারপর `mov esp, eax` করে register ফিরিয়ে আনে আর `iret` করে। Scheduler যদি **অন্য task-এর** saved `regs*` ফেরত দেয়, তাহলে `esp` সেই task-এর stack-এ চলে যায়, register-গুলো সেই task-এর আসে, আর `iret` সেই task যেখানে থেমেছিল সেখানে ফিরে যায়। Context switch-এর জন্য আলাদা কোনো assembly লাগেনি!

**2. নতুন task কীভাবে প্রথমবার শুরু হয়?**
`task_create()` 8 KB stack `kmalloc` করে, আর তার উপরে একটা **নকল interrupt frame** বানায়, যেন task-টা ঠিক শুরুর আগে interrupt খেয়েছিল: `EIP` = program-এর function, `CS` = 0x08, `EFLAGS` = 0x202 (interrupt চালু)। প্রথমবার scheduler তাকে বাছলে `iret` সরাসরি function-এ যায়। Function `return` করলে `task_exit()`-এ যায়, কারণ return address হিসেবে সেটাই stack-এ রাখা আছে।

**3. Round robin + preemption।**
Timer প্রতি 10 ms-এ একটা tick দেয়। চলমান task-এর `slice_left` কমে। শূন্য হলে (default 5 tick = 50 ms) scheduler task table-এ **পরের READY task** বাছে, শেষে গেলে আবার শুরু থেকে। Task নিজে CPU না ছাড়লেও (যেমন `spinner`-এর অসীম loop) timer জোর করে CPU কেড়ে নেয়। একেই **preemptive** বলে। তাই screenshot-এ spinner আর primes দুটোই ঠিক **50%** করে CPU পাচ্ছে।

**4. Sleep আর Block।**
`task_sleep(ms)` task-কে SLEEP করে `wake_tick` সেট করে, তারপর `int 0x80`। Scheduler প্রতিবার দেখে কার জাগার সময় হয়েছে। `counter` বেশিরভাগ সময় ঘুমায়, তাই তার CPU প্রায় 0%। Shell keyboard-এর জন্য **BLOCKED** থাকে, তাই তুমি যতক্ষণ ভাবছ ততক্ষণ সে কোনো CPU নেয় না।

**5. Idle task।**
কেউ READY না থাকলে task 0 চলে, যে শুধু `hlt` করে। CPU load = 100% − idle-এর CPU%।

**6. CPU% কীভাবে মাপা হয়।**
প্রতি tick-এ চলমান task-এর `cpu_ticks` বাড়ে। প্রতি সেকেন্ডে আগের মানের সাথে পার্থক্য নিয়ে শতাংশ বের করি।

**7. Time slice বদলালে কী হয়।**
`quantum 1` দিলে slice 10 ms হয়, context switch অনেক বেশি হয় (status bar-এর `switches` দ্রুত বাড়ে)। Slice ছোট হলে response ভালো হয়, কিন্তু switch-এর overhead বাড়ে। এটা scheduling-এর একটা classic tradeoff।

**8. Race condition আর "lock"।**
একাধিক task আর interrupt একই data (heap, task table) ধরতে পারে। আমাদের একটাই CPU, তাই `irq_save()` দিয়ে interrupt বন্ধ করলেই scheduler মাঝপথে switch করতে পারে না। এটাই আমাদের সহজ lock (`io.h`)।
