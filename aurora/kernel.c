#include "session.h"
#include "explorer.h"
#include "vault.h"
#include "usermode.h"

#define COM1 0x3f8
#define COLS 80u
#define ROWS 25u

static volatile unsigned short *const vga = (void *)0xb8000;
static unsigned int col, row;
static struct session session;
static struct vault vault;
static char document[DOCUMENT_MAX + 1];
static int saved, document_on_disk;
static int workbench_exit;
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

static int controller_write(unsigned short port, unsigned char value)
{
    for (unsigned int i = 0; i < 100000; ++i)
        if (!(inb(0x64) & 2)) { outb(port, value); return 1; }
    return 0;
}

static int controller_read(int auxiliary)
{
    for (unsigned int i = 0; i < 100000; ++i) {
        unsigned char status = inb(0x64);
        if (status & 1) {
            int value = inb(0x60);
            if (!(status & 0xc0) && !!(status & 0x20) == auxiliary) return value;
        }
    }
    return -1;
}

static int mouse_ready;
static int mouse_x = 400, mouse_y = 300;

static int mouse_init(void)
{
    /* The BIOS has initialized i8042; enable AUX but keep IRQ12 off for polling. */
    for (unsigned int i = 0; i < 32 && (inb(0x64) & 1); ++i) (void)inb(0x60);
    if (!controller_write(0x64, 0xa8) || !controller_write(0x64, 0x20)) return 0;
    int config = controller_read(0);
    if (config < 0 || !controller_write(0x64, 0x60) ||
        !controller_write(0x60, config & ~0x22)) return 0;
    if (!controller_write(0x64, 0xd4) || !controller_write(0x60, 0xf6) ||
        controller_read(1) != 0xfa) return 0;
    return controller_write(0x64, 0xd4) && controller_write(0x60, 0xf4) && controller_read(1) == 0xfa;
}

/* Both consoles commit through the same snapshot path. */
static void save_document(const char *source)
{
    unsigned int i = 0;
    while (source[i]) { document[i] = source[i]; ++i; }
    document[i] = 0;
    explorer_document_changed();
    document_on_disk = vault_save(&vault, &session, document);
    text(document_on_disk ? "documento salvo em DISCO\n" : "documento apenas em RAM\n");
    if (graphics) explorer_draw(&session, document, document_on_disk);
}

static void apply_action(enum ui_action action)
{
    if (action == UI_NONE) return;
    if (action == UI_PROPOSE) dispatch("propor");
    else if (action == UI_APPROVE) dispatch("aprovar");
    else if (action == UI_DENY) dispatch("negar");
    else if (action == UI_SAVE_DOCUMENT) save_document(explorer_draft());
    if (action != UI_SAVE_DOCUMENT) explorer_draw(&session, document, document_on_disk);
    text(explorer_marker());
    if (equal(explorer_marker(), "UI:JOURNAL\n")) {
        for (unsigned int i = 0; i < session.count; ++i) {
            const struct entry *e = journal_at(&session, i);
            text("DIARIO #"); number(e->id); put(' '); text(phase_name(e->outcome)); put('\n');
        }
    }
}

static int clamp(int n, int max) { return n < 0 ? 0 : n > max ? max : n; }

static void mouse_byte(unsigned char value)
{
    static unsigned char data[3];
    static unsigned int offset;
    static int left;
    if (!offset && !(value & 8)) return;
    data[offset++] = value;
    if (offset != 3) return;
    offset = 0;
    if (!(data[0] & 0xc0)) {
        int dx = data[1] - ((data[0] & 0x10) ? 256 : 0);
        int dy = data[2] - ((data[0] & 0x20) ? 256 : 0);
        mouse_x = clamp(mouse_x + dx, 799);
        mouse_y = clamp(mouse_y - dy, 599);
        if (dx || dy) explorer_pointer(mouse_x, mouse_y);
    }
    if (!left && (data[0] & 1)) apply_action(explorer_click(mouse_x, mouse_y, document));
    left = data[0] & 1;
}

