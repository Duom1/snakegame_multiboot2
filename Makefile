# Makefile for Multiboot2 kernel

CC = gcc
AS = as
LD = ld

CFLAGS = -m32\
				 -march=i386\
				 -ffreestanding\
				 -O2\
				 -Wall\
				 -Wextra\
				 -fno-pie\
				 -fno-stack-protector\
				 -Wall\
				 -Wextra\
				 -mgeneral-regs-only
ASFLAGS = --32
LDFLAGS = -m elf_i386 -nostdlib -T linker.ld

KERNEL = mykernel.bin
ISO = myos.iso

all: $(ISO)

boot.o: boot.s
	$(AS) $(ASFLAGS) boot.s -o boot.o

kernel.o: kernel.c
	$(CC) $(CFLAGS) -c kernel.c -o kernel.o

$(KERNEL): boot.o kernel.o linker.ld
	$(LD) $(LDFLAGS) boot.o kernel.o -o $(KERNEL)

$(ISO): $(KERNEL)
	mkdir -p isodir/boot/grub
	cp $(KERNEL) isodir/boot/$(KERNEL)
	echo 'menuentry "MyOS" {' > isodir/boot/grub/grub.cfg
	echo '    multiboot2 /boot/$(KERNEL)' >> isodir/boot/grub/grub.cfg
	echo '    boot' >> isodir/boot/grub/grub.cfg
	echo '}' >> isodir/boot/grub/grub.cfg
	grub-mkrescue -o $(ISO) isodir

run: $(ISO)
	qemu-system-i386 -cdrom $(ISO) -serial stdio -d int,cpu_reset -no-reboot

clean:
	rm -f *.o $(KERNEL)
	rm -rf isodir
	rm -f $(ISO)

.PHONY: all run clean
