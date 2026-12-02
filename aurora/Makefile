CC ?= cc
LD ?= ld
OBJCOPY ?= objcopy
HOSTCC ?= cc
QEMU ?= qemu-system-x86_64
XORRISO ?= xorriso
LLC ?= llc
BUILD ?= build
CFLAGS_KERNEL := -m32 -std=c11 -O2 -Wall -Wextra -Werror -ffreestanding \
	-fno-pie -fno-pic -fno-stack-protector -fno-asynchronous-unwind-tables \
	-mno-sse -mno-mmx -msoft-float

.PHONY: all iso test smoke smoke-vault smoke-editor smoke-conflict smoke-user run
all: $(BUILD)/aurora.elf $(BUILD)/workbench.bin
iso: $(BUILD)/solos-aurora-0.6.iso

$(BUILD):
	mkdir -p "$@"

$(BUILD)/%.o: %.S user-abi.h | $(BUILD)
	$(CC) -m32 -c "$<" -o "$@"

$(BUILD)/%.o: %.c session.h explorer.h vault.h usermode.h user-abi.h | $(BUILD)
	$(CC) $(CFLAGS_KERNEL) -c "$<" -o "$@"

$(BUILD)/aurora.elf: $(BUILD)/boot.o $(BUILD)/kernel.o $(BUILD)/session.o $(BUILD)/explorer.o $(BUILD)/vault.o $(BUILD)/usermode.o $(BUILD)/user-entry.o link.ld
	$(LD) -m elf_i386 --build-id=none -T link.ld $(filter %.o,$^) -o "$@"
	grub-file --is-x86-multiboot "$@"

$(BUILD)/workbench.bin: $(BUILD)/workbench.o
	$(OBJCOPY) --only-section=.text -O binary "$<" "$@"

$(BUILD)/solos-aurora-0.6.iso: $(BUILD)/aurora.elf $(BUILD)/workbench.bin grub.cfg
	mkdir -p "$(BUILD)/iso/boot/grub"
	cp $(BUILD)/aurora.elf $(BUILD)/workbench.bin "$(BUILD)/iso/boot/"
	cp grub.cfg "$(BUILD)/iso/boot/grub/"
	grub-mkrescue --directory=/usr/lib/grub/i386-pc --xorriso="$(XORRISO)" -o "$@.tmp" "$(BUILD)/iso"
	mv "$@.tmp" "$@"

$(BUILD)/test-session: test-session.c session.c session.h | $(BUILD)
	$(HOSTCC) -std=c11 -O2 -Wall -Wextra -Werror test-session.c session.c -o "$@"

test: $(BUILD)/test-session
	"$(BUILD)/test-session"

smoke: iso
	python3 smoke.py "$(QEMU)" "$(BUILD)/solos-aurora-0.6.iso"

smoke-vault: iso
	python3 smoke-vault.py "$(QEMU)" "$(BUILD)/solos-aurora-0.6.iso"

smoke-editor: iso
	python3 smoke-editor.py "$(QEMU)" "$(BUILD)/solos-aurora-0.6.iso"

smoke-conflict: iso
	python3 smoke-conflict.py "$(QEMU)" "$(BUILD)/solos-aurora-0.6.iso"

$(BUILD)/test-fault.o: workbench.S user-abi.h | $(BUILD)
	$(CC) -m32 -DTEST_FAULT -c "$<" -o "$@"

$(BUILD)/test-no-state.o: workbench.S user-abi.h | $(BUILD)
	$(CC) -m32 -DTEST_NO_STATE -c "$<" -o "$@"

$(BUILD)/test-%.bin: $(BUILD)/test-%.o
	$(OBJCOPY) --only-section=.text -O binary "$<" "$@"

smoke-user: $(BUILD)/aurora.elf $(BUILD)/test-fault.bin $(BUILD)/test-no-state.bin
	python3 smoke-user.py "$(QEMU)" "$(XORRISO)" "$(BUILD)" grub.cfg

run: iso
	"$(QEMU)" -machine pc,accel=tcg -m 64 -nodefaults -vga std -nic none \
	  -boot d -cdrom "$(BUILD)/solos-aurora-0.6.iso" -display none -monitor none -serial stdio

# Opt-in first Sol module; the 0.6 Assembly build stays the default.
.PHONY: test-sol iso-sol smoke-sol
test-sol:
	python3 sol/test_solc.py

$(BUILD)/workbench-sol.ll: sol/workbench.sol sol/solc.py | $(BUILD)
	python3 sol/solc.py "$<" -o "$@"

$(BUILD)/workbench-sol.o: $(BUILD)/workbench-sol.ll
	"$(LLC)" -filetype=obj -relocation-model=static "$<" -o "$@"

$(BUILD)/sol-entry.o: sol/entry.S user-abi.h | $(BUILD)
	$(CC) -m32 -c "$<" -o "$@"

$(BUILD)/workbench-sol.elf: $(BUILD)/sol-entry.o $(BUILD)/workbench-sol.o sol/module.ld
	$(LD) -m elf_i386 --build-id=none -T sol/module.ld $(filter %.o,$^) -o "$@"

$(BUILD)/workbench-sol.bin: $(BUILD)/workbench-sol.elf
	$(OBJCOPY) --only-section=.text -O binary "$<" "$@"

iso-sol: $(BUILD)/solos-aurora-0.6-sol.iso

$(BUILD)/solos-aurora-0.6-sol.iso: $(BUILD)/aurora.elf $(BUILD)/workbench-sol.bin grub.cfg
	mkdir -p "$(BUILD)/iso-sol/boot/grub"
	cp "$(BUILD)/aurora.elf" "$(BUILD)/iso-sol/boot/aurora.elf"
	cp "$(BUILD)/workbench-sol.bin" "$(BUILD)/iso-sol/boot/workbench.bin"
	cp grub.cfg "$(BUILD)/iso-sol/boot/grub/"
	grub-mkrescue --directory=/usr/lib/grub/i386-pc --xorriso="$(XORRISO)" -o "$@.tmp" "$(BUILD)/iso-sol"
	mv "$@.tmp" "$@"

smoke-sol: iso-sol
	python3 smoke.py "$(QEMU)" "$(BUILD)/solos-aurora-0.6-sol.iso"