/* PC BIOS PS/2, translated set 1. Serial keeps the original console. */
static int input(void)
{
    static const char keys[128] = {
        [0x02]='1', [0x03]='2', [0x04]='3', [0x05]='4', [0x06]='5', [0x07]='6', [0x08]='7', [0x09]='8', [0x0a]='9', [0x0b]='0',
        [0x0c]='-', [0x0d]='=', [0x01]=27, [0x0e]='\b', [0x1c]='\n', [0x39]=' ',
        [0x1a]='[', [0x1b]=']', [0x27]=';', [0x28]='\'', [0x29]='`', [0x2b]='\\',
        [0x33]=',', [0x34]='.', [0x35]='/',
        [0x10]='q', [0x11]='w', [0x12]='e', [0x13]='r', [0x14]='t',
        [0x15]='y', [0x16]='u', [0x17]='i', [0x18]='o', [0x19]='p',
        [0x1e]='a', [0x1f]='s', [0x20]='d', [0x21]='f', [0x22]='g',
        [0x23]='h', [0x24]='j', [0x25]='k', [0x26]='l',
        [0x2c]='z', [0x2d]='x', [0x2e]='c', [0x2f]='v', [0x30]='b',
        [0x31]='n', [0x32]='m'
    };
    static const char shifted[128] = {
        [0x02]='!', [0x03]='@', [0x04]='#', [0x05]='$', [0x06]='%', [0x07]='^',
        [0x08]='&', [0x09]='*', [0x0a]='(', [0x0b]=')', [0x0c]='_', [0x0d]='+',
        [0x1a]='{', [0x1b]='}', [0x27]=':', [0x28]='"', [0x29]='~', [0x2b]='|',
        [0x33]='<', [0x34]='>', [0x35]='?'
    };
    static int extended, pause_bytes, left_shift, right_shift, enter_down;
    for (;;) {
        unsigned char uart = inb(COM1 + 5);
        if (uart != 0xff && (uart & 1)) return inb(COM1);
        unsigned char status = inb(0x64);
        if (status & 1) {
            unsigned char scan = inb(0x60);
            if (status & 0xc0) continue;
            if (status & 0x20) { if (mouse_ready) mouse_byte(scan); continue; }
            if (pause_bytes) { --pause_bytes; continue; }
            if (scan == 0xe1) { pause_bytes = 5; extended = 0; continue; }
            if (scan == 0xe0) { extended = 1; continue; }
            if (extended) { extended = 0; continue; }
            if ((scan & 127) == 0x2a) left_shift = scan < 128;
            if ((scan & 127) == 0x36) right_shift = scan < 128;
            if ((scan & 127) == 0x1c) {
                if (scan < 128 && enter_down) continue;
                enter_down = scan < 128;
            }
            if (scan < 128 && keys[scan]) {
                int key = keys[scan];
                if (left_shift || right_shift) {
                    if (key >= 'a' && key <= 'z') key -= 'a' - 'A';
                    else if (shifted[scan]) key = shifted[scan];
                }
                if (!graphics) return key;
                apply_action(explorer_key(key, document));
            }
        }
        __asm__ volatile ("pause");
    }
}

static void open_app(void *context)
{
    int *exit_code = context;
    *exit_code = usermode_run();
    if (*exit_code > 0) {
        text("APP:BANCADA falha x86 #"); number((unsigned int)*exit_code - 1); put('\n');
    } else if (*exit_code < 0) text("APP:BANCADA indisponivel\n");
    else text("APP:BANCADA retornou do modo usuario\n");
}

static int read_app(void *context)
{
    if (*(const int *)context != 0 || !usermode_is_open()) return 0;
    text("\n[ Bancada | app nativo 01 ]\n");
    text("Estado publicado pelo app em modo usuario e relido pelo kernel.\n\n");
    return 1;
}

