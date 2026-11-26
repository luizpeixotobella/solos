#include <stddef.h>
#include "usermode.h"
#include "user-abi.h"

#define PAGE 4096u
#define PRESENT 1u
#define RW 2u
#define USER 4u
#define LARGE 128u

struct descriptor_ptr { unsigned short limit; unsigned int base; } __attribute__((packed));
struct gate { unsigned short low, selector; unsigned char zero, access; unsigned short high; };
struct tss32 {
    unsigned int previous, esp0, ss0, unused[22];
    unsigned short trap, iomap;
};
_Static_assert(sizeof(struct tss32) == 104 && offsetof(struct tss32, iomap) == 102, "x86 TSS layout");
_Static_assert(sizeof(struct gate) == 8 && sizeof(struct descriptor_ptr) == 6, "x86 table layouts");

static unsigned long long gdt[] = {
    0, 0x00cf9a000000ffffull, 0x00cf92000000ffffull,
    0x00cffa000000ffffull, 0x00cff2000000ffffull, 0
};
static struct tss32 tss;
static struct gate idt[256];
static unsigned int dir[1024] __attribute__((aligned(PAGE)));
static unsigned int low[1024] __attribute__((aligned(PAGE)));
static unsigned char code[PAGE] __attribute__((aligned(PAGE)));
static unsigned char stack[PAGE] __attribute__((aligned(PAGE)));
static volatile unsigned int mailbox[1024] __attribute__((aligned(PAGE)));
static unsigned char trap_stack[PAGE] __attribute__((aligned(16)));
static int available;

extern void x86_user_tables(const struct descriptor_ptr *gdtr, const struct descriptor_ptr *idtr);
extern void (*const x86_exceptions[32])(void);
extern void x86_exit(void);
extern int x86_user_enter(const void *entry, void *top, volatile void *state);

static void install_gate(unsigned int n, void (*entry)(void), unsigned char access)
{
    unsigned int addr = (unsigned int)entry;
    idt[n] = (struct gate){addr, 0x08, 0, access, addr >> 16};
}

int usermode_init(const void *boot_info)
{
    /* One trusted GRUB module, at most one page, within reported low RAM. */
    const unsigned int *mb = boot_info;
    if (!mb || (mb[0] & 9u) != 9u || mb[5] != 1 || mb[2] < 4 * 1024 || mb[2] > 0x3ffbffu) return 0;
    unsigned int ram_end = 0x100000u + (mb[2] << 10);
    if (mb[6] < 0x1000u || (mb[6] & 3) || mb[6] > ram_end - 16) return 0;
    const unsigned int *mod = (const void *)mb[6];
    if (mod[0] < 0x100000u || mod[1] > ram_end || mod[0] >= mod[1] || mod[1] - mod[0] > PAGE) return 0;
    const unsigned char *payload = (const void *)mod[0];
    for (unsigned int i = 0; i < PAGE; ++i) code[i] = 0xcc; /* trap on falling past the image */
    for (unsigned int i = 0; i < mod[1] - mod[0]; ++i) code[i] = payload[i];

    tss.esp0 = (unsigned int)(trap_stack + sizeof trap_stack);
    tss.ss0 = 0x10;
    tss.iomap = sizeof tss; /* no user port-I/O permission bitmap */
    unsigned int base = (unsigned int)&tss;
    gdt[5] = (sizeof tss - 1) | (unsigned long long)(base & 0xffffff) << 16 |
             0x890000000000ull | (unsigned long long)(base >> 24) << 56;
    for (unsigned int i = 0; i < 32; ++i) install_gate(i, x86_exceptions[i], 0x8e);
    install_gate(SYS_EXIT_VECTOR, x86_exit, 0xee);
    const struct descriptor_ptr gdtr = {sizeof gdt - 1, (unsigned int)gdt};
    const struct descriptor_ptr idtr = {sizeof idt - 1, (unsigned int)idt};
    x86_user_tables(&gdtr, &idtr);

    /* Preserve the lab's identity map (including VGA MMIO) for ring 0.
     * Only these three disjoint low pages have the user bit in both levels. */
    for (unsigned int i = 0; i < 1024; ++i) {
        dir[i] = (i << 22) | PRESENT | RW | LARGE;
        low[i] = (i << 12) | PRESENT | RW;
    }
    low[0] = 0;
    dir[0] = (unsigned int)low | PRESENT | RW | USER;
    low[(unsigned int)code >> 12] = (unsigned int)code | PRESENT | USER;
    low[(unsigned int)stack >> 12] = (unsigned int)stack | PRESENT | RW | USER;
    low[(unsigned int)mailbox >> 12] = (unsigned int)mailbox | PRESENT | RW | USER;
    unsigned int cr;
    __asm__ volatile ("mov %%cr4, %0" : "=r"(cr));
    __asm__ volatile ("mov %0, %%cr4; mov %1, %%cr3" :: "r"(cr | (1u << 4)), "r"(dir) : "memory");
    __asm__ volatile ("mov %%cr0, %0" : "=r"(cr));
    __asm__ volatile ("mov %0, %%cr0" :: "r"(cr | (1u << 31) | (1u << 16)) : "memory");
    available = 1;
    return 1;
}

int usermode_run(void)
{
    if (!available) return -1;
    for (unsigned int i = 0; i < 1024; ++i) mailbox[i] = 0;
    for (unsigned int i = 0; i < PAGE; ++i) stack[i] = 0;
    return x86_user_enter(code, stack + PAGE, mailbox);
}

int usermode_is_open(void) { return available && mailbox[0] == WORKBENCH_OPEN; }
