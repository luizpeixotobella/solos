#include "session.h"

enum result propose(struct session *s)
{
    if (s->phase == PENDING) return BUSY;
    if (s->id == ~0u) return LIMIT;
    ++s->id;
    s->phase = PENDING;
    return OK;
}

enum result decide(struct session *s, int approved, const struct workbench *app)
{
    if (s->phase != PENDING) return NO_PENDING;
    if (!approved) {
        s->phase = DENIED;
        return OK;
    }
    /* Consume the approval before crossing the app boundary. */
    s->phase = FAILED;
    app->open(app->context);
    if (!app->is_open(app->context)) return UNVERIFIED;
    ++s->openings;
    s->phase = RESOLVED;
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
