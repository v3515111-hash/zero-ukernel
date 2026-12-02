# zero-ukernel

A minimalist 64-bit (`x86_64`) microkernel operating system written from scratch in C and Assembly, featuring a modular user-space architecture, graphical window manager, PS/2 mouse & keyboard drivers, in-memory VFS, and interactive shell.

## Architecture

- **Microkernel (`kernel/kernel.c`)**: Cooperative Round-Robin scheduler, synchronous IPC router (`int 0x80`), PMM/VMM paging via Limine HHDM, PIC & IDT hardware interrupt handling, and built-in ELF64 module loader.
- **Window Manager (`drivers/wm.c`)**: Double-buffered graphical desktop, draggable & focusable windows, hardware-independent cursor rendering.
- **Input Drivers (`drivers/mouse.c`, `drivers/keyboard.c`)**: Isolated PS/2 mouse packet decoder (`IRQ 12`) and keyboard scancode translator (`IRQ 1`).
- **Virtual File System (`servers/vfs.c`)**: In-memory file server supporting file listing, reading, creation, and deletion over IPC.
- **Shell (`apps/shell.c`)**: Interactive command-line interface (`HELP`, `INFO`, `LS`, `CAT`, `TOUCH`, `RM`, `CLEAR`, `REBOOT`).

## Build & Run

Requires `gcc`, `ld`, `make`, `git`, `xorriso`, and `qemu-system-x86_64` (works on Linux or Windows WSL 2):

```bash
make run
```
