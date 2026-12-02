#include "explorer.h"
#include "vault.h"

typedef unsigned int u32;
static volatile unsigned char *frame;
static u32 pitch;
static unsigned char rpos, gpos, bpos;
enum page { HOME, FILES, DOCS, PREVIEW, DOCUMENT, EDIT, CONFLICT, APPS, PROPOSAL, RECEIPT, JOURNAL };
static enum page page;
static char draft[DOCUMENT_MAX + 1];
static unsigned int length;
static unsigned int revision, draft_revision;

void explorer_document_changed(void) { ++revision; }

const char *explorer_draft(void) { return draft; }

static enum ui_action edit_document(const char *document)
{
    for (length = 0; document[length]; ++length) draft[length] = document[length];
    draft[length] = 0;
    draft_revision = revision;
    page = EDIT;
    return UI_REDRAW;
}

static u32 little32(const unsigned char *p)
{
    return p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24;
}

int explorer_init(const void *boot_info)
{
    const unsigned char *p = boot_info;
    if (!p || !(little32(p) & (1u << 12))) return 0;
    /* Multiboot 1 framebuffer metadata. Limit this lab to 800x600 RGB888. */
    u32 base = little32(p + 88);
    pitch = little32(p + 96);
    if (!base || little32(p + 92) || little32(p + 100) != 800 || little32(p + 104) != 600 ||
        p[108] != 32 || p[109] != 1 || pitch < 3200 || pitch > 8192 ||
        (base & 3) || (pitch & 3) || base > ~0u - 600 * pitch) return 0;
    rpos = p[112]; gpos = p[114]; bpos = p[116];
    if (p[113] != 8 || p[115] != 8 || p[117] != 8 || rpos > 24 || gpos > 24 || bpos > 24 ||
        ((rpos | gpos | bpos) & 7) || rpos == gpos || rpos == bpos || gpos == bpos) return 0;
    frame = (void *)base;
    return 1;
}

static void rect(unsigned int x, unsigned int y, unsigned int w, unsigned int h, u32 rgb)
{
    if (x >= 800 || y >= 600) return;
    if (w > 800 - x) w = 800 - x;
    if (h > 600 - y) h = 600 - y;
    const u32 color = ((rgb >> 16) & 255) << rpos | ((rgb >> 8) & 255) << gpos | (rgb & 255) << bpos;
    for (u32 j = 0; j < h; ++j) {
        volatile u32 *dest = (void *)(frame + (y + j) * pitch + x * 4);
        for (u32 i = 0; i < w; ++i) dest[i] = color;
    }
}

