CC = gcc
LD = ld
CFLAGS = -ffreestanding -fno-stack-protector -fno-pic -mno-80387 -mno-mmx -mno-sse -mno-sse2 -mno-red-zone -Wall -Wextra -O2

all: my_microkernel.iso

limine:
	git clone https://github.com/limine-bootloader/limine.git --branch=v8.x-binary --depth=1
	$(MAKE) -C limine
	cp limine/limine.h .

my_kernel.elf: kernel/kernel.c kernel/linker.ld limine
	$(CC) $(CFLAGS) -mcmodel=kernel -I. -c kernel/kernel.c -o kernel.o
	$(LD) -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000 -T kernel/linker.ld -o my_kernel.elf kernel.o

wm.drv: drivers/wm.c
	$(CC) $(CFLAGS) -c drivers/wm.c -o wm.o
	$(LD) -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000 -Ttext=0x400000 -o wm.drv wm.o

mouse.drv: drivers/mouse.c
	$(CC) $(CFLAGS) -c drivers/mouse.c -o mouse.o
	$(LD) -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000 -Ttext=0x800000 -o mouse.drv mouse.o

keyboard.drv: drivers/keyboard.c
	$(CC) $(CFLAGS) -c drivers/keyboard.c -o keyboard.o
	$(LD) -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000 -Ttext=0xC00000 -o keyboard.drv keyboard.o

vfs.srv: servers/vfs.c
	$(CC) $(CFLAGS) -c servers/vfs.c -o vfs.o
	$(LD) -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000 -Ttext=0x1000000 -o vfs.srv vfs.o

shell.elf: apps/shell.c
	$(CC) $(CFLAGS) -c apps/shell.c -o shell.o
	$(LD) -m elf_x86_64 -nostdlib -static -z max-page-size=0x1000 -Ttext=0x1400000 -o shell.elf shell.o

my_microkernel.iso: my_kernel.elf wm.drv mouse.drv keyboard.drv vfs.srv shell.elf limine
	mkdir -p iso_root/boot/limine
	cp my_kernel.elf wm.drv mouse.drv keyboard.drv vfs.srv shell.elf iso_root/boot/
	cp limine.conf limine/limine-bios.sys limine/limine-bios-cd.bin limine/limine-uefi-cd.bin iso_root/boot/limine/
	xorriso -as mkisofs -b boot/limine/limine-bios-cd.bin \
		-no-emul-boot -boot-load-size 4 -boot-info-table \
		--efi-boot boot/limine/limine-uefi-cd.bin \
		-efi-boot-part --efi-boot-image --protective-msdos-label \
		iso_root -o my_microkernel.iso
	./limine/limine bios-install my_microkernel.iso

run: my_microkernel.iso
	qemu-system-x86_64 -m 512M -cdrom my_microkernel.iso

clean:
	rm -rf *.o *.elf *.drv *.srv *.iso iso_root

distclean: clean
	rm -rf limine limine.h
