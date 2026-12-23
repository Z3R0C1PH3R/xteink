# X4C dessen apps: clock, calendar, weather, glance, 2048.
# Needs a dessen checkout and FreeInk SDK beside this Makefile, plus a RISC-V GCC.

DESSEN ?= dessen
FREEINK_SDK ?= freeink-sdk
RISCV ?= $(HOME)/.platformio/packages/toolchain-riscv32-esp/bin/riscv32-esp-elf-
MARCH ?= rv32im
OUT ?= build
APPS = clock calendar weather glance 2048

APPFLAGS = -march=$(MARCH) -mabi=ilp32 -Os -ffreestanding -nostdlib -mno-relax \
           -fno-tree-loop-distribute-patterns -Wall -Wno-unused-function -Iapps -I$(DESSEN)/sdk \
           -T $(DESSEN)/sdk/app.ld

RUNNER = $(DESSEN)/build/dessen

.PHONY: all runner sd test clean

all: $(APPS:%=$(OUT)/%.bin)

runner:
	$(MAKE) -C $(DESSEN) FREEINK_SDK=$(abspath $(FREEINK_SDK)) RUST=no RISCV=$(RISCV) build/dessen

$(DESSEN)/sdk/dessen_calls.h:
	python3 $(DESSEN)/tools/gen_api.py

$(OUT)/%.bin: apps/%.c apps/ui.h apps/weather.h $(DESSEN)/sdk/dessen.h $(DESSEN)/sdk/dessen_calls.h
	@mkdir -p $(OUT)
	$(RISCV)gcc $(APPFLAGS) $(DESSEN)/sdk/crt0.S $(DESSEN)/sdk/rt.c $< -o $(OUT)/$*.elf
	$(RISCV)objcopy -O binary $(OUT)/$*.elf $@

sd: all
	@for a in $(APPS); do mkdir -p $(OUT)/sd/plugins/$$a && cp $(OUT)/$$a.bin $(OUT)/sd/plugins/$$a/app.bin \
	  && cp apps/$$a.json $(OUT)/sd/plugins/$$a/manifest.json; done
	@ls $(OUT)/sd/plugins

test: runner all
	DESSEN_NOW=1798036200 DESSEN_BOARD=buttons DESSEN_SCREEN=480x800 \
	  sh tests/run.sh $(RUNNER) $(OUT)

clean:
	rm -rf $(OUT)
