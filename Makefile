# ML6 — Native GTA VI Modding Framework (Master Build Makefile)
PS5_PAYLOAD_SDK ?= /opt/ps5-payload-sdk
PS5_HOST ?=
ifneq ($(filter push deploy deploy-% watch,$(MAKECMDGOALS)),)
ifeq ($(strip $(PS5_HOST)),)
$(error PS5_HOST is required for push/deploy/watch; set PS5_HOST=<console-ip>)
endif
endif

EXAMPLES := \
	examples/hello_toast \
	examples/vice_devtools \
	examples/vehicle_spawner \
	examples/npc_crowd_control \
	examples/bullet_time_cinema \
	examples/money_spread_lite \
	examples/dev_hud_inspector \
	examples/gps_multistop \
	examples/rewind_vice \
	examples/vice_playground \
	examples/vice_tuner \
	examples/gravity_gun \
	examples/vice_script_vm \
	examples/mesh_importer \
	examples/vice_car_hud \
	examples/no_crash_slowmo

all: loader examples probe

loader:
	$(MAKE) -C loader PS5_PAYLOAD_SDK=$(PS5_PAYLOAD_SDK)

examples:
	@for dir in $(EXAMPLES); do \
		echo "=== Building $$dir ==="; \
		$(MAKE) -C $$dir PS5_PAYLOAD_SDK=$(PS5_PAYLOAD_SDK) || exit 1; \
	done

probe:
	$(PS5_PAYLOAD_SDK)/bin/prospero-clang -Wall -Wextra -Werror -Os -Iinclude -o tools/gta6_probe.elf tools/gta6_probe.c

docs:
	python3 tools/gta6_docgen.py

bundle: all docs
	python3 tools/gta6_bundle.py

deploy-loader: loader
	python3 tools/gta6_deploy.py $(PS5_HOST) loader/gta6_modloader.elf

deploy-daemon: loader
	python3 tools/gta6_deploy.py $(PS5_HOST) loader/gta6_modloader_daemon.elf

deploy-probe: probe
	python3 tools/gta6_deploy.py $(PS5_HOST) tools/gta6_probe.elf

clean:
	$(MAKE) -C loader clean
	@for dir in $(EXAMPLES); do \
		$(MAKE) -C $$dir clean; \
	done
	rm -f tools/gta6_probe.elf

.PHONY: all loader examples probe docs bundle deploy-loader deploy-daemon deploy-probe clean
