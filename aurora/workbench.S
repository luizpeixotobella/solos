#include "user-abi.h"
.section .text,"ax"
/* Position-independent, intentionally no dependencies on kernel symbols. */
#ifndef TEST_NO_STATE
    movl $WORKBENCH_OPEN, (%eax)
#endif
#ifdef TEST_FAULT
    ud2 /* A published state must not count if the app faults. */
#endif
    int $SYS_EXIT_VECTOR
    ud2 /* The gate returns to the kernel caller, not to this module. */
.section .note.GNU-stack,"",@progbits
