#ifndef AURORA_USERMODE_H
#define AURORA_USERMODE_H

int usermode_init(const void *boot_info);
/* A zero result is a clean exit, positive values are exception vector + 1.
 * -1 means no module was loaded. Check the result before reading the state. */
int usermode_run(void);
int usermode_is_open(void);

#endif
