# CCORE X86 v1.1

CCORE X86 is an experimental 32-bit operating system for the x86 (i386/i486) architecture. It boots from a custom
bootloader, runs a protected-mode kernel, and provides a graphical desktop (Desktop Window Manager, DWM) with
hardware drivers, a persistent file system, backup and recovery tools, and a set of built-in applications.

The project has no dependency on a host operating system or a C runtime. It is written in C and x86 assembly and
is intended for learning and experimentation with low-level system design. It is not a production system.

**New in v1.1** (details in section 19): Internet (RTL8139 + TCP/IP) with a Web Browser that shows a security warning
before every session, real volume control (Sound Blaster 16) with taskbar speaker icon and hotkeys, Alt+F4, System Monitor,
Network Tools, Snake, 2048, Memory Match, Pong, Character Map, Unit Converter, Base Converter, wider desktop icon spacing,
and fixes for overlapping text and the `AUTOEXEC.BAT` start-up messages.

## Table of contents

1. Requirements
2. Building and running
3. Repository layout
4. Boot process and kernel
5. Disk layout
6. File system (CFS)
7. Accounts and permissions
8. Desktop environment
9. Built-in applications
10. System utilities
11. Drivers
12. Command Prompt
13. Recovery and backup
14. Antivirus
15. Extending the system (third-party applications and drivers)
16. Setup utility
17. Known limitations
18. License
19. What is new in v1.1


<img width="801" height="606" alt="image" src="https://github.com/user-attachments/assets/d2450f44-f0e8-47a0-acd5-5ca61a24e950" />



