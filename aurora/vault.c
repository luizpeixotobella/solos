#include "vault.h"

/* Lab only: legacy IDE secondary slave, LBA 0..2. Never format in guest. */
#define IO 0x170
#define ALT 0x376
#define SIZE 512u
static const char tag[] = "SolOS Aurora scratch v1";

static unsigned char inb(unsigned short port)
{
    unsigned char x;
    __asm__ volatile ("inb %1,%0" : "=a"(x) : "Nd"(port));
    return x;
}
static void outb(unsigned short port, unsigned char x)
{
    __asm__ volatile ("outb %0,%1" : : "a"(x), "Nd"(port));
}
static void settle(void)
{
    for (int i = 0; i < 4; ++i) (void)inb(ALT);
}
static int wait_status(unsigned char required, unsigned char forbidden, int check_error)
{
    for (unsigned int i = 0; i < 500000u; ++i) {
        unsigned char status = inb(IO + 7);
        if (status == 0 || status == 255) return 0;
        if (status & 0x80) continue;
        if (check_error && (status & 0x21)) return 0;
        if ((status & required) == required && !(status & forbidden)) return 1;
    }
    return 0;
}
static int sector(unsigned int lba, unsigned char data[SIZE], int write)
{
    outb(IO + 6, 0xf0); /* LBA28, slave, upper address zero */
    settle();
    if (!wait_status(0x40, 8, 0)) return 0;
    outb(IO + 2, 1);
    outb(IO + 3, (unsigned char)lba);
    outb(IO + 4, 0);
    outb(IO + 5, 0);
    outb(IO + 7, write ? 0x30 : 0x20);
    settle();
    if (!wait_status(8, 0, 1)) return 0;
    for (unsigned int i = 0; i < SIZE; i += 2) {
        unsigned short word;
        if (write) {
            word = data[i] | ((unsigned short)data[i + 1] << 8);
            __asm__ volatile ("outw %0,%1" : : "a"(word), "Nd"((unsigned short)IO));
        } else {
            __asm__ volatile ("inw %1,%0" : "=a"(word) : "Nd"((unsigned short)IO));
            data[i] = (unsigned char)word;
            data[i + 1] = (unsigned char)(word >> 8);
        }
    }
    settle();
    if (!wait_status(0x40, 8, 1)) return 0;
    if (!write) return 1;
    outb(IO + 7, 0xe7); /* FLUSH CACHE before acknowledging */
    settle();
    return wait_status(0x40, 8, 1);
}
static unsigned int get(const unsigned char *p)
{
    return p[0] | ((unsigned int)p[1] << 8) | ((unsigned int)p[2] << 16) | ((unsigned int)p[3] << 24);
}
static void put(unsigned char *p, unsigned int x)
{
    for (unsigned int i = 0; i < 4; ++i) p[i] = (unsigned char)(x >> (i * 8));
}
static unsigned int crc(const unsigned char *p)
{
    unsigned int x = ~0u;
    for (unsigned int i = 0; i < SIZE - 4; ++i) {
        x ^= p[i];
        for (int bit = 0; bit < 8; ++bit) x = (x >> 1) ^ ((x & 1) ? 0xedb88320u : 0);
    }
    return ~x;
}
static int zero(const unsigned char *p, unsigned int n)
{
    for (unsigned int i = 0; i < n; ++i) if (p[i]) return 0;
    return 1;
}

/* Snapshot: magic, generation, verified-open count, receipt count, doc length,
 * four {id, outcome} pairs, document, zero padding, CRC32 (not authentication). */
#define MAGIC 0x31525541u
#define DOC_OFFSET 52u
static unsigned int valid(const unsigned char *p)
{
    unsigned int gen = get(p + 4), count = get(p + 12), len = get(p + 16), prev = 0, resolved = 0;
    if (get(p) != MAGIC || !gen || count > JOURNAL_CAP || len > DOCUMENT_MAX ||
        get(p + SIZE - 4) != crc(p)) return 0;
    for (unsigned int i = 0; i < count; ++i) {
        unsigned int id = get(p + 20 + 8*i), outcome = get(p + 24 + 8*i);
        if (id <= prev || (outcome != DENIED && outcome != RESOLVED && outcome != FAILED)) return 0;
        prev = id;
        if (outcome == RESOLVED) ++resolved;
    }
    if (get(p + 8) < resolved || get(p + 8) > prev ||
        !zero(p + 20 + 8*count, 8*(JOURNAL_CAP - count))) return 0;
    for (unsigned int i = 0; i < len; ++i)
        if (p[DOC_OFFSET + i] < 32 || p[DOC_OFFSET + i] > 126) return 0;
    if (!zero(p + DOC_OFFSET + len, SIZE - 4 - DOC_OFFSET - len)) return 0;
    return gen;
}

int vault_load(struct vault *v, struct session *s, char doc[DOCUMENT_MAX + 1])
{
    unsigned char a[SIZE], b[SIZE];
    if (!sector(0, a, 0)) return 0;
    for (unsigned int i = 0; i < sizeof(tag); ++i) if (a[i] != (unsigned char)tag[i]) return 0;
    if (!zero(a + sizeof(tag), SIZE - sizeof(tag)) || !sector(1, a, 0) || !sector(2, b, 0)) return 0;
    unsigned int ga = valid(a), gb = valid(b);
    if (!ga && !gb && (!zero(a, SIZE) || !zero(b, SIZE))) return 0;
    if (ga && ga == gb) return 0;
    const unsigned char *latest = ga > gb ? a : b;
    v->slot = ga > gb ? 1 : 2;
    v->generation = ga > gb ? ga : gb;
    if (v->generation) {
        s->openings = get(latest + 8);
        s->count = get(latest + 12);
        s->next = s->count % JOURNAL_CAP;
        for (unsigned int i = 0; i < s->count; ++i) {
            s->id = get(latest + 20 + 8*i);
            s->journal[i] = (struct entry){s->id, get(latest + 24 + 8*i)};
        }
        unsigned int len = get(latest + 16);
        for (unsigned int i = 0; i < len; ++i) doc[i] = (char)latest[DOC_OFFSET + i];
        doc[len] = 0;
    }
    v->ready = 1;
    return 1;
}

int vault_save(struct vault *v, const struct session *s, const char *doc)
{
    if (!v->ready || v->generation == ~0u) return 0;
    unsigned char data[SIZE];
    for (unsigned int i = 0; i < SIZE; ++i) data[i] = 0;
    unsigned int len = 0;
    while (len < DOCUMENT_MAX && doc[len]) {
        data[DOC_OFFSET + len] = (unsigned char)doc[len];
        ++len;
    }
    put(data, MAGIC);
    put(data + 4, v->generation + 1);
    put(data + 8, s->openings);
    put(data + 12, s->count);
    put(data + 16, len);
    for (unsigned int i = 0; i < s->count; ++i) {
        const struct entry *e = journal_at(s, i);
        put(data + 20 + 8*i, e->id);
        put(data + 24 + 8*i, e->outcome);
    }
    put(data + SIZE - 4, crc(data));
    unsigned int next = 3 - v->slot;
    if (!sector(next, data, 1)) { v->ready = 0; return 0; }
    ++v->generation;
    v->slot = next;
    return 1;
}
