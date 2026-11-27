#include "../user-abi.h"
.section .text.sol.entry,"ax"
.global sol_entry
.type sol_entry,@function
sol_entry:
    /* Aurora passes the mailbox in EAX and a 16-byte aligned stack. */
    subl $16, %esp
    movl %eax, (%esp)
    call sol_main
    movl (%esp), %edx
    movl %eax, (%edx)
    addl $16, %esp
    int $SYS_EXIT_VECTOR
    ud2
.size sol_entry, .-sol_entry
.section .note.GNU-stack,"",@progbits
