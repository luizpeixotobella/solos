#ifndef AURORA_VAULT_H
#define AURORA_VAULT_H
#include "session.h"
#define DOCUMENT_MAX 40u
struct vault { unsigned int generation, slot; int ready; };
int vault_load(struct vault *v, struct session *s, char doc[DOCUMENT_MAX + 1]);
int vault_save(struct vault *v, const struct session *s, const char *doc);
#endif
