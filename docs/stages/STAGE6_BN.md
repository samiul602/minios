# Stage 6: Shell, Live Dashboard, Crash Isolation (বাংলা গাইড)

এটা MiniOS-এর **unique** অংশ। এই stage-এর পর kernel সম্পূর্ণ।

## ক) ফাইল কপি করে push করা

`stage6.zip` Downloads-এ extract করো, তারপর:
```
robocopy "%USERPROFILE%\Downloads\stage6\minios" "D:\Projects\minios" /E
cd D:\Projects\minios
git add .
git commit -m "Stage 6: full shell, live OS dashboard and crash isolation"
git push
```
(PowerShell-এ `%USERPROFILE%`-এর বদলে `$env:USERPROFILE`।)

`run.bat` দিয়ে চালিয়ে চেষ্টা করো:
1. `help`
2. `run counter`, `run crash`, `run divzero`, `ps`। দেখবে crash আর divzero মারা গেছে, কিন্তু OS চলছে।
3. `dashboard`, তারপর ভেতরে `s`, `p`, `m`, `x`, `-`, `+`, `k` চাপো। বের হতে `q`।
4. ↑ (up arrow) চাপলে আগের command ফিরে আসে।

## খ) নতুন ও বদলানো ফাইল

| ফাইল | কাজ |
|---|---|
| `src/shell.c`, `shell.h` | **পূর্ণ shell।** Stage 5-এর ছোট command loop এখন আলাদা ফাইলে, আর অনেক উন্নত: command table (নাম আর function-এর জোড়া), ↑/↓ **history** (শেষ 8টা command), রঙিন output। Command: `help clear ps mem run kill dashboard/top quantum sleep uptime echo about reboot halt`। এখানেই **status bar task**-ও আছে, যেটা এখন heap আর RAM-ও দেখায়। `reboot` keyboard controller-এ `0xFE` পাঠায় (CPU reset), `halt` QEMU-কে বন্ধ করার port `0x604`-এ লেখে। |
| `src/dashboard.c` | **Live OS Dashboard** (নিচে বিস্তারিত)। |
| `src/idt.c` | **Crash isolation।** Exception হলে এখন দেখি কোন task চলছিল। সাধারণ task হলে শুধু সেটাকে ZOMBIE করে অন্য task-এ switch করি (`task_kill_current`)। শুধু idle task (মানে kernel নিজে) crash করলে panic। Linux-এ "Segmentation fault" দিয়ে একটা program মারা যায় কিন্তু OS চলতে থাকে, এটাও ঠিক তেমন। |
| `src/lib.c`, `lib.h` | **Kernel event log:** শেষ কয়েকটা ঘটনা (যেমন "task 9 killed") একটা ছোট ring buffer-এ রাখে, dashboard সেটা দেখায়। Dashboard খোলা থাকলে crash message console-এ না লিখে শুধু log-এ রাখে, যেন dashboard-এর স্ক্রিন নষ্ট না হয়। |
| `src/programs.c` | দুটো নতুন program: `crash` (map না করা `0xDEADB000`-এ লেখে, ফলে page fault) আর `divzero` (শূন্য দিয়ে ভাগ)। |
| `src/kernel.c` | এখন শুধু init করে, `shell_main` আর `statusbar_main` task চালু করে, তারপর idle হয়ে যায়। |

## গ) Live Dashboard কীভাবে কাজ করে

Dashboard আসলে shell task-এর ভেতরে চলা একটা loop:
1. `draw()`: পুরো স্ক্রিন আঁকে, সরাসরি VGA memory-তে (`vga_put_at`)।
2. `task_sleep(200)`: 200 ms ঘুমায়। তাই প্রতি সেকেন্ডে 5 বার refresh হয়, আর ঘুমানোর সময় অন্য task চলে।
3. `kbd_poll()`: key চাপা হয়েছে কিনা দেখে, কিন্তু block হয় না। এখান থেকে task চালু/kill করা আর time slice বদলানো হয়।

স্ক্রিনে যা থাকে:
- **উপরের লাইন:** uptime, মোট tick, মোট **context switch**, আর বর্তমান time slice।
- **Process table:** প্রতিটা task-এর state (রঙে: সবুজ RUNNING, হলুদ READY, নীল SLEEP, বেগুনি BLOCKED), CPU% আর তার bar, কতবার schedule হয়েছে, আর progress।
- **CPU LOAD graph:** গত 60 সেকেন্ডের CPU ব্যবহার। Scheduler প্রতি সেকেন্ডে `100 − idle%` হিসাব করে `sched_cpu_history[60]` ring buffer-এ রাখে। Bar-এর রঙ: সবুজ (কম), হলুদ (মাঝারি), লাল (>75%)। CP437 block character (`0xDB` পূর্ণ, `0xDC` অর্ধেক) দিয়ে আঁকা, তাই প্রতি ঘরে দুই ধাপ উচ্চতা দেখানো যায়।
- **RAM bar:** PMM-এর ব্যবহৃত frame। **HEAP bar:** `kmalloc`-এর ব্যবহৃত byte, block সংখ্যা।
- **লাল লাইন:** সর্বশেষ kernel event, যেমন crash।

**কেন এটা unique:** বেশিরভাগ hobby OS শুধু command চালায়। এখানে OS-এর ভেতরের অবস্থা (scheduler, memory manager, exception handler) **চলমান অবস্থায় চোখে দেখা যায়**, আর সাথে সাথে পরীক্ষাও করা যায়। যেমন `-` চাপলে switch সংখ্যা দ্রুত বাড়ে, `s` চাপলে CPU ভাগ হয়, `m` চাপলে RAM ওঠানামা করে, আর `x` চাপলে একটা task মারা যায় কিন্তু সব চলতে থাকে।

## ঘ) ভিডিওতে দেখানোর মতো demo ক্রম

1. `dashboard` খোলো। শুধু idle, CPU প্রায় 0%, graph সবুজ।
2. `s`: একটা spinner 100% নেয়, graph লাল হয়ে যায়।
3. `p`: spinner আর primes 50/50 ভাগ পায়। এটাই **round robin**।
4. `-` কয়েকবার: time slice 10 ms হয়, ctx-switches দ্রুত বাড়ে।
5. `m`: memhog চালু হয়, RAM আর HEAP bar ওঠানামা করে। এখানে **paging + PMM + heap** একসাথে কাজ করছে।
6. `x`: crash task page fault খেয়ে মারা যায়, লাল লাইনে দেখায়, কিন্তু বাকি সব চলতে থাকে। এটাই **fault isolation**।
7. `k` কয়েকবার দিয়ে task বন্ধ করো, CPU আবার নামে। `q` দিয়ে বের হও, তারপর `ps`।

পরের ধাপ (Stage 7): পূর্ণ README, screenshot আর docs। কোডে আর কোনো পরিবর্তন নেই।
