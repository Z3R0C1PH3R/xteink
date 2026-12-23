# X4C dessen apps: clock, calendar, weather, glance, 2048.
# Needs a dessen checkout and FreeInk SDK beside this Makefile, plus a RISC-V GCC.

DESSEN ?= dessen
FREEINK_SDK ?= freeink-sdk
RISCV ?= $(HOME)/.platformio/packages/toolchain-riscv32-esp/bin/riscv32-esp-elf-
MARCH ?= rv32im
OUT ?= build
TTF ?= build/ttf
APPS = clock calendar weather glance 2048

APPFLAGS = -march=$(MARCH) -mabi=ilp32 -Os -ffreestanding -nostdlib -mno-relax \
           -fno-tree-loop-distribute-patterns -Wall -Wno-unused-function -Iapps -I$(DESSEN)/sdk \
           -Wno-unused-const-variable -T $(DESSEN)/sdk/app.ld \
           -Wl,--defsym=APP_MEM=1048576 -Wl,--defsym=APP_STACK=16384

RUNNER = $(DESSEN)/build/dessen

.PHONY: all runner sd test assets clean

all: $(APPS:%=$(OUT)/%.bin)

runner:
	$(MAKE) -C $(DESSEN) FREEINK_SDK=$(abspath $(FREEINK_SDK)) RUST=no RISCV=$(RISCV) build/dessen

$(DESSEN)/sdk/dessen_calls.h:
	python3 $(DESSEN)/tools/gen_api.py

$(OUT)/%.bin: apps/%.c $(wildcard apps/*.h apps/assets/*.h) $(DESSEN)/sdk/dessen.h $(DESSEN)/sdk/dessen_calls.h
	@mkdir -p $(OUT)
	$(RISCV)gcc $(APPFLAGS) $(DESSEN)/sdk/crt0.S $(DESSEN)/sdk/rt.c $< -o $(OUT)/$*.elf
	$(RISCV)objcopy -O binary $(OUT)/$*.elf $@

sd: all
	@for a in $(APPS); do mkdir -p $(OUT)/sd/plugins/$$a && cp $(OUT)/$$a.bin $(OUT)/sd/plugins/$$a/app.bin \
	  && cp apps/$$a.json $(OUT)/sd/plugins/$$a/manifest.json; done
	@ls $(OUT)/sd/plugins

test: runner all
	python3 tests/run.py $(RUNNER) $(OUT)

# Needs Pillow and the Ubuntu fonts; the headers it writes are committed.
assets:
	python3 tools/gen_assets.py $(TTF) apps/assets

clean:
	rm -rf $(OUT)
