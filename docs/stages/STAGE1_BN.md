# Stage 1: Boot (বাংলা গাইড)

## ক) GitHub Desktop দিয়ে repo বানানো আর push করা

1. GitHub Desktop install করো: <https://desktop.github.com/>। খুলে **Sign in to GitHub.com** দিয়ে নিজের account-এ ঢোকো।
2. **File → New repository**:
   - Name: `minios`
   - Local path: যেমন `C:\Users\<তোমার নাম>\Documents\GitHub`
   - "Initialize this repository with a README" টিক দিও **না** (README আমাদের কাছেই আছে)
   - **Create repository** চাপো।
3. `stage1.zip` extract করো। ভেতরের `minios` folder-এর **ভেতরের সব কিছু** কপি করে নতুন repo folder-এ (`Documents\GitHub\minios`) পেস্ট করো।
   - `.github`, `.gitattributes`, `.gitignore` লুকানো থাকতে পারে। File Explorer-এ **View → Show → Hidden items** চালু করো।
4. GitHub Desktop-এ বাম পাশে সব ফাইল দেখাবে। নিচে Summary-তে লেখো: `Stage 1: boot with GRUB and write to VGA memory`। তারপর **Commit to main**।
5. উপরে **Publish repository** চাপো। Teacher যেন দেখতে পারে, তাই "Keep this code private"-এর টিক **তুলে দাও**। তারপর Publish।

পরের stage-গুলোতে শুধু নতুন ফাইলগুলো একই folder-এ কপি করবে (পুরোনো ফাইল replace হবে), commit করবে, তারপর **Push origin** চাপবে।

**git command line দিয়ে (ঐচ্ছিক):** github.com-এ খালি `minios` repo বানাও, তারপর folder-এর ভেতরে:
```
git init
git add .
git commit -m "Stage 1: boot with GRUB and write to VGA memory"
git branch -M main
git remote add origin https://github.com/<username>/minios.git
git push -u origin main
```

## খ) এই stage নিজে চলে কি?

হ্যাঁ। প্রতিটা stage নিজেই build হয় আর চলে। Stage 1-এ `kernel.c` একটা ছোট আলাদা version: শুধু স্ক্রিনে লেখা দেখায়, তারপর CPU থামিয়ে দেয়। পরের stage-গুলোতে এই ফাইলটা বড় হয়ে আসল kernel হবে।

চালাতে: `run.bat`। Push করার পর GitHub নিজেও build করবে (repo-র **Actions** tab-এ সবুজ টিক দেখাবে)।

## গ) ফাইলগুলোর ব্যাখ্যা

| ফাইল | কাজ |
|---|---|
| `src/boot.asm` | Kernel-এর একদম প্রথম কোড। শুরুতে **Multiboot header** (magic number `0x1BADB002` + flags + checksum) থাকে, এটা দেখে GRUB বুঝে যে এটা একটা kernel। GRUB যখন `_start`-এ jump করে, CPU তখন 32-bit protected mode-এ থাকে, কিন্তু **stack নেই**। তাই প্রথমে 16 KB stack বানাই (`mov esp, stack_top`), তারপর GRUB-এর দেওয়া দুটো মান (EAX-এ magic, EBX-এ memory info) stack-এ push করে `kernel_main` call করি। |
| `src/linker.ld` | Linker-কে বলে kernel memory-র কোথায় বসবে: **1 MB (0x100000)** ঠিকানায়, কারণ এর নিচে BIOS আর VGA memory থাকে। Multiboot header সবার আগে রাখে, যেন GRUB প্রথম 8 KB-এর মধ্যে খুঁজে পায়। |
| `src/kernel.c` | প্রথম C কোড। আমাদের কোনো C library নেই (printf নেই!), তাই সরাসরি **VGA text memory `0xB8000`**-এ লিখি। স্ক্রিন 80×25 ঘর, প্রতিটা ঘর 2 byte: একটা অক্ষর আর একটা রঙ। তারপর `cli; hlt` দিয়ে CPU থামাই। |
| `iso/boot/grub/grub.cfg` | GRUB menu: `multiboot /boot/kernel.bin` মানে Multiboot নিয়মে আমাদের kernel লোড করো। |
| `Makefile` | Build-এর নিয়ম: `nasm` দিয়ে assembly, `gcc -m32 -ffreestanding` দিয়ে C (freestanding মানে OS বা library ছাড়া), `ld` দিয়ে জোড়া লাগানো, শেষে `grub-mkrescue` দিয়ে bootable ISO। |
| `Dockerfile`, `build.bat`, `build.sh` | Windows-এ Linux tool ছাড়াই build করার জন্য Docker container। |
| `run.bat` | QEMU দিয়ে ISO চালায়। |
| `.github/workflows/build.yml` | প্রতিবার push করলে GitHub নিজে build করে। |
| `prebuilt/minios.iso` | আগে থেকে build করা ISO, Docker ছাড়াই চালানোর জন্য। |

## ঘ) Boot-এর পুরো ক্রম (ভিডিওতে বলার জন্য)

BIOS → GRUB (ISO থেকে) → Multiboot header খুঁজে kernel-কে 1 MB-এ লোড → `_start` (boot.asm) → stack তৈরি → `kernel_main` (C) → VGA memory-তে লেখা → `hlt`।
