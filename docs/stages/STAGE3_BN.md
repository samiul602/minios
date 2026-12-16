# Stage 3: GDT, IDT, Interrupts, Timer (বাংলা গাইড)

## ক) ফাইল কপি করে push করা

`stage3.zip` Downloads-এ extract করো, তারপর terminal-এ:
```
robocopy "%USERPROFILE%\Downloads\stage3\minios" "D:\Projects\minios" /E
cd D:\Projects\minios
git add .
git commit -m "Stage 3: GDT, IDT, PIC, PIT timer and interrupt-driven keyboard"
git push
```
(PowerShell-এ `%USERPROFILE%`-এর বদলে `$env:USERPROFILE`।)

`run.bat` চালিয়ে চেষ্টা করো: `help`, `uptime`, `wait`, আর শেষে `div0`। `div0` দিলে লাল **kernel panic** স্ক্রিন আসবে, এটাই হওয়ার কথা।

## খ) নতুন ফাইলগুলোর ব্যাখ্যা

| ফাইল | কাজ |
|---|---|
| `src/gdt.c` | **Global Descriptor Table।** Protected mode-এ CPU-র এটা লাগেই। আমরা "flat model" ব্যবহার করি: code আর data segment দুটোই 0 থেকে 4 GB, তাই segmentation কার্যত কিছুই করে না। আসল memory protection পরে paging দিয়ে হবে। Entry: 0 = null (বাধ্যতামূলক), `0x08` = kernel code, `0x10` = kernel data। |
| `src/interrupts.asm` | `gdt_flush` (lgdt দিয়ে GDT লোড করে, তারপর segment register আর far jump দিয়ে CS reload করে), `idt_load` (lidt)। আর প্রতিটা interrupt-এর ছোট **stub**: interrupt number push করে `common_stub`-এ যায়। `common_stub` সব register (`pusha` + segment) stack-এ রেখে C-এর `interrupt_dispatch(regs*)` call করে, তারপর register ফিরিয়ে আনে আর `iret` করে। কিছু exception CPU নিজেই error code push করে, বাকিগুলোতে আমরা একটা নকল 0 push করি, যেন stack-এর গঠন সবসময় একই থাকে। |
| `src/idt.h` | `regs_t` struct: stub stack-এ যে ক্রমে register রাখে, ঠিক সেই ক্রম। Stage 5-এ এটাই task-এর "saved state" হবে। |
| `src/idt.c` | **Interrupt Descriptor Table:** 256টা entry, প্রতিটায় handler-এর ঠিকানা। **PIC remap:** 8259 PIC শুরুতে IRQ 0–7 কে vector 8–15-এ পাঠায়, যেগুলো CPU exception-এর সাথে মিলে যায়। তাই ICW1–ICW4 command পাঠিয়ে IRQ-গুলোকে 32–47-এ সরাই। `interrupt_dispatch`: 0–31 হলে exception (panic), 32–47 হলে hardware IRQ। IRQ শেষে PIC-কে **EOI (End Of Interrupt)** পাঠাতে হয়, না হলে পরের interrupt আর আসবে না। |
| `src/timer.c` | **PIT (8253/8254):** input clock 1,193,182 Hz। Divisor = 1193182 / 100, তাই প্রতি সেকেন্ডে 100টা IRQ0, মানে প্রতি 10 ms-এ একটা **tick**। প্রতি tick-এ counter বাড়ে, প্রতি 10 tick-এ উপরের status bar আঁকা হয়। `timer_wait()` অপেক্ষার সময় `hlt` ব্যবহার করে, তাই CPU ঘুমায়। |
| `src/keyboard.c` | এখন **interrupt-driven**। Key চাপলে IRQ1 আসে, handler scancode পড়ে একটা **circular buffer**-এ রাখে। `kbd_getchar()` buffer খালি থাকলে `hlt` করে ঘুমায়। Stage 2-এর polling-এর মতো CPU আর নষ্ট হয় না। |
| `src/kernel.c` | ঠিক ক্রমে সব চালু করে: GDT → IDT → timer → keyboard → `sti` (interrupt চালু)। তারপর ছোট একটা command loop। |

## গ) ভিডিওতে বলার মতো মূল কথা

- **Interrupt কী?** হঠাৎ কোনো ঘটনা ঘটলে CPU-কে "যা করছ থামাও, এই function চালাও" বলা। তিন রকম: CPU exception (যেমন divide by zero), hardware IRQ (timer, keyboard), software interrupt (`int 0x80`, stage 5-এ লাগবে)।
- **প্রমাণ:** তুমি কিছু টাইপ না করলেও উপরের uptime বাড়তে থাকে। কারণ main code keyboard-এর জন্য অপেক্ষা করছে, কিন্তু timer interrupt নিজে নিজেই status bar আপডেট করছে।
- **`div0`:** CPU exception 0 দেয়, IDT আমাদের handler চালায়, handler kernel panic দেখায় (কোন instruction-এ হয়েছে, `eip` সহ)। Stage 6-এ এটা আরও ভালো হবে: শুধু দোষী task মারা যাবে, OS চলতে থাকবে।
