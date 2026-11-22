/* GRUB Multiboot 1 entry, PC BIOS lab. Interrupts stay disabled. */
.section .multiboot,"a"
.align 4
.long 0x1badb002, 0x00000000, -0x1badb002

.section .text.boot,"ax"
.global _start
.type _start, @function
_start:
    cli
    cld
    mov $stack_top, %esp
    and $-16, %esp
    xor %ebp, %ebp
    sub $12, %esp
    push %eax
    call kernel_main
1:  hlt
    jmp 1b
.size _start, .-_start

.section .bss,"aw",@nobits
.align 16
stack_bottom:
.skip 16384
stack_top:
.section .note.GNU-stack,"",@progbits
