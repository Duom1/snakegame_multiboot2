/* boot.s - Multiboot2 header and bootstrap code */

.set MAGIC,    0xe85250d6
.set ARCH,     0
.set HEADER_LEN, header_end - header_start
.set CHECKSUM, -(MAGIC + ARCH + HEADER_LEN)

.section .multiboot
.align 8
header_start:
    .long MAGIC
    .long ARCH
    .long HEADER_LEN
    .long CHECKSUM
    
    /* End tag */
    .align 8
    .short 0
    .short 0
    .long 8
header_end:

.section .bss
.align 16
stack_bottom:
    .skip 16384  /* 16 KiB stack */
stack_top:

.section .text
.global _start
.type _start, @function

_start:
    /* Set up the stack */
    mov $stack_top, %esp
    
    /* Reset EFLAGS */
    pushl $0
    popf
    
    /* Call the kernel main function */
    call kernel_main
    
    /* Hang if kernel_main returns */
    cli
1:  hlt
    jmp 1b

.size _start, . - _start
