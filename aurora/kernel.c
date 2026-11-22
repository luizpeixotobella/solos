#include "session.h"
#include "explorer.h"

#define COM1 0x3f8
#define COLS 80u
#define ROWS 25u

static volatile unsigned short *const vga = (void *)0xb8000;
static unsigned int col, row;
static struct session session;
static int workbench_visible;
static int graphics;

static inline void outb(unsigned short port, unsigned char value)
{
    __asm__ volatile ("outb %0, %1" : : "a"(value), "Nd"(port));
}

static inline unsigned char inb(unsigned short port)
{
    unsigned char value;
    __asm__ volatile ("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
}

static void serial_init(void)
{
    outb(COM1 + 1, 0); outb(COM1 + 3, 0x80);
    outb(COM1, 1); outb(COM1 + 1, 0); /* 115200 baud */
    outb(COM1 + 3, 3); outb(COM1 + 2, 0xc7); outb(COM1 + 4, 0x0b);
}

static void serial_put(char c)
{
    /* A missing UART must not stall the VGA/keyboard session. */
    for (unsigned int n = 0; n < 10000u; ++n) {
        if (inb(COM1 + 5) & 0x20) { outb(COM1, (unsigned char)c); return; }
    }
}

static void put(char c)
{
    if (c == '\n') {
        serial_put('\r'); serial_put('\n');
        col = 0; ++row;
    } else if (c == '\b') {
        serial_put('\b'); serial_put(' '); serial_put('\b');
        if (col) { --col; if (!graphics) vga[row * COLS + col] = 0x0b20; }
    } else {
        serial_put(c);
        if (!graphics) vga[row * COLS + col] = 0x0b00 | (unsigned char)c;
        ++col;
        if (col == COLS) { col = 0; ++row; }
    }
    if (row == ROWS) {
        if (!graphics) {
        for (unsigned int i = 0; i < (ROWS - 1) * COLS; ++i) vga[i] = vga[i + COLS];
        for (unsigned int i = (ROWS - 1) * COLS; i < ROWS * COLS; ++i) vga[i] = 0x0b20;
        }
        --row;
    }
}

static void text(const char *s) { while (*s) put(*s++); }

static void number(unsigned int n)
{
    char digits[10];
    unsigned int i = 0;
    do { digits[i++] = '0' + n % 10u; n /= 10u; } while (n);
    while (i) put(digits[--i]);
}

static int equal(const char *a, const char *b)
{
    while (*a && *a == *b) { ++a; ++b; }
    return *a == *b;
}

static void dispatch(const char *line);

/* PC BIOS PS/2, translated set 1. Serial keeps the original console. */
static int input(void)
{
    static const char keys[128] = {
        [0x02]='1', [0x03]='2', [0x04]='3', [0x01]=27, [0x0e]='\b', [0x1c]='\n', [0x39]=' ',
        [0x10]='q', [0x11]='w', [0x12]='e', [0x13]='r', [0x14]='t',
        [0x15]='y', [0x16]='u', [0x17]='i', [0x18]='o', [0x19]='p',
        [0x1e]='a', [0x1f]='s', [0x20]='d', [0x21]='f', [0x22]='g',
        [0x23]='h', [0x24]='j', [0x25]='k', [0x26]='l',
        [0x2c]='z', [0x2d]='x', [0x2e]='c', [0x2f]='v', [0x30]='b',
        [0x31]='n', [0x32]='m'
    };
    static int extended;
    for (;;) {
        unsigned char uart = inb(COM1 + 5);
        if (uart != 0xff && (uart & 1)) return inb(COM1);
        unsigned char status = inb(0x64);
        if (status & 1) {
            unsigned char scan = inb(0x60);
            if (status & 0x20) continue;
            if (scan == 0xe0) { extended = 1; continue; }
            if (extended) { extended = 0; continue; }
            if (scan < 128 && keys[scan]) {
                if (!graphics) return keys[scan];
                int action = explorer_key(keys[scan]);
                if (action == UI_PROPOSE) dispatch("propor");
                else if (action == UI_APPROVE) dispatch("aprovar");
                else if (action == UI_DENY) dispatch("negar");
                if (action != UI_NONE) {
                    explorer_draw(&session);
                    text(explorer_marker());
                }
            }
        }
        __asm__ volatile ("pause");
    }
}

static void open_app(void *context)
{
    int *visible = context;
    text("\n[ Bancada | app nativo 01 ]\n");
    text("Sessao local. Nenhum arquivo, rede ou modelo conectado.\n\n");
    *visible = 1;
}

static int read_app(void *context) { return *(const int *)context; }
static const struct workbench app = { &workbench_visible, open_app, read_app };

static void receipt(void)
{
    text("recibo #"); number(session.id);
    text(" | app.open.safe | "); text(phase_name(session.phase));
    text(" | app.state.read="); text(session.phase == RESOLVED ? "open" :
        session.phase == FAILED ? "not-open" : "nao-executado");
    text(" | RAM\n");
}

static void dispatch(const char *line)
{
    if (equal(line, "ajuda")) {
        text("ajuda | propor | aprovar | negar | estado | recibo\n");
    } else if (equal(line, "estado")) {
        text("estado: "); text(phase_name(session.phase));
        text(" | aberturas verificadas: "); number(session.openings); put('\n');
    } else if (equal(line, "recibo")) {
        if (!session.id || session.phase == PENDING) text("sem recibo da proposta atual\n");
        else receipt();
    } else if (equal(line, "propor")) {
        enum result result = propose(&session);
        if (result == OK) {
            workbench_visible = 0;
            text("proposta #"); number(session.id);
            text(": abrir Bancada [app.open.safe]\n");
            text("aguardando decisao: aprovar ou negar\n");
        } else if (result == BUSY) text("ja existe proposta pendente\n");
        else text("limite de propostas atingido\n");
    } else if (equal(line, "aprovar") || equal(line, "negar")) {
        if (decide(&session, equal(line, "aprovar"), &app) == NO_PENDING)
            text("nenhuma proposta pendente\n");
        else receipt();
    } else if (*line) text("comando desconhecido; use ajuda\n");
}

void kernel_main(unsigned int magic, const void *boot_info)
{
    serial_init();
    if (magic != 0x2badb002) { text("boot Multiboot invalido\n"); return; }
    graphics = explorer_init(boot_info);
    if (graphics) { explorer_draw(&session); text(explorer_marker()); }
    else for (unsigned int i = 0; i < ROWS * COLS; ++i) vga[i] = 0x0b20;
    text("SolOS AURORA 0.2 | kernel proprio | modo laboratorio\n");
    text("Uma proposta. Uma decisao. Um recibo.\n");
    text("Digite ajuda ou propor.\n");
    char line[48];
    unsigned int length = 0;
    int overflow = 0, after_cr = 0;
    text("aurora> ");
    for (;;) {
        int c = input();
        if (c == '\n' && after_cr) { after_cr = 0; continue; }
        after_cr = c == '\r';
        if (c == '\r' || c == '\n') {
            put('\n');
            line[length] = 0;
            if (overflow) text("linha longa; descartada\n");
            else dispatch(line);
            length = 0; overflow = 0;
            text("aurora> ");
        } else if (!overflow && (c == '\b' || c == 127) && length) {
            --length; put('\b');
        } else if (!overflow && c >= 32 && c <= 126) {
            if (length == sizeof(line) - 1) overflow = 1;
            else { line[length++] = (char)c; put((char)c); }
        }
    }
}
