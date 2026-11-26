#include "user-abi.h"
.section .text,"ax"
.global x86_user_tables
.type x86_user_tables,@function
x86_user_tables:
    mov 4(%esp), %eax
    lgdt (%eax)
    ljmp $0x08, $1f
1:  mov $0x10, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %ss
    mov %ax, %fs
    mov %ax, %gs
    mov $0x28, %ax
    ltr %ax
    mov 8(%esp), %eax
    lidt (%eax)
    ret
.size x86_user_tables, .-x86_user_tables

.global x86_user_enter
.type x86_user_enter,@function
x86_user_enter:
    pushal
    mov %esp, resume_esp
    mov 36(%esp), %edx       /* entry */
    mov 40(%esp), %ecx       /* user stack top */
    mov $0x23, %ax
    mov %ax, %ds
    mov %ax, %es
    mov %ax, %fs
    mov %ax, %gs
    pushl $0x23
    push %ecx
    pushl $2                /* IF and IOPL stay clear */
    pushl $0x1b
    push %edx
    mov 64(%esp), %eax       /* original third argument: mailbox */
    xor %ecx, %ecx
    xor %edx, %edx
    xor %ebx, %ebx
    xor %ebp, %ebp
    xor %esi, %esi
    xor %edi, %edi
    iret
.size x86_user_enter, .-x86_user_enter

.global x86_exit
.type x86_exit,@function
x86_exit:
    testb $3, 4(%esp)       /* saved CS, no error code */
    jz kernel_fault
    xor %eax, %eax
    jmp user_return
.size x86_exit, .-x86_exit

/* Normalize exception frames to [vector, error, EIP, CS, ...]. */
.macro exception n
x86_exception_\n:
.if !(\n == 8 || \n == 10 || \n == 11 || \n == 12 || \n == 13 || \n == 14 || \n == 17 || \n == 21 || \n == 29 || \n == 30)
    pushl $0
.endif
    pushl $\n
    jmp exception_common
.endm
.irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    exception \n
.endr
exception_common:
    testb $3, 12(%esp)
    jz kernel_fault
    mov (%esp), %eax
    inc %eax
user_return:
    mov $0x10, %dx
    mov %dx, %ds
    mov %dx, %es
    mov %dx, %fs
    mov %dx, %gs
    cld
    mov resume_esp, %esp
    mov %eax, 28(%esp)      /* pushal's saved EAX becomes the return value */
    popal
    ret
kernel_fault:
    cli
1:  hlt
    jmp 1b

.section .rodata,"a"
.align 4
.global x86_exceptions
x86_exceptions:
.irp n,0,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,24,25,26,27,28,29,30,31
    .long x86_exception_\n
.endr
.section .bss,"aw",@nobits
.align 4
resume_esp: .skip 4
.section .note.GNU-stack,"",@progbits
