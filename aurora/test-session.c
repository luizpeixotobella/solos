#include <assert.h>
#include <stdio.h>
#include "session.h"

struct fake_app { int calls, reads, visible, fail; };
static void open_fake(void *p)
{
    struct fake_app *f = p;
    ++f->calls;
    f->visible = !f->fail;
}
static int read_fake(void *p)
{
    struct fake_app *f = p;
    ++f->reads;
    return f->visible;
}

int main(void)
{
    struct session s = {0};
    struct fake_app f = {0};
    const struct workbench app = { &f, open_fake, read_fake };
    assert(decide(&s, 1, &app) == NO_PENDING);
    assert(propose(&s) == OK && s.id == 1 && s.phase == PENDING);
    assert(propose(&s) == BUSY && s.id == 1);
    assert(f.calls == 0 && f.reads == 0);
    assert(decide(&s, 0, &app) == OK && s.phase == DENIED);
    assert(f.calls == 0 && f.reads == 0 && s.openings == 0);
    assert(decide(&s, 1, &app) == NO_PENDING);
    assert(propose(&s) == OK && s.id == 2);
    assert(decide(&s, 1, &app) == OK && s.phase == RESOLVED);
    assert(f.calls == 1 && f.reads == 1 && s.openings == 1);
    assert(decide(&s, 1, &app) == NO_PENDING && f.calls == 1);
    f.fail = 1;
    assert(propose(&s) == OK && s.id == 3);
    assert(decide(&s, 1, &app) == UNVERIFIED && s.phase == FAILED);
    assert(f.calls == 2 && f.reads == 2 && s.openings == 1);
    assert(decide(&s, 1, &app) == NO_PENDING);
    assert(journal_at(&s, 0)->outcome == DENIED);
    assert(journal_at(&s, 1)->outcome == RESOLVED);
    assert(journal_at(&s, 2)->outcome == FAILED);
    for (int i = 0; i < 4; ++i) {
        assert(propose(&s) == OK);
        assert(decide(&s, 0, &app) == OK);
    }
    assert(s.count == JOURNAL_CAP);
    assert(journal_at(&s, 0)->id == 4 && journal_at(&s, 3)->id == 7);
    assert(!journal_at(&s, 4));
    s.phase = FAILED;
    s.id = ~0u;
    assert(propose(&s) == LIMIT && s.phase == FAILED);
    puts("OK: invalid, pending, duplicate, denied, approved, unverified, exhausted");
}