/* Small original 5x7 uppercase glyph set; one number per bitmap row. */
static const unsigned char font[36][7] = {
    {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
    {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
    {14,17,16,23,17,17,15},{17,17,17,31,17,17,17},{31,4,4,4,4,4,31},
    {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
    {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
    {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
    {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
    {17,17,17,17,17,10,4},{17,17,17,21,21,27,17},{17,17,10,4,10,17,17},
    {17,17,10,4,4,4,4},{31,1,2,4,8,16,31},
    {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
    {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
    {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
    {14,17,17,15,1,1,14}
};

/* Printable ASCII for the editor, preserving case and punctuation. */
static const unsigned char lower[26][7] = {
    {0,0,14,1,15,17,15},{16,16,22,25,17,17,30},{0,0,14,17,16,17,14},
    {1,1,13,19,17,17,15},{0,0,14,17,31,16,14},{6,8,8,30,8,8,8},
    {0,0,15,17,15,1,14},{16,16,22,25,17,17,17},{4,0,12,4,4,4,14},
    {2,0,6,2,2,18,12},{16,16,18,20,24,20,18},{12,4,4,4,4,4,14},
    {0,0,26,21,21,21,21},{0,0,22,25,17,17,17},{0,0,14,17,17,17,14},
    {0,0,30,17,30,16,16},{0,0,15,17,15,1,1},{0,0,22,25,16,16,16},
    {0,0,15,16,14,1,30},{8,8,30,8,8,9,6},{0,0,17,17,17,19,13},
    {0,0,17,17,17,10,4},{0,0,17,17,21,21,10},{0,0,17,10,4,10,17},
    {0,0,17,17,15,1,14},{0,0,31,2,4,8,31}
};
static const unsigned char punctuation[95][7] = {
    ['!'-32]={4,4,4,4,4,0,4}, ['"'-32]={10,10,10}, ['#'-32]={10,10,31,10,31,10,10},
    ['$'-32]={4,15,20,14,5,30,4}, ['%'-32]={25,25,2,4,8,19,19}, ['&'-32]={12,18,20,8,21,18,13},
    ['\''-32]={4,4,8}, ['('-32]={2,4,8,8,8,4,2}, [')'-32]={8,4,2,2,2,4,8},
    ['*'-32]={0,21,14,31,14,21}, ['+'-32]={0,4,4,31,4,4}, [','-32]={0,0,0,0,0,4,8},
    ['-'-32]={0,0,0,14}, ['.'-32]={0,0,0,0,0,0,4}, ['/'-32]={1,1,2,4,8,16,16},
    [':'-32]={0,0,4,0,0,4}, [';'-32]={0,0,4,0,0,4,8}, ['<'-32]={1,2,4,8,4,2,1},
    ['='-32]={0,0,31,0,31}, ['>'-32]={16,8,4,2,4,8,16}, ['?'-32]={14,17,1,2,4,0,4},
    ['@'-32]={14,17,23,21,23,16,14}, ['['-32]={14,8,8,8,8,8,14}, ['\\'-32]={16,16,8,4,2,1,1},
    [']'-32]={14,2,2,2,2,2,14}, ['^'-32]={4,10,17}, ['_'-32]={0,0,0,0,0,0,31},
    ['`'-32]={8,4}, ['{'-32]={3,4,4,8,4,4,3}, ['|'-32]={4,4,4,4,4,4,4},
    ['}'-32]={24,4,4,2,4,4,24}, ['~'-32]={0,0,9,22}
};

static void label(unsigned int x, unsigned int y, int size, u32 color, const char *s)
{
    for (; *s; ++s, x += 6u * (unsigned int)size) {
        char ch = *s;
        const unsigned char *glyph;
        if (ch >= 'A' && ch <= 'Z') glyph = font[ch - 'A'];
        else if (ch >= 'a' && ch <= 'z') glyph = lower[ch - 'a'];
        else if (ch >= '0' && ch <= '9') glyph = font[26 + ch - '0'];
        else if (ch >= 32 && ch <= 126) glyph = punctuation[ch - 32];
        else continue;
        for (int j = 0; j < 7; ++j)
            for (int i = 0; i < 5; ++i)
                if (glyph[j] & (16 >> i)) rect(x + i * size, y + j * size, size, size, color);
    }
}

/* Save and restore the pixels under the pointer, avoiding full-screen redraws on motion. */
static int cursor_x, cursor_y, cursor_on;
static u32 saved[12][9];

static volatile u32 *pixel(int x, int y)
{
    return (void *)(frame + y * pitch + x * 4);
}

static void paint_pointer(int restore)
{
    for (int j = 0; j < 12 && cursor_y + j < 600; ++j)
        for (int i = 0; i < 9 && cursor_x + i < 800; ++i) {
            if (i > j / 2 + 1) continue;
            volatile u32 *dst = pixel(cursor_x + i, cursor_y + j);
            if (restore) *dst = saved[j][i];
            else {
                saved[j][i] = *dst;
                *dst = (i == 0 || i == j / 2 + 1 || j == 11) ? 0 :
                    (255u << rpos) | (255u << gpos) | (255u << bpos);
            }
        }
}

void explorer_pointer(int x, int y)
{
    if (cursor_on) paint_pointer(1);
    cursor_x = x; cursor_y = y; cursor_on = 1;
    paint_pointer(0);
}

static const char *const demo[] = {
    "Ola do SolOS Aurora.", "Este texto vive na imagem de boot.", "Nao foi lido do disco do computador."
};

#define FG 0xecf4fc
#define MUTED 0xa9bdd5
#define MINT 0x79e5c1

static void card(u32 y, const char *headline, const char *subtitle)
{
    rect(222, y, 548, 85, 0x1d3048);
    rect(222, y, 4, 85, MINT);
    label(244, y + 16, 3, FG, headline);
    label(244, y + 52, 2, MUTED, subtitle);
}

void explorer_draw(const struct session *s, const char *document, int on_disk)
{
    rect(0, 0, 800, 600, 0x101928);
    rect(0, 0, 190, 600, 0x152336);
    rect(0, 0, 800, 5, MINT);
    label(24, 41, 4, FG, "SOLOS");
    label(24, 81, 2, MINT, "AURORA 0.6");
    int tab = page == HOME ? 0 : page <= EDIT ? 1 : page == JOURNAL ? 3 : 2;
    for (int i = 0; i < 4; ++i) {
        u32 y = 148 + i * 55;
        if (tab == i) rect(16, y - 12, 158, 42, 0x2a4663);
        label(27, y, 2, tab == i ? MINT : FG,
            i == 0 ? "1 INICIO" : i == 1 ? "2 ARQUIVOS" : i == 2 ? "3 APPS" : "4 DIARIO");
    }
    label(24, 553, 2, MUTED, "SEM REDE");
    label(222, 41, 2, MINT, "EXPLORER NATIVO / LAB");
    rect(222, 74, 548, 2, 0x2b415a);
    const char *heading = "Inicio";
    if (page == FILES) heading = "Arquivos";
    else if (page == DOCS) heading = "Documentos";
    else if (page == PREVIEW) heading = "Boas-vindas.txt";
    else if (page == DOCUMENT || page == EDIT) heading = "Meu documento";
    else if (page == JOURNAL) heading = "Diario de recibos";
    else if (page >= APPS) heading = "Bancada";
    label(222, 106, 4, FG, heading);
    switch (page) {
    case HOME: card(172, "Seu SolOS", "Um Explorer que roda no kernel Aurora.");
               card(275, "Experimente", "2 para arquivos. 3 para a Bancada."); break;
    case FILES: card(172, "Documentos /", "Enter para abrir a pasta de exemplo."); break;
    case DOCS: card(172, "Boas-vindas.txt", "Enter para ler. Somente leitura.");
               card(275, "Meu documento", "Clique ou D para abrir seu documento."); break;
    case PREVIEW:
        rect(222, 172, 548, 236, 0x1d3048);
        for (unsigned int i = 0; i < sizeof(demo) / sizeof(*demo); ++i)
            label(244, 202 + i * 35, 2, FG, demo[i]);
        break;
    case DOCUMENT:
    case EDIT:
        rect(222, 172, 548, 82, 0x1d3048);
        label(244, 192, 2, FG, page == EDIT ? draft : *document ? document : "(vazio)");
        if (page == EDIT) {
            rect(244 + 12 * length, 211, 10, 2, MINT);
            label(244, 228, 2, MUTED, length == DOCUMENT_MAX ? "Limite de 40 caracteres" : "Rascunho - ate 40 caracteres ASCII");
            rect(222, 275, 263, 70, 0x21604f);
            rect(507, 275, 263, 70, 0x713b4c);
            label(243, 299, 2, FG, "Enter Salvar");
            label(528, 299, 2, FG, "Esc Cancelar");
        } else {
            label(244, 228, 2, MINT, on_disk ? "Em DISCO" : "Em RAM - nao persistido");
            card(275, "Editar", "Clique ou Enter para editar.");
        }
        break;
    case CONFLICT:
        card(172, "Conflito de versoes", "Outro salvamento alterou o documento.");
        card(275, "Reabrir atual", "Enter reabre; Esc descarta o rascunho.");
        break;
    case APPS: card(172, "Abrir Bancada", "Clique ou Enter para propor."); break;
    case PROPOSAL: card(172, "Abrir Bancada", "Capacidade app.open.safe");
                   rect(222, 275, 263, 70, 0x21604f);
                   rect(507, 275, 263, 70, 0x713b4c);
                   label(243, 299, 3, FG, "A APROVAR");
                   label(528, 299, 3, FG, "N NEGAR"); break;
    case RECEIPT:
        if (s->phase == RESOLVED) card(172, "Bancada aberta", "Modo usuario - estado relido");
        else if (s->phase == DENIED) card(172, "Abertura negada", "Nenhuma acao foi executada.");
        else card(172, "Sem confirmacao", "A abertura nao foi verificada.");
        card(275, "Ver Diario", "Clique ou 4 para conferir os recibos.");
        break;
    case JOURNAL:
        if (!s->count) card(172, "Sem recibos", "Abra Apps para experimentar a Bancada.");
        for (unsigned int i = 0; i < s->count; ++i) {
            const struct entry *e = journal_at(s, i);
            char id[11]; unsigned int n = e->id, end = 10;
            id[end] = 0;
            do { id[--end] = '0' + n % 10; n /= 10; } while (n);
            u32 y = 172 + i * 78;
            rect(222, y, 548, 66, 0x1d3048);
            label(239, y + 14, 2, MINT, "RECIBO");
            label(332, y + 14, 2, MINT, id + end);
            label(239, y + 39, 2, FG, e->outcome == DENIED ? "NEGADA - NAO EXECUTADA" :
                e->outcome == RESOLVED ? "ABERTURA VERIFICADA" : "ABERTURA NAO VERIFICADA");
        }
        label(222, 501, 2, MUTED, "ULTIMOS 4 RESULTADOS");
        break;
    }
    label(222, 550, 2, MUTED, page == EDIT ? "Backspace apaga o ultimo caractere" :
        "1 A 4 NAVEGAR   ENTER ABRIR   ESC VOLTAR");
    if (cursor_on) paint_pointer(0);
}

const char *explorer_marker(void)
{
    static const char *const markers[] = {
        "UI:HOME\n", "UI:FILES\n", "UI:DOCS\n", "UI:PREVIEW Boas-vindas.txt\n",
        "UI:DOCUMENT\n", "UI:EDIT\n", "UI:CONFLICT\n", "UI:APPS\n", "UI:PROPOSAL\n", "UI:RECEIPT\n", "UI:JOURNAL\n"
    };
    return markers[page];
}

enum ui_action explorer_key(int key, const char *document)
{
    if (page == EDIT) {
        if (key == 27) { page = DOCUMENT; return UI_REDRAW; }
        if (key == '\n') { if (draft_revision != revision) { page = CONFLICT; return UI_REDRAW; } page = DOCUMENT; return UI_SAVE_DOCUMENT; }
        if (key == '\b' && length) draft[--length] = 0;
        else if (key >= 32 && key <= 126 && length < DOCUMENT_MAX) {
            draft[length++] = (char)key;
            draft[length] = 0;
        } else return UI_NONE;
        return UI_REDRAW;
    }
    if (page == CONFLICT) {
        if (key == 27) { page = DOCUMENT; return UI_REDRAW; }
        if (key == '\n') return edit_document(document);
        return UI_NONE;
    }
    if (page == PROPOSAL) {
        if (key == 'a' || key == 'A') { page = RECEIPT; return UI_APPROVE; }
        if (key == 'n' || key == 'N' || key == 27) { page = RECEIPT; return UI_DENY; }
        return UI_NONE;
    }
    if (key == '1') page = HOME;
    else if (key == '2') page = FILES;
    else if (key == '3') page = APPS;
    else if (key == '4') page = JOURNAL;
    else if (page == DOCS && (key == 'd' || key == 'D')) page = DOCUMENT;
    else if (key == 27) page = (page == PREVIEW || page == DOCUMENT) ? DOCS : page == DOCS ? FILES : page == RECEIPT ? APPS : HOME;
    else if (key == '\n') {
        if (page == FILES) page = DOCS;
        else if (page == DOCS) page = PREVIEW;
        else if (page == DOCUMENT) return edit_document(document);
        else if (page == APPS) { page = PROPOSAL; return UI_PROPOSE; }
        else if (page == RECEIPT) page = APPS;
        else return UI_NONE;
    } else return UI_NONE;
    return UI_REDRAW;
}

static int hits(int x, int y, int left, int top, int w, int h)
{
    return x >= left && x < left + w && y >= top && y < top + h;
}

enum ui_action explorer_click(int x, int y, const char *document)
{
    if (page == EDIT) {
        if (hits(x, y, 222, 275, 263, 70)) return explorer_key('\n', document);
        if (hits(x, y, 507, 275, 263, 70)) return explorer_key(27, document);
        return UI_NONE;
    }
    if (page == CONFLICT && hits(x, y, 222, 275, 548, 85)) return explorer_key('\n', document);
    if (page == PROPOSAL) {
        if (hits(x, y, 222, 275, 263, 70)) return explorer_key('a', document);
        if (hits(x, y, 507, 275, 263, 70)) return explorer_key('n', document);
        return UI_NONE;
    }
    for (int i = 0; i < 4; ++i)
        if (hits(x, y, 16, 136 + i * 55, 158, 42)) return explorer_key('1' + i, document);
    if (page == RECEIPT && hits(x, y, 222, 275, 548, 85)) return explorer_key('4', document);
    if (hits(x, y, 222, 275, 548, 85)) {
        if (page == DOCS) return explorer_key('d', document);
        if (page == DOCUMENT) return edit_document(document);
    }
    if (hits(x, y, 222, 172, 548, 85)) return explorer_key('\n', document);
    return UI_NONE;
}
