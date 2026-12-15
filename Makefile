# MiniOS Makefile
#   make        -> build/kernel.bin and build/minios.iso
#   make run    -> boot the ISO in QEMU
CC      = gcc
AS      = nasm
LD      = ld
CFLAGS  = -m32 -std=gnu99 -ffreestanding -fno-pie -fno-pic -fno-stack-protector \
          -fno-builtin -nostdlib -mgeneral-regs-only -O2 -Wall -Wextra -g
ASFLAGS = -f elf32
LDFLAGS = -m elf_i386 -T src/linker.ld -nostdlib -z noexecstack

C_SRC   = $(wildcard src/*.c)
ASM_SRC = $(wildcard src/*.asm)
OBJ     = $(patsubst src/%.c,build/%.o,$(C_SRC)) $(patsubst src/%.asm,build/%.asm.o,$(ASM_SRC))

all: build/minios.iso

build/%.o: src/%.c $(wildcard src/*.h) | build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.asm.o: src/%.asm | build
	$(AS) $(ASFLAGS) $< -o $@

build/kernel.bin: $(OBJ) src/linker.ld
	$(LD) $(LDFLAGS) -o $@ $(OBJ)

build/minios.iso: build/kernel.bin iso/boot/grub/grub.cfg
	mkdir -p build/isodir/boot/grub
	cp build/kernel.bin build/isodir/boot/kernel.bin
	cp iso/boot/grub/grub.cfg build/isodir/boot/grub/grub.cfg
	grub-mkrescue -o $@ build/isodir 2>/dev/null

build:
	mkdir -p build

run: build/minios.iso
	qemu-system-i386 -cdrom build/minios.iso -m 64M

clean:
	rm -rf build

.PHONY: all run clean
