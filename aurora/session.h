#ifndef AURORA_SESSION_H
#define AURORA_SESSION_H

enum phase { IDLE, PENDING, DENIED, RESOLVED, FAILED };
#define JOURNAL_CAP 4u
struct entry { unsigned int id; enum phase outcome; };
struct session {
    enum phase phase;
    unsigned int id;
    unsigned int openings;
    struct entry journal[JOURNAL_CAP];
    unsigned int count, next;
};

struct workbench {
    void *context;
    void (*open)(void *context);
    int (*is_open)(void *context);
};

enum result { OK, BUSY, NO_PENDING, UNVERIFIED, LIMIT };
enum result propose(struct session *s);
enum result decide(struct session *s, int approved, const struct workbench *app);
const struct entry *journal_at(const struct session *s, unsigned int index);
const char *phase_name(enum phase phase);

#endif