[final.webm](https://github.com/user-attachments/assets/700deaa5-c44f-47b0-ae3a-37266fd448d7)


---

## 1. Requirements

- NASM
- GCC with 32-bit code generation support (`-m32`)
- GNU binutils (`ld`, `objcopy`)
- GNU Make
- QEMU, `qemu-system-i386`, for running the image

The build uses freestanding flags (`-ffreestanding -nostdlib -fno-pie -fno-stack-protector`), targets `i486`,
and optimizes for size (`-Os`).

## 2. Building and running

Clone the repository and enter the kernel build directory:

```bash
git clone https://github.com/EgeOnderX/CCORE-X86.git
cd CCORE-X86/CCORE-X86
```

Run the following commands from this directory:

```
make            # builds ccore.img
make run        # boots ccore.img in QEMU (128 MB RAM, IDE disk, -vga std, RTL8139 network)
make run AUDIO="-audiodev pa,id=snd0 -device sb16,audiodev=snd0 -machine pcspk-audiodev=snd0"   # with sound (pa/alsa/sdl/dsound/coreaudio)
make clean      # removes build objects
make distclean  # removes build objects and ccore.img
```

`make` creates `ccore.img` (an 8192-sector raw image) only if it does not already exist. On every build the boot
sector and the kernel are rewritten; the data area (LBA 300 and above) is preserved. Use `make distclean` to
start from a fresh disk.

The kernel image must not exceed 299 sectors (149.5 KB; it was 288 before v1.1). The build fails if it is larger.

To install a system onto the image, build and run the Setup utility (see section 16).

## 3. Repository layout

```
CCORE-X86/
  Makefile, linker.ld, README.md
  System/
    Boot.asm            16-bit bootloader, switches to protected mode
    Kernel.asm          kernel entry, IDT, ISR stubs, PIC/PIT setup
    DWM.c, DWM.h        Desktop Window Manager, graphics, file system, shared API
    cmd.c               Command Prompt
    av.c                Antivirus engine and window
    recovery.c          Recovery Mode and backup/restore engine
    taskman.c           Task Manager
    drvman.c            Device Manager
    gfx3d.c             fixed-point software 3D renderer
    Drivers/            ata.c, keyboard.c, mouse.c, rtc.c, vga.c, pci.c, speaker.c, net.c
  Apps/
    calc.c, cver.c, filemgr.c, notepad.c, paint.c, settings.c,
    clock.c, hexview.c, disktool.c, volume.c, browser.c, nettool.c, sysmon.c
    games/              minesweeper.c, reversi.c
    Third-party/        racer3d.c, snake.c, g2048.c, memory.c, pong.c, charmap.c,
                        convert.c, baseconv.c (section 15)
  tools/
    textcheck.py        pixel audit for text overflow in windows
Setup/
  Setup.c, Makefile, README.md
```

Every `*.c` file in `Apps/Third-party/` is compiled and linked automatically.

## 4. Boot process and kernel

1. The BIOS loads `boot.bin` (LBA 0).
2. The bootloader initializes the disk through extended INT 13h (LBA addressing), loads 320 sectors of the kernel
   to physical address 0x10000, enables the A20 line, loads the GDT, and switches to 32-bit protected mode.
3. The kernel entry (`Kernel.asm`) installs the IDT and ISR stubs, remaps the PIC, programs the PIT, unmasks
   IRQ0, IRQ1 and IRQ2, and clears BSS.
4. `DWM.c` initializes drivers in registration order, runs the boot screens, and starts the desktop.

During the boot screens, pressing F8 or F4 repeatedly opens Recovery Mode (section 13).

The kernel is built with `-Os`. The linker script places driver and third-party application registries in
dedicated sections (`.drivers` and `.tpapps`), which are read at boot.

## 5. Disk layout

| LBA range  | Contents                                                              |
|------------|-----------------------------------------------------------------------|
| 0          | Boot sector                                                           |
| 1 - 299    | Kernel image (299 sectors, v1.1)                                      |
| 300        | File system superblock: accounts, system settings, desktop icon data  |
| 301 - 316  | Directory (256 entries, 32 bytes each, 16 sectors)                    |
| 400 - 2447 | File data, 8 sectors (4 KB) per file                                  |
| 2400 - 3199 (slot size) | Backup slot storage (see section 13)                       |
| 2500 - 2501 | Installation media: boot sector and kernel copy                      |
| 2800 -     | Installation media: Setup payload                                     |
| 3200 - 7999 | Backup slots (2 slots, 2400 sectors each)                            |

Note that the installation media region and the backup region are defined as constants in `System/DWM.h`
(`MEDIA_*_LBA`, `BK_BASE`, `BK_SLOT_SECT`). Refer to that header for the authoritative values.

## 6. File system (CFS)

CFS is a custom file system implemented on top of the ATA PIO driver. It is not compatible with FAT or NTFS.

- Maximum 256 directory entries.
- Fixed allocation of 8 sectors (4096 bytes) per file. Files larger than this are not supported.
- Directory structure with folders. The root contains `\USERS` and `\DRIVERS`.
- Per-user directories: `\USERS\ADMIN`, `\USERS\<account>`, `\USERS\GUEST`. Each user has a `<n>.CFG` file holding
  personal settings (colors, theme, background pattern, mouse settings, button effect, Notepad style) and the
  desktop icon layout. Desktop files and folders belong to the user who created them.
- Driver descriptors are stored in `\DRIVERS`.
- Attributes: `S` marks a system file. Only the administrator may modify, rename, copy or delete system files.

Supported operations: create, delete, read, write, rename, copy (files and folders), directory scanning, attribute
change, and file information display.

The superblock layout is unchanged from v0.2. Older disks remain compatible; per-user settings are stored in the
per-user `.CFG` file.

## 7. Accounts and permissions

- The first login creates a user account with the name entered.
- The administrator account is `admin`. Its password is set by Setup. If Setup was not used, the password is `admin`.
- Guest login is available.
- Administrator elevation is requested through a centered password window. A wrong password locks elevation for
  the rest of the login session.
- Only the administrator may modify system files and terminate the DWM.SYS task.
- Ending DWM.SYS (the desktop manager, PID 0) stops the system with the error code CRITICAL_PROCESS_DIED.

This is a basic permission model for a hobby system. It is not a security boundary.

## 8. Desktop environment

The desktop is inspired by Windows 3.1. It is rendered into a software backbuffer.

- Graphics: VGA mode 13h (320x200, 256 colors) and Bochs/QEMU VBE linear framebuffer modes.
- Resolutions: 320x200 (VGA), 640x480, 720x480, 800x600, 1024x768 (VBE). VBE modes require `-vga std` in QEMU.
  Resolution is set in Control Panel > Graphics or in the Setup wizard.
- Windows: multiple windows, focus, minimize, maximize, restore, close, title bar, border and button rendering.
- Taskbar, desktop icons, and wallpaper patterns.
- Start menu (bottom to top): Shut Down, Restart, Log Off, separator, Control Panel, Programs, Games, System.
- Programs submenu includes a prompt entry: Admin Prompt for `admin`, Command Prompt for a standard user, and no
  entry for a guest.
- Desktop right-click menu: New (Folder, .txt, .c, .cmd).
- Button press feedback is configurable in Control Panel > Interface:
  - Modern (default): buttons sink in over several frames when pressed.
  - Classic: instant two-state appearance.
  - None: no press feedback.
  The setting applies to all application buttons and to window control boxes.
- Keyboard shortcuts:
  - Ctrl+C, Ctrl+X, Ctrl+V: copy, cut, paste (text, files and desktop items)
  - Ctrl+Z: undo (Notepad)
  - Super+D: show desktop
  - Super: open Start menu
  - Ctrl+T: Task Manager
  - Alt+F4: close the focused window (v1.1)
  - Media keys or Ctrl+Alt+Up / Down / End: volume up, down, mute (v1.1)
  - Ctrl+Alt+Del: security screen (Task Manager, prompt, Log Off, Shut Down, Restart)
- Mouse speed and trails are configurable.

## 9. Built-in applications

| Application   | Location        | Summary                                                                                          |
|---------------|-----------------|--------------------------------------------------------------------------------------------------|
| Calculator    | Programs        | Basic arithmetic, fixed-point with three decimals, overflow detection, mouse and keyboard input |
| Notepad       | Programs        | Multi-line editor on CFS. Selection, clipboard, undo, find, line numbers, word wrap, text and background colors, 2x font, bold, status bar. |
| File Manager  | Programs        | Folders, path bar, sorting, multi-select, copy/cut/paste, rename, find, attributes, file information |
| Paint         | Programs        | Canvas drawing, lines, flood fill, 16/256 color palettes, adjustable brush size, canvas operations |
| Clock         | Programs        | Analog and digital clock, calendar, stopwatch, timer with speaker alarm                          |
| Hex Viewer    | Programs        | Displays files or raw disk sectors in hexadecimal                                                |
| Disk Tools    | Programs        | Disk usage, sector map, file system check and repair (ScanDisk style)                             |
| Settings      | Control Panel   | Graphics, Personalization, Mouse, Interface, Drivers, System, Backup/Restore                     |
| System Info   | System          | OS version, architecture and system metadata (cver)                                              |
| Task Manager  | System          | Running applications, PID, memory use, state, uptime, application termination                    |
| Device Manager| System          | Driver list (Start, Eject, Restart, Remove, Install), driver backup and restore, hardware list (CPU, RAM, disk, PCI devices), 3D test |
| Antivirus     | System          | Scanner, quarantine, protection history (section 14)                                             |
| Command Prompt| System / Programs | Command interpreter (section 12)                                                              |
| Games         | Games           | Minesweeper, Reversi, Racer 3D, Snake, 2048, Memory Match, Pong (third-party, section 15)         |

Notes on specific applications:

- Notepad: documents are saved directly to CFS. Document modification is tracked.
- Paint: the 16-color and 256-color palettes are selected at the start of a session.
- Clock timer: the alarm uses the PC speaker driver.
- Disk Tools repair: runs on the file system structures; back up the disk before using it on important data.
- Racer 3D: a 3D racing game using the software renderer in `System/gfx3d.c`.

## 10. System utilities

- Settings: the Interface tab controls button feedback. The Graphics tab controls resolution. Backup/Restore
  manages the two backup slots.
- Task Manager: the desktop manager (PID 0) is protected. Terminating it causes a system stop.
- Device Manager: a driver that has been removed stays unloaded after reboot. The driver list is stored in
  `\DRIVERS\DRIVERS.INF`. Keyboard, display and disk drivers are required and can only be restarted, not removed.
  Driver copies are stored in `\DRIVERS\DRVBAK`.

## 11. Drivers

Each driver is registered with the `DRIVER(...)` macro and appears in the Device Manager.

| Driver           | File                  | Function                                                    |
|------------------|-----------------------|-------------------------------------------------------------|
| ATA Disk         | Drivers/ata.c         | ATA PIO, 28-bit LBA, sector read/write, identification, cache flush |
| Keyboard         | Drivers/keyboard.c    | PS/2 keyboard (IRQ1), scan code translation, Shift, Ctrl, Alt, Super, Caps Lock |
| Mouse            | Drivers/mouse.c       | PS/2 mouse (IRQ12), packet decoding, speed and trails       |
| Real-time Clock  | Drivers/rtc.c         | CMOS RTC (ports 0x70/0x71), BCD conversion, date and time   |
| Display Adapter  | Drivers/vga.c         | VGA mode 13h and Bochs/QEMU VBE modes up to 1024x768        |
| PCI Bus          | Drivers/pci.c         | PCI enumeration (buses 0 to 3)                              |
| PC Speaker       | Drivers/speaker.c     | Tone generation for alarms and games (no hardware volume)   |
| Sound Blaster    | Drivers/speaker.c     | SB16 8-bit PCM, DMA 1, real volume (v1.1)                   |
| Network          | Drivers/net.c         | RTL8139, ARP, IPv4, ICMP, UDP/DNS, TCP, HTTP (v1.1)         |

## 12. Command Prompt

The Command Prompt is a DOS-style interpreter in `System/cmd.c`. Command history and line editing are supported.
`.CMD` and `.BAT` scripts can be run from the prompt. `AUTOEXEC.BAT` is processed at startup. Scripts are scanned
by the antivirus before execution.

Commands listed in the v1.0 documentation:

HELP, CLS, VER, DIR, TYPE, COPY, DEL, REN, ECHO, DATE, TIME, MEM, VOL, CHKDSK, WHOAMI, TASKLIST, TASKKILL,
START, ATTRIB, COLOR, TITLE, RUNAS, SHUTDOWN, RESTART, plus the commands added in this version:

- `DRIVERS`: list drivers
- `DRVMAN`: open the Device Manager
- `CLOCK`: open the Clock
- `HEX [file]`: open the Hex Viewer
- `CHKDSK /F`: check and repair the file system
- `SCAN [file]`: antivirus scan
- `START racer`: launch Racer 3D
- `EDIT`: open a file in Notepad (v0.2)

The prompt runs with administrator rights when logged in as `admin` after elevation (`RUNAS`).

## 13. Recovery and backup

Recovery Mode is entered by pressing F8 or F4 repeatedly while the boot screens run. It offers:

1. Reinstall CCORE from a backup. Requires the administrator password.
2. Format disk and reinstall from the installation media (Setup payload). Recreates the disk from the Setup
   media region.
3. Continue to normal startup.

Backup and restore are available in Settings > Backup/Restore. There are two backup slots. A slot stores the boot
sector, the kernel, the superblock, the directory and the file data. Backups created by v0.x or v1.0 are not compatible
with the v1.1 slot layout (backup version 3) and are shown as empty.

## 14. Antivirus

The antivirus is available at Start > System > Antivirus, with the `AV` command, or `SCAN [file]` from the prompt.

Engine:

- Signature scanner. Patterns are matched case-insensitively. Signatures include the EICAR standard test file,
  the CCORE test string, and boot sector virus strings (Stoned, Brain).
- Script heuristics. `.CMD` and `.BAT` files are analyzed line by line for destructive or system-level commands,
  such as deletion of system files and termination of the DWM.
- Boot sector check.
- Kernel integrity check: FNV-1a hash of the kernel on disk, with a baseline stored in the superblock.

Operation:

- Real-time protection: writes and copies are scanned. An infected write is blocked.
- Quick scan: system, desktop and script files.
- Full scan: the entire disk.
- Quarantine: infected files are flagged and cannot be read, opened or copied until restored or removed.

Test: save the string `CCORE-AV-TEST-STRING` (or the EICAR string) in Notepad. The write is blocked.

The antivirus detects only the signatures it contains. It is a demonstration of the mechanism and does not
provide protection against unknown threats.

## 15. Extending the system

Third-party applications: place a `.c` file in `Apps/Third-party/` and register it with the macro at the end of
the file:

```c
TP_APP("Application Name", TP_GAMES, launch_function);
```

Categories are `TP_PROGRAMS`, `TP_GAMES` and `TP_SYSTEM`. The file is compiled and linked automatically. It
includes `System/DWM.h` for the window and graphics API.

Drivers: a new driver is registered with `DRIVER(...)` in its own source file. It is then listed in the Device
Manager and can be started, stopped and restarted from there.

The Makefile lists the built-in modules in the `SYS`, `DRV`, `APPS` and `GAMES` variables. A new module in
those directories must be added to the appropriate variable.

## 16. Setup utility

Setup is a separate graphical installer in `Setup/`. From the repository root, build and run it with:

```
cd Setup
make run        # builds setup.img and boots it in QEMU
make reinstall  # starts over with a fresh disk
```

The Setup wizard asks for:

1. Screen resolution (320x200, 640x480, 720x480, 800x600, 1024x768).
2. Administrator password.
3. First user account.
4. Date and time (written to the RTC).
5. Desktop personalization.

It then installs CCORE onto the disk image and restarts. The Setup media is required by the Recovery Mode format
option. Setup requires the `CCORE-X86` directory to be present next to it.

## 17. Known limitations

- Software 3D rendering is fixed-point and does not use the FPU.
- File size is limited to 4 KB per file.
- There is no virtual memory manager and no memory protection between applications.
- Hardware support is limited to the emulated and tested devices (QEMU with IDE, PS/2, VGA or Bochs VBE, RTL8139, SB16).
- Networking: static IPv4 address (no DHCP), HTTP only, no TLS, no IPv6.
- Hardware with non-standard controllers may not work.
- The security model is not suitable for protecting sensitive data.
- Some interface text is positioned by hand. `tools/textcheck.py` audits window text lengths against the
  8-pixel character width.

## 18. License

CCORE X86 is distributed under the GNU General Public License v3.0. See `LICENSE` for the full terms.

Copyright (C) 2026 Ege Önder

## 19. What is new in v1.1

### Internet and Web Browser
- `Drivers/net.c`: Realtek RTL8139 driver (polled) and a small TCP/IP stack: ARP, IPv4, ICMP echo, UDP, DNS (A records), TCP
  client, HTTP/1.0 GET with redirects and chunked decoding. The address is static and matches QEMU user-mode networking:
  10.0.2.15, gateway 10.0.2.2, DNS 10.0.2.3. The host PC is reachable as 10.0.2.2. `make run` adds `-nic user,model=rtl8139`.
- Start > Programs > **Web Browser** (also `START browser`). **Every time the browser starts it shows a SECURITY WARNING** and
  opens no page until the user presses Continue (Cancel / Esc closes it). Remote pages are marked "NOT SECURE: plain http".
- Pages: `http://host[:port]/path`, `ccore://home | help | about`, `file://NAME` (a file on the CCORE disk).
  `https://` is not supported (there is no TLS) and shows an explanation. Scripts, styles and images are ignored.
- Every downloaded page is scanned by the antivirus when real-time protection is on; an infected page is blocked.
- Keys: Enter / Ctrl+L = address bar, F5 = reload, Backspace = back, Up/Down/PgUp/PgDn/Home/End = scroll, Esc = stop loading.
- **Network Tools** (Start > System): adapter info, Ping, DNS lookup.
- Without a network card the browser says "No network adapter".

### Volume
- Taskbar speaker icon (click opens **Volume Control**), Start > System > Volume Control, `START volume`.
- With a Sound Blaster 16 (`-device sb16`) tones are real PCM and the slider changes the real loudness (verified by recording
  the QEMU audio output). The PC speaker has a fixed amplitude, so there the control can only mute it; the window shows
  which back end is active. The level and mute state are saved per user.

### Other additions
- Alt+F4 closes the focused window.
- **System Monitor** (Start > System): uptime, memory, windows, FPS graph, packets per second.
- Games: Snake, 2048, Memory Match, Pong. Programs: Character Map, Unit Converter, Base Converter.

### Fixes
- Desktop icon labels no longer touch each other (icon cell 64 px wide; v1.0 layouts are re-arranged on first login).
- Calculator title, Task Manager task column, Clock date lines, Reversi status line and Antivirus footer no longer overlap or clip.
- `AUTOEXEC.BAT`: `@ECHO OFF` no longer prints "OFF" and `REM` is accepted in any letter case.
- Fixed a merged comment/prototype line in `DWM.h`.

### Compatibility notes
- The kernel area grew from 288 to 299 sectors (the superblock stays at LBA 300), so old disks keep their files and accounts.
  Backups made by v1.0 are not readable (backup version 3).
- The build uses `-ffunction-sections --gc-sections` and a few size flags to make room for the new code.
- Network and sound were tested in QEMU only. DNS was tested against a local test resolver, not the public internet.
