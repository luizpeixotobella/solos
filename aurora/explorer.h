#ifndef AURORA_EXPLORER_H
#define AURORA_EXPLORER_H
#include "session.h"
enum ui_action { UI_NONE, UI_REDRAW, UI_PROPOSE, UI_APPROVE, UI_DENY };
int explorer_init(const void *boot_info);
enum ui_action explorer_key(int key);
void explorer_draw(const struct session *session);
const char *explorer_marker(void);
#endif
