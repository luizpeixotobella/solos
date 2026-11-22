#ifndef AURORA_SESSION_H
#define AURORA_SESSION_H

enum phase { IDLE, PENDING, DENIED, RESOLVED, FAILED };
struct session {
    enum phase phase;
    unsigned int id;
    unsigned int openings;
};

struct workbench {
    void *context;
    void (*open)(void *context);
    int (*is_open)(void *context);
};

enum result { OK, BUSY, NO_PENDING, UNVERIFIED, LIMIT };
enum result propose(struct session *s);
enum result decide(struct session *s, int approved, const struct workbench *app);
const char *phase_name(enum phase phase);

#endif
