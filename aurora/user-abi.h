#ifndef AURORA_USER_ABI_H
#define AURORA_USER_ABI_H
/* One flat module, entry at byte zero, EAX = pointer to a zeroed mailbox.
 * Publish the state at offset zero, then exit through the sole user gate. */
#define WORKBENCH_OPEN 0x4e45504f
#define SYS_EXIT_VECTOR 0x80
#endif
