#include "session.h"

enum result propose(struct session *s)
{
    if (s->phase == PENDING) return BUSY;
    if (s->id == ~0u) return LIMIT;
    ++s->id;
    s->phase = PENDING;
    return OK;
}

static void record(struct session *s)
{
    s->journal[s->next] = (struct entry){ s->id, s->phase };
    s->next = (s->next + 1) % JOURNAL_CAP;
    if (s->count < JOURNAL_CAP) ++s->count;
}

const struct entry *journal_at(const struct session *s, unsigned int index)
{
    if (index >= s->count) return 0;
    return &s->journal[(s->next + JOURNAL_CAP - s->count + index) % JOURNAL_CAP];
}

enum result decide(struct session *s, int approved, const struct workbench *app)
{
    if (s->phase != PENDING) return NO_PENDING;
    if (!approved) {
        s->phase = DENIED;
        record(s);
        return OK;
    }
    /* Consume the approval before crossing the app boundary. */
    s->phase = FAILED;
    app->open(app->context);
    if (!app->is_open(app->context)) { record(s); return UNVERIFIED; }
    ++s->openings;
    s->phase = RESOLVED;
    record(s);
    return OK;
}

const char *phase_name(enum phase phase)
{
    switch (phase) {
    case IDLE: return "idle";
    case PENDING: return "awaiting-approval";
    case DENIED: return "denied";
    case RESOLVED: return "resolved";
    case FAILED: return "verification-failed";
    }
    return "invalid";
}