static const struct workbench app = { &workbench_exit, open_app, read_app };

static void receipt(void)
{
    text("recibo #"); number(session.id);
    text(" | app.open.safe | "); text(phase_name(session.phase));
    text(" | app.state.read="); text(session.phase == RESOLVED ? "open" :
        session.phase == FAILED ? "not-open" : "nao-executado");
    text(saved ? " | DISCO\n" : " | RAM\n");
}

static void dispatch(const char *line)
{
    if (equal(line, "documento")) {
        text("documento: "); text(*document ? document : "(vazio)"); put('\n');
    } else if (line[0] == 's' && line[1] == 'a' && line[2] == 'l' &&
               line[3] == 'v' && line[4] == 'a' && line[5] == 'r' && line[6] == ' ') {
        const char *source = line + 7;
        unsigned int len = 0;
        while (source[len]) ++len;
        if (!len || len > DOCUMENT_MAX) text("use salvar seguido de 1 a 40 caracteres ASCII\n");
        else save_document(source);
    } else if (equal(line, "diario")) {
        for (unsigned int i = 0; i < session.count; ++i) {
            const struct entry *e = journal_at(&session, i);
            text("DIARIO #"); number(e->id); put(' '); text(phase_name(e->outcome)); put('\n');
        }
    } else if (equal(line, "ajuda")) {
        text("ajuda | propor | aprovar | negar | estado | recibo | diario | documento | salvar TEXTO\n");
    } else if (equal(line, "estado")) {
        text("estado: "); text(phase_name(session.phase));
        text(" | aberturas verificadas: "); number(session.openings); put('\n');
    } else if (equal(line, "recibo")) {
        if (session.phase == IDLE || session.phase == PENDING) text("sem recibo da proposta atual\n");
        else receipt();
    } else if (equal(line, "propor")) {
        enum result result = propose(&session);
        if (result == OK) {
            text("proposta #"); number(session.id);
            text(": abrir Bancada [app.open.safe]\n");
            text("aguardando decisao: aprovar ou negar\n");
        } else if (result == BUSY) text("ja existe proposta pendente\n");
        else text("limite de propostas atingido\n");
    } else if (equal(line, "aprovar") || equal(line, "negar")) {
        if (decide(&session, equal(line, "aprovar"), &app) == NO_PENDING)
            text("nenhuma proposta pendente\n");
        else {
            saved = vault_save(&vault, &session, document);
            if (saved && !document_on_disk) {
                document_on_disk = 1;
                if (graphics) explorer_draw(&session, document, document_on_disk);
            }
            receipt();
        }
    } else if (*line) text("comando desconhecido; use ajuda\n");
}

void kernel_main(unsigned int magic, const void *boot_info)
{
    serial_init();
    if (magic != 0x2badb002) { text("boot Multiboot invalido\n"); return; }
    int storage = vault_load(&vault, &session, document);
    document_on_disk = storage && vault.generation != 0;
    int app_ready = usermode_init(boot_info);
    graphics = explorer_init(boot_info);
    if (graphics) {
        explorer_draw(&session, document, document_on_disk);
        mouse_ready = mouse_init();
        if (mouse_ready) explorer_pointer(mouse_x, mouse_y);
        text(mouse_ready ? "PS2:MOUSE\n" : "PS2:KEYBOARD ONLY\n");
        text(explorer_marker());
    }
    else for (unsigned int i = 0; i < ROWS * COLS; ++i) vga[i] = 0x0b20;
    text("SolOS AURORA 0.6 | kernel proprio | modo laboratorio\n");
    text(app_ready ? "BANCADA:MODO USUARIO\n" : "BANCADA:INDISPONIVEL\n");
    text(storage ? "ARMAZENAMENTO:DISCO\n" : "ARMAZENAMENTO:RAM\n");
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
