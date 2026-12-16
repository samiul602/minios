# Stage 4: Memory Management (বাংলা গাইড)

## ক) ফাইল কপি করে push করা

`stage4.zip` Downloads-এ extract করো, তারপর:
```
robocopy "%USERPROFILE%\Downloads\stage4\minios" "D:\Projects\minios" /E
cd D:\Projects\minios
git add .
git commit -m "Stage 4: physical frame allocator, paging and kmalloc heap"
git push
```
(PowerShell-এ `%USERPROFILE%`-এর বদলে `$env:USERPROFILE`।)

`run.bat` দিয়ে চালিয়ে এই ক্রমে চেষ্টা করো: `mem`, `alloc 500`, `alloc 300`, `mem`, `free`, `heaptest`, শেষে `pagefault`।

## খ) নতুন ফাইলগুলোর ব্যাখ্যা

| ফাইল | কাজ |
|---|---|
| `src/multiboot.h` | GRUB যে তথ্য দেয় তার struct। `mem_upper` = 1 MB-এর উপরে কত KB RAM আছে। এটা দেখেই জানি কম্পিউটারে কতটা memory আছে। |
| `src/memory.h` | তিনটা অংশের ঘোষণা: PMM, paging, heap। |
| `src/pmm.c` | **Physical Memory Manager।** RAM-কে 4 KB-এর **frame**-এ ভাগ করি। প্রতিটা frame-এর জন্য **একটা bit** (1 = ব্যবহৃত, 0 = খালি)। 128 MB-এর জন্য মাত্র 4 KB bitmap লাগে। প্রথম 4 MB (BIOS, VGA, আমাদের kernel) সবসময় "ব্যবহৃত" ধরা থাকে। `pmm_alloc_frame()` প্রথম 0 bit খুঁজে 1 করে আর তার ঠিকানা দেয়। পুরো 32 bit-এর word ভর্তি হলে (`0xFFFFFFFF`) সেটা এক লাফে পার হয়ে যায়, তাই খোঁজা দ্রুত। |
| `src/paging.c` | **Virtual memory।** 32-bit ঠিকানা তিন ভাগে ভাঙে: 10 bit page directory index, 10 bit page table index, 12 bit offset। CPU-র **MMU** প্রতিটা memory access-এ এই টেবিল দেখে আসল physical ঠিকানা বের করে। **CR3** register-এ page directory-র ঠিকানা দিই, **CR0-এর bit 31** চালু করলে paging শুরু হয়। আমাদের ম্যাপ: 0–4 MB **identity mapped** (virtual = physical, যেন kernel আর VGA আগের মতো চলে), আর `0x10000000` (256 MB) থেকে heap, যেটা দরকার মতো map হয়। বাকি সব ঠিকানা map করা নেই, তাই সেখানে হাত দিলে **page fault**। নতুন page map করার পর `invlpg` দিয়ে **TLB** (CPU-র ঠিকানা cache) পরিষ্কার করি। |
| `src/heap.c` | **`kmalloc`/`kfree`।** Heap হলো block-এর একটা linked list। প্রতিটা block-এর শুরুতে একটা header থাকে (size, free কিনা, next, আর ভুল ধরার জন্য একটা magic number)। **First fit:** প্রথম যে খালি block যথেষ্ট বড়, সেটা নিই। **Split:** block অনেক বড় হলে দুই ভাগ করি। **Coalesce:** free করার সময় পাশাপাশি দুটো খালি block জুড়ে একটা বানাই, যেন memory টুকরো টুকরো (fragmentation) না হয়। **Grow:** কোনো block-এ জায়গা না হলে PMM থেকে নতুন frame নিয়ে paging দিয়ে heap-এর শেষে map করি। |
| `src/kernel.c` | Memory চালু করে (PMM → paging → heap), আর নতুন command: `mem`, `alloc`, `free`, `heaptest`, `pagefault`। |

## গ) Screenshot-এ কী দেখা যাচ্ছে (ভিডিওর জন্য)

- শুরুতে heap 64 KB। `alloc 500` দিলে heap বড় হয় আর physical frame-এর ব্যবহার বাড়ে। এটাই "grow on demand": PMM frame দেয়, paging সেটা map করে।
- প্রথম block-এর ঠিকানা `0x10000010`। এটা **virtual** ঠিকানা (256 MB), অথচ আমাদের মেশিনে আছে মাত্র 64 MB RAM। Paging-এর কারণেই এটা সম্ভব।
- `heaptest`: `b` free করার পর `kmalloc(500)` ঠিক `b`-এর ফাঁকা জায়গায় বসে (first fit)। সব free করলে একটাই free block থাকে (coalescing)।
- `pagefault`: map না করা ঠিকানা `0xDEADB000`-এ লিখলে CPU exception 14 দেয়। **CR2** register-এ সেই ভুল ঠিকানাটা থাকে, panic স্ক্রিনে সেটাই দেখাচ্ছে। `err 0x2` মানে "page present ছিল না, আর এটা ছিল write"।
- এখনো যেকোনো exception হলেই পুরো kernel panic করে। Stage 6-এ এটা বদলাবে: শুধু দোষী task মারা যাবে।
