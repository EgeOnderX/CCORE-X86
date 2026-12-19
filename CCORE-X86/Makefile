CC := gcc
AS := nasm
LD := ld
OBJCOPY := objcopy
CFLAGS := -m32 -ffreestanding -fno-pie -fno-stack-protector -nostdlib -Os -Wall -Wextra -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns -mno-sse -mno-mmx -march=i486 -ISystem -fomit-frame-pointer -falign-functions=1 -falign-jumps=1 -falign-loops=1 -falign-labels=1 -fno-ident -ffunction-sections -fdata-sections -mpreferred-stack-boundary=2 -fno-jump-tables
LDFLAGS := -m elf_i386 -T linker.ld -nostdlib -z noexecstack --no-warn-rwx-segments --gc-sections
KSECT := 299

# source layout:  System/ (kernel, window manager, cmd, antivirus, recovery, task manager)   System/Drivers/ (ata, keyboard, mouse, rtc, vga)
#                 Apps/ (calc, notepad, ...)   Apps/games/ (minesweeper, reversi)   Apps/Third-party/ (empty: drop extra *.c apps here)
SYS := DWM gfx3d cmd av recovery taskman drvman
DRV := ata keyboard mouse rtc vga pci speaker net
APPS := calc cver filemgr notepad paint settings clock hexview disktool volume browser nettool sysmon
GAMES := minesweeper reversi
THIRD := $(basename $(notdir $(wildcard Apps/Third-party/*.c)))
OBJS := build/Kernel.o $(addprefix build/,$(addsuffix .o,$(SYS) $(DRV) $(APPS) $(GAMES) $(THIRD)))

# Sound: AUDIO adds a Sound Blaster 16 (real volume control) and routes the PC speaker, e.g.
#   make run AUDIO="-audiodev pa,id=snd0 -device sb16,audiodev=snd0 -machine pcspk-audiodev=snd0"      (pa / alsa / sdl / dsound / coreaudio / wav)
AUDIO ?=

all: ccore.img

build:
	@mkdir -p build

build/boot.bin: System/Boot.asm | build
	$(AS) -f bin $< -o $@

build/Kernel.o: System/Kernel.asm | build
	$(AS) -f elf32 $< -o $@

build/%.o: System/%.c System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: System/Drivers/%.c System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: Apps/%.c System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: Apps/games/%.c System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/%.o: Apps/Third-party/%.c System/DWM.h | build
	$(CC) $(CFLAGS) -c $< -o $@

build/kernel.elf: $(OBJS) linker.ld
	$(LD) $(LDFLAGS) $(OBJS) -o $@

build/kernel.bin: build/kernel.elf
	$(OBJCOPY) -O binary $< $@
	@test $$(wc -c < "$@") -le $$(( $(KSECT) * 512 )) || (echo "kernel larger than $(KSECT) sectors"; exit 1)

# The disk is created once; boot sector + kernel are rewritten, data area (LBA 300+) persists.
ccore.img: build/boot.bin build/kernel.bin
	@[ -f $@ ] || dd if=/dev/zero of=$@ bs=512 count=8192 2>/dev/null
	dd if=build/boot.bin of=$@ bs=512 seek=0 conv=notrunc 2>/dev/null
	dd if=build/kernel.bin of=$@ bs=512 seek=1 conv=notrunc 2>/dev/null

run: ccore.img
	qemu-system-i386 -drive file=ccore.img,format=raw,if=ide,index=0,media=disk -m 128 -vga std -nic user,model=rtl8139 $(AUDIO)

clean:
	rm -rf build

distclean: clean
	rm -f ccore.img

.PHONY: all run clean distclean
