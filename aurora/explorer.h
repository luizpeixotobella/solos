#ifndef AURORA_EXPLORER_H
#define AURORA_EXPLORER_H
#include "session.h"
enum ui_action { UI_NONE, UI_REDRAW, UI_PROPOSE, UI_APPROVE, UI_DENY, UI_SAVE_DOCUMENT };
void explorer_document_changed(void);
int explorer_init(const void *boot_info);
enum ui_action explorer_key(int key, const char *document);
enum ui_action explorer_click(int x, int y, const char *document);
void explorer_pointer(int x, int y);
void explorer_draw(const struct session *session, const char *document, int on_disk);
const char *explorer_draft(void);
const char *explorer_marker(void);
#endif
