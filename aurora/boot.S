/* GRUB Multiboot 1 entry, PC BIOS lab. Interrupts stay disabled. */
.section .multiboot,"a"
.align 4
.long 0x1badb002, 0x00000004, -(0x1badb002 + 4)
.long 0, 0, 0, 0, 0 /* unused address fields */
.long 0, 800, 600, 32 /* linear framebuffer */

.section .text.boot,"ax"
.global _start
.type _start, @function
_start:
    cli
    cld
    mov $stack_top, %esp
    and $-16, %esp
    xor %ebp, %ebp
    sub $8, %esp
    push %ebx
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
