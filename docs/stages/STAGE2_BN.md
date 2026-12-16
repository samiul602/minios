# Stage 2: VGA driver + Keyboard (বাংলা গাইড)

## ক) ফাইল কপি করে push করা

1. `stage2.zip` তোমার **Downloads**-এ extract করো। ভেতরে `stage2\minios` folder পাবে (Windows অনেক সময় zip-এর নামে একটা folder বানায়, তাই path হবে `Downloads\stage2\minios`। না হলে path-টা সেই অনুযায়ী বদলে নিও)।
2. Terminal (PowerShell বা cmd) খোলো আর চালাও:

```
robocopy "%USERPROFILE%\Downloads\stage2\minios" "D:\Projects\minios" /E
```
PowerShell-এ `%USERPROFILE%`-এর বদলে `$env:USERPROFILE` লেখো। `robocopy` লুকানো ফাইলসহ সব কপি করে, পুরোনো ফাইল replace করে।

3. তারপর:
```
cd D:\Projects\minios
git status
git add .
git commit -m "Stage 2: VGA text driver, kprintf and PS/2 keyboard (polling)"
git push
```
`git status`-এ দেখবে কোন ফাইল নতুন (`src/vga.c`, `src/keyboard.c` ...) আর কোনটা বদলেছে (`kernel.c`, `README.md`, `prebuilt/minios.iso`)।

4. `run.bat` চালিয়ে দেখো: কিছু লিখে Enter দিলে kernel সেটা ফেরত দেখায়।

## খ) নতুন ফাইলগুলোর ব্যাখ্যা

| ফাইল | কাজ |
|---|---|
| `src/io.h` | Hardware-এর সাথে কথা বলার জন্য `inb`/`outb`। x86-এ keyboard, timer, VGA cursor এগুলো **I/O port** দিয়ে চলে, সাধারণ memory দিয়ে না। এগুলো inline assembly (`in`/`out` instruction)। |
| `src/vga.h`, `src/vga.c` | স্ক্রিন driver। `0xB8000`-এ 80×25 ঘর। এখানে আছে: রঙ (16টা), নতুন লাইন, স্ক্রিনের নিচে পৌঁছালে **scroll** (সব লাইন এক ধাপ উপরে কপি), আর **hardware cursor** (port `0x3D4`/`0x3D5`-এ cursor-এর position লিখে)। Row 0 status bar-এর জন্য রাখা। |
| `src/lib.h`, `src/lib.c` | Kernel-এ C library নেই, তাই নিজের `memset`, `strlen`, `strcmp` আর **`kprintf`** লিখেছি। `kprintf` `%d %u %x %s %c` আর width (`%5d`, `%-10s`) সাপোর্ট করে। `panic()` পুরো স্ক্রিন লাল করে CPU থামায়। |
| `src/keyboard.h`, `src/keyboard.c` | PS/2 keyboard। Port `0x64`-এর bit 0 বলে key আছে কিনা, port `0x60` থেকে **scancode** পড়ি। Scancode মানে কোন key চাপা হয়েছে তার নম্বর, ASCII না। Table দিয়ে ASCII বানাই। Shift, Caps Lock আর arrow key (`0xE0` prefix) সামলায়। Key ছাড়লে scancode + `0x80` আসে, সেটা উপেক্ষা করি। |
| `src/kernel.c` | Banner, `kprintf` test, 16টা রঙ দেখায়, তারপর একটা echo loop। |

## গ) Polling কী, আর কেন খারাপ (ভিডিওতে বলার মতো)

এই stage-এ `kbd_getchar()` একটা loop-এ বারবার জিজ্ঞেস করে "key এসেছে?"। একে **polling** বা busy-waiting বলে। CPU 100% ব্যস্ত থাকে, অথচ কোনো কাজ করছে না। Stage 3-এ আমরা **interrupt** যোগ করব: key চাপলে keyboard নিজেই CPU-কে খবর দেবে (IRQ1), তাই অপেক্ষার সময় CPU অন্য কাজ করতে বা ঘুমাতে পারবে। Polling থেকে interrupt-এ যাওয়াটা OS-এর একটা মূল ধারণা।
