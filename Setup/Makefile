# CCORE Setup : builds setup.img, an installer disk. Booting it starts CCORE normally,
# then the Setup wizard asks for account, date/time and personalization and installs CCORE onto the disk.
ROOT := ../CCORE-X86
CC := gcc
AS := nasm
LD := ld
OBJCOPY := objcopy
CFLAGS := -m32 -ffreestanding -fno-pie -fno-stack-protector -nostdlib -Os -Wall -Wextra -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns -mno-sse -mno-mmx -march=i486 -I$(ROOT)/System -DSETUP_BUILD
LDFLAGS := -m elf_i386 -T $(ROOT)/linker.ld -nostdlib -z noexecstack --no-warn-rwx-segments
SYS := DWM gfx3d cmd av recovery taskman drvman
DRV := ata keyboard mouse rtc vga pci speaker
APPS := calc cver filemgr notepad paint settings clock hexview disktool
GAMES := minesweeper reversi
THIRD := $(basename $(notdir $(wildcard $(ROOT)/Apps/Third-party/*.c)))
OBJS := build/Kernel.o build/Setup.o $(addprefix build/,$(addsuffix .o,$(SYS) $(DRV) $(APPS) $(GAMES) $(THIRD)))

all: setup.img

build:
	@mkdir -p build

# the normal CCORE system is built first; it is the payload Setup installs
$(ROOT)/build/boot.bin $(ROOT)/build/kernel.bin: $(shell find $(ROOT)/System $(ROOT)/Apps -type f)
	$(MAKE) -C $(ROOT) build/boot.bin build/kernel.bin

build/Kernel.o: $(ROOT)/System/Kernel.asm | build
	$(AS) -f elf32 $< -o $@
build/Setup.o: Setup.c $(ROOT)/System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/%.o: $(ROOT)/System/%.c $(ROOT)/System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/%.o: $(ROOT)/System/Drivers/%.c $(ROOT)/System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/%.o: $(ROOT)/Apps/%.c $(ROOT)/System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/%.o: $(ROOT)/Apps/games/%.c $(ROOT)/System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/%.o: $(ROOT)/Apps/Third-party/%.c $(ROOT)/System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@
build/setup.elf: $(OBJS)
	$(LD) $(LDFLAGS) $(OBJS) -o $@
build/setup.bin: build/setup.elf
	$(OBJCOPY) -O binary $< $@
	@test $$(stat -c %s $@) -le 147456 || (echo "setup kernel larger than 288 sectors"; exit 1)

# LBA 0 boot | 1..288 setup kernel | 2500 payload boot | 2501..2788 payload CCORE kernel | 2800..3087 copy of the Setup kernel
# (the last two are what Recovery Mode option 2 "format with installation media" uses)
setup.img: $(ROOT)/build/boot.bin build/setup.bin $(ROOT)/build/kernel.bin
	dd if=/dev/zero of=$@ bs=512 count=8192 2>/dev/null
	dd if=$(ROOT)/build/boot.bin of=$@ bs=512 seek=0 conv=notrunc 2>/dev/null
	dd if=build/setup.bin of=$@ bs=512 seek=1 conv=notrunc 2>/dev/null
	dd if=$(ROOT)/build/boot.bin of=$@ bs=512 seek=2500 conv=notrunc 2>/dev/null
	dd if=$(ROOT)/build/kernel.bin of=$@ bs=512 seek=2501 conv=notrunc 2>/dev/null
	dd if=build/setup.bin of=$@ bs=512 seek=2800 conv=notrunc 2>/dev/null

run: setup.img
	qemu-system-i386 -drive file=setup.img,format=raw,if=ide,index=0,media=disk -m 128 -vga std

reinstall:
	rm -f setup.img
	$(MAKE) run

clean:
	rm -rf build setup.img

.PHONY: all run reinstall clean
