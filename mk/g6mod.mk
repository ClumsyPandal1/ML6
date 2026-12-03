# Reusable 3-line Makefile include for building GTA VI PS5 (.g6mod) plugins!
#
# Usage in your mod's Makefile:
#   MOD_NAME := my_cool_mod
#   MOD_SRCS := my_cool_mod.c
#   include /path/to/ml6/mk/g6mod.mk
#
# Targets:
#   make            -> builds $(MOD_NAME).g6mod and runs PS5 XOM safety audit
#   make push       -> hot-pushes $(MOD_NAME).g6mod to running ML6 Core (<0.2s!)
#   make clean      -> removes build artifacts

G6_ROOT := $(abspath $(dir $(lastword $(MAKEFILE_LIST)))/..)
GTA6_SDK_ROOT ?= $(G6_ROOT)
PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
PS5_HOST ?=
ifneq ($(filter push deploy deploy-% watch,$(MAKECMDGOALS)),)
ifeq ($(strip $(PS5_HOST)),)
$(error PS5_HOST is required for push/deploy/watch; set PS5_HOST=<console-ip>)
endif
endif
PS5_MOD_PORT ?= 9096
# The watcher launches make again; preserve the selected SDK for those rebuilds.
export PS5_PAYLOAD_SDK

G6_CC  := $(PS5_PAYLOAD_SDK)/bin/prospero-clang
G6_LD  := $(PS5_PAYLOAD_SDK)/bin/ld.lld
G6_PY  := python3

# Verified zero-GOT, freestanding, XOM-safe split-section flags (clang 23.1.5 / PS5)
G6_MOD_CFLAGS := -Oz -fPIE -fplt -fdirect-access-external-data \
                 -fvisibility=hidden -fvisibility-nodllstorageclass=hidden \
                 -fno-semantic-interposition -ffreestanding -fno-stack-protector \
                 -fno-asynchronous-unwind-tables -fno-unwind-tables \
                 -mno-red-zone -fno-builtin -MMD -MP -I$(G6_ROOT)/include \
                 -Wall -Wextra -Werror $(EXTRA_CFLAGS)

MOD_OBJS := $(MOD_SRCS:.c=.g6.o)
MOD_OUT  := $(MOD_NAME).g6mod

all: $(MOD_OUT)

%.g6.o: %.c Makefile $(G6_ROOT)/mk/g6mod.mk
	$(G6_CC) $(G6_MOD_CFLAGS) -c $< -o $@

$(MOD_OUT): $(MOD_OBJS) Makefile $(G6_ROOT)/mk/g6mod.mk $(G6_ROOT)/loader/g6mod_r.ld $(GTA6_SDK_ROOT)/tools/gta6_xom_check.py
	$(G6_LD) -m elf_x86_64 -r -T $(G6_ROOT)/loader/g6mod_r.ld -o $@ $(MOD_OBJS)
	$(G6_PY) $(G6_ROOT)/tools/gta6_xom_check.py --plugin $@

push: $(MOD_OUT)
	$(G6_PY) $(G6_ROOT)/tools/gta6_push.py $(PS5_HOST) push $(MOD_OUT) --port $(PS5_MOD_PORT)

watch:
	$(G6_PY) $(G6_ROOT)/tools/gta6_watch.py $(PS5_HOST) . --port $(PS5_MOD_PORT) --mod $(MOD_OUT)

clean:
	rm -f $(MOD_OBJS) $(MOD_OBJS:.o=.d) $(MOD_OUT)

# A plugin that fails the XOM audit must not stay on disk as "up to date"
.DELETE_ON_ERROR:
-include $(MOD_OBJS:.o=.d)

.PHONY: all push watch clean
