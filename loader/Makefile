# Build ML6 Core (one-shot drop-in loader + persistent LAN hot-reload daemon)
G6_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
PS5_HOST ?=
PS5_PORT ?= 9021

ifneq ($(wildcard $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk),)
include $(PS5_PAYLOAD_SDK)/toolchain/prospero.mk
else ifneq ($(or $(filter-out clean,$(MAKECMDGOALS)),$(if $(MAKECMDGOALS),,all)),)
$(error ps5-payload-sdk not found at '$(PS5_PAYLOAD_SDK)': set PS5_PAYLOAD_SDK)
endif

need_host = $(if $(PS5_HOST),,$(error set PS5_HOST=<PS5 IP address>))

CFLAGS := -Wall -Wextra -Werror -Os -I$(G6_ROOT)/include -Isrc
RT_CFLAGS := -Oz -fomit-frame-pointer -fPIE -ffreestanding -fno-stack-protector \
             -fno-asynchronous-unwind-tables -fno-unwind-tables \
             -fno-plt -fno-jump-tables -mno-red-zone -mno-sse -mno-sse2 \
             -I$(G6_ROOT)/include -Wall -Wextra -Werror

ifneq ($(filter clean,$(MAKECMDGOALS)),)
ifneq ($(filter-out clean,$(MAKECMDGOALS)),)
.NOTPARALLEL:
BLOB_CLEAN_DEP := clean
endif
endif

all: gta6_modloader.elf gta6_modloader_daemon.elf

src/g6_hub_rt_blob.h: $(BLOB_CLEAN_DEP) Makefile src/g6_hub_rt.c src/g6_hub_shared.h $(G6_ROOT)/include/gta6/plugin.h $(G6_ROOT)/include/gta6/memory_map.h $(G6_ROOT)/include/gta6/settings_bridge.h g6_hub_rt.ld
	$(CC) $(RT_CFLAGS) -c src/g6_hub_rt.c -o g6_hub_rt.o
	python3 $(G6_ROOT)/tools/gta6_xom_check.py g6_hub_rt.o --max-text 16384
	$(LD) --static -e g6_hub_pad_entry -T g6_hub_rt.ld --build-id=none -o g6_hub_rt.elf g6_hub_rt.o
	$(OBJCOPY) -O binary -j .text g6_hub_rt.elf g6_hub_rt.bin
	@echo "Hub XOM blob size: $$(wc -c < g6_hub_rt.bin) / 16384 bytes"
	{ echo '/* Auto-generated from g6_hub_rt.c */'; \
	  echo 'static const uint8_t G6_HUB_RT_BLOB[] = {'; \
	  od -An -tx1 -v g6_hub_rt.bin | awk '{ for (i=1; i<=NF; i++) printf "0x%s,", $$i; printf "\n"; }'; \
	  echo '};'; } > $@
	rm -f g6_hub_rt.o g6_hub_rt.elf g6_hub_rt.bin

gta6_modloader.elf: src/g6_hub_rt_blob.h src/gta6_modloader.c src/g6_patch.c src/g6_patch.h src/g6_script.c src/g6_script.h src/ptwalk.c src/g6_hub_shared.h $(G6_ROOT)/include/gta6/plugin.h $(G6_ROOT)/include/gta6/memory_map.h $(G6_ROOT)/include/gta6/settings_bridge.h $(G6_ROOT)/include/gta6/script_vm.h $(G6_ROOT)/include/gta6/mesh_swap.h $(G6_ROOT)/include/gta6/ptwalk.h
	$(CC) $(CFLAGS) -o $@ src/gta6_modloader.c src/g6_patch.c src/g6_script.c src/ptwalk.c

gta6_modloader_daemon.elf: src/g6_hub_rt_blob.h src/gta6_modloader.c src/g6_patch.c src/g6_patch.h src/g6_script.c src/g6_script.h src/ptwalk.c src/g6_hub_shared.h $(G6_ROOT)/include/gta6/plugin.h $(G6_ROOT)/include/gta6/memory_map.h $(G6_ROOT)/include/gta6/settings_bridge.h $(G6_ROOT)/include/gta6/script_vm.h $(G6_ROOT)/include/gta6/mesh_swap.h $(G6_ROOT)/include/gta6/ptwalk.h
	$(CC) $(CFLAGS) -DG6_DAEMON_MODE -o $@ src/gta6_modloader.c src/g6_patch.c src/g6_script.c src/ptwalk.c

deploy: gta6_modloader.elf
	$(need_host)python3 $(G6_ROOT)/tools/gta6_deploy.py $(PS5_HOST) $< --port $(PS5_PORT)

deploy-daemon: gta6_modloader_daemon.elf
	$(need_host)python3 $(G6_ROOT)/tools/gta6_deploy.py $(PS5_HOST) $< --port $(PS5_PORT)

clean:
	rm -f gta6_modloader.elf gta6_modloader_daemon.elf g6_hub_rt.o g6_hub_rt.elf g6_hub_rt.bin src/g6_hub_rt_blob.h

.PHONY: all deploy deploy-daemon clean
