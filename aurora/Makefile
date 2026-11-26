CC ?= cc
LD ?= ld
HOSTCC ?= cc
QEMU ?= qemu-system-x86_64
XORRISO ?= xorriso
BUILD ?= build
CFLAGS_KERNEL := -m32 -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding \
	-fno-pie -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables \
	-mno-sse -mno-mmx -msoft-float

.PHONY: all iso test smoke smoke-vault smoke-editor run
all: $(BUILD)/aurora.elf
iso: $(BUILD)/solos-aurora-0.5.iso

$(BUILD):
	mkdir -p "$@"

$(BUILD)/boot.o: boot.S | $(BUILD)
	$(CC) -m32 -c "$<" -o "$@"

$(BUILD)/%.o: %.c session.h explorer.h vault.h | $(BUILD)
	$(CC) $(CFLAGS_KERNEL) -c "$<" -o "$@"

$(BUILD)/aurora.elf: $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/session.o $(BUILD)/explorer.o $(BUILD)/vault.o link.ld
	$(LD) -m elf_i386 --build-id=none -T link.ld $(filter %.o,$^) -o "$@"
	grub-file --is-x86-multiboot "$@"

$(BUILD)/solos-aurora-0.5.iso: $(BUILD)/aurora.elf grub.cfg
	mkdir -p "$(BUILD)/iso/boot/grub"
	cp $(BUILD)/aurora.elf "$(BUILD)/iso/boot/"
	cp grub.cfg "$(BUILD)/iso/boot/grub/"
	grub-mkrescue --directory=/usr/lib/grub/i386-pc --xorriso="$(XORRISO)" -o "$@.tmp" "$(BUILD)/iso"
	mv "$@.tmp" "$@"

$(BUILD)/test-session: test-session.c session.c session.h | $(BUILD)
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror test-session.c session.c -o "$@"

test: $(BUILD)/test-session
	"$(BUILD)/test-session"

smoke: iso
	python3 smoke.py "$(QEMU)" "$(BUILD)/solos-aurora-0.5.iso"

smoke-vault: iso
	python3 smoke-vault.py "$(QEMU)" "$(BUILD)/solos-aurora-0.5.iso"

smoke-editor: iso
	python3 smoke-editor.py "$(QEMU)" "$(BUILD)/solos-aurora-0.5.iso"

run: iso
	"$(QEMU)" -machine pc,accel=tcg -m 64 -nodefaults -vga std -nic none \
	  -boot d -cdrom "$(BUILD)/solos-aurora-0.5.iso" -display none -monitor none -serial stdio
