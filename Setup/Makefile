# CCORE Setup : builds setup.img, an installer disk. Booting it starts CCORE normally,
# then the Setup wizard asks for account, date/time and personalization and installs CCORE onto the disk.
ROOT := ../CCORE-X86

UNAME_S := $(shell uname -s)

# Cross-toolchain detection for macOS (Darwin) vs Linux
ifeq ($(UNAME_S),Darwin)
  BREW_PREFIX := $(shell brew --prefix 2>/dev/null)
  LLVM_BIN := $(if $(wildcard $(BREW_PREFIX)/opt/llvm/bin),$(BREW_PREFIX)/opt/llvm/bin,/opt/homebrew/opt/llvm/bin)
  I686_PREFIX := $(if $(wildcard $(BREW_PREFIX)/opt/i686-elf-binutils/bin),$(BREW_PREFIX)/opt/i686-elf-binutils/bin,/opt/homebrew/opt/i686-elf-binutils/bin)

  # Prefer i686-elf-gcc if installed, otherwise host gcc (with cross ld/objcopy)
  ifneq ($(wildcard $(I686_PREFIX)/i686-elf-gcc),)
    CC := $(I686_PREFIX)/i686-elf-gcc
  else
    CC := gcc
  endif

  ifneq ($(wildcard $(I686_PREFIX)/i686-elf-nasm),)
    AS := $(I686_PREFIX)/i686-elf-nasm
  else
    AS := nasm
  endif

  ifneq ($(wildcard $(I686_PREFIX)/i686-elf-ld),)
    LD := $(I686_PREFIX)/i686-elf-ld
    LD_GC_FLAG := --gc-sections
  else ifneq ($(wildcard $(LLVM_BIN)/ld.lld),)
    LD := $(LLVM_BIN)/ld.lld
    LD_GC_FLAG := --gc-sections
  else
    LD := ld.lld
    LD_GC_FLAG := --gc-sections
  endif

  ifneq ($(wildcard $(I686_PREFIX)/i686-elf-objcopy),)
    OBJCOPY := $(I686_PREFIX)/i686-elf-objcopy
  else ifneq ($(wildcard $(LLVM_BIN)/llvm-objcopy),)
    OBJCOPY := $(LLVM_BIN)/llvm-objcopy
  else
    OBJCOPY := llvm-objcopy
  endif
else
  CC := gcc
  AS := nasm
  LD := ld
  OBJCOPY := objcopy
  LD_GC_FLAG := --gc-sections
endif

CFLAGS := -m32 -ffreestanding -fno-pie -fno-stack-protector -nostdlib -Os -Wall -Wextra -fno-asynchronous-unwind-tables -fno-tree-loop-distribute-patterns -mno-sse -mno-mmx -march=i486 -I$(ROOT)/System -DSETUP_BUILD -fomit-frame-pointer -falign-functions=1 -falign-jumps=1 -falign-loops=1 -falign-labels=1 -fno-ident -ffunction-sections -fdata-sections -mpreferred-stack-boundary=2 -fno-jump-tables
LDFLAGS := -m elf_i386 -T $(ROOT)/linker.ld -nostdlib -z noexecstack --no-warn-rwx-segments $(LD_GC_FLAG)
SYS := DWM gfx3d cmd av recovery taskman drvman
DRV := ata keyboard mouse rtc vga pci speaker net
APPS := calc cver filemgr notepad paint settings clock hexview disktool volume browser nettool sysmon
GAMES := minesweeper reversi
THIRD := $(basename $(notdir $(wildcard $(ROOT)/Apps/Third-party/*.c)))
OBJS := build/Kernel.o build/Setup.o $(addprefix build/,$(addsuffix .o,$(SYS) $(DRV) $(APPS) $(GAMES) $(THIRD)))

# Recursive wildcard helper compatible with macOS make (3.81+)
rwildcard = $(foreach d,$(wildcard $(1:=/*)),$(call rwildcard,$d,$2) $(filter $(subst *,%,$2),$d))
SUB_DEPS := $(call rwildcard,$(ROOT)/System,*) $(call rwildcard,$(ROOT)/Apps,*)

all: setup.img

build:
	@mkdir -p build

# the normal CCORE system is built first; it is the payload Setup installs
$(ROOT)/build/boot.bin $(ROOT)/build/kernel.bin: $(SUB_DEPS)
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
	@BIN_SIZE=$$(wc -c < "$@" | tr -d '[:space:]'); \
	test "$$BIN_SIZE" -le 152064 || (echo "setup kernel larger than 297 sectors ($$BIN_SIZE bytes)"; exit 1)

# LBA 0 boot | 1..299 setup kernel | 2500 payload boot | 2501..2799 payload CCORE kernel | 2800..3098 copy of the Setup kernel
# (the last two are what Recovery Mode option 2 "format with installation media" uses)
setup.img: $(ROOT)/build/boot.bin build/setup.bin $(ROOT)/build/kernel.bin
	dd if=/dev/zero of=$@ bs=512 count=8192 2>/dev/null
	dd if=$(ROOT)/build/boot.bin of=$@ bs=512 seek=0 conv=notrunc 2>/dev/null
	dd if=build/setup.bin of=$@ bs=512 seek=1 conv=notrunc 2>/dev/null
	dd if=$(ROOT)/build/boot.bin of=$@ bs=512 seek=2500 conv=notrunc 2>/dev/null
	dd if=$(ROOT)/build/kernel.bin of=$@ bs=512 seek=2501 conv=notrunc 2>/dev/null
	dd if=build/setup.bin of=$@ bs=512 seek=2800 conv=notrunc 2>/dev/null

run: setup.img
	qemu-system-i386 -drive file=setup.img,format=raw,if=ide,index=0,media=disk -m 128 -vga std -nic user,model=rtl8139 $(AUDIO)

reinstall:
	rm -f setup.img
	$(MAKE) run

clean:
	rm -rf build setup.img

.PHONY: all run reinstall clean
