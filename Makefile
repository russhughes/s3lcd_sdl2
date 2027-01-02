# Combined s3lcd and s3raycast desktop builds.
MP ?= $(abspath ../micropython)
RAYCAST ?= $(abspath ../s3raycast)
BUILD ?= build-sdl2-desktop
DESKTOP := $(CURDIR)/desktop
# Windows uses a different integer layout when frozen modules are enabled.
WINDOWS_BUILD := $(BUILD)-frozen
LINUX_DIR := $(MP)/ports/unix/$(BUILD)
WINDOWS_DIR := $(MP)/ports/windows/$(WINDOWS_BUILD)
PYTHON ?= python3
MODULES := $(CURDIR)/src $(abspath $(RAYCAST))/src
PACKAGE = $(PYTHON) utils/package_desktop.py --mp "$(MP)" --game "$(RAYCAST)"

# Prefer an installed cross compiler and a sibling SDL2 SDK. Also support
# the local development toolchain when it is available.
SDL2_DIR ?= $(firstword $(wildcard ../SDL2-*/x86_64-w64-mingw32 NOTES/windows/SDL2-*/x86_64-w64-mingw32))
CROSS_COMPILE ?= x86_64-w64-mingw32-
ifeq ($(shell command -v $(CROSS_COMPILE)gcc),)
ifneq ($(wildcard NOTES/windows/toolchain/usr/bin/$(CROSS_COMPILE)gcc),)
windows-standard windows-debug: export PATH := $(CURDIR)/NOTES/windows/toolchain/usr/bin:$(PATH)
endif
endif

.PHONY: all linux windows mpy-cross vscode devices check-devices
all: linux windows
	cd builds && sha256sum s3lcd-linux-$$(uname -m).tar.gz s3lcd-win64.zip > SHA256SUMS

# Optional developer check. Standalone builds need no sibling checkout.
S3LCD ?= ../s3lcd
.PHONY: check-drawing
check-drawing:
	@set -e; for part in pixels lines fonts polygon; do \
	    file=src/s3lcd_$$part.h; cmp "$$file" "$(S3LCD)/$$file"; \
	done

vscode:
	$(PYTHON) utils/package_vscode.py

devices:
	$(PYTHON) utils/generate_devices.py

.PHONY: docs
docs: check-devices
	PYTHON="$(PYTHON)" bash sphinx/update_docs.sh

check-devices:
	$(PYTHON) utils/generate_devices.py --check

mpy-cross:
	$(MAKE) -C "$(MP)/mpy-cross" BUILD=build CROSS_COMPILE=

# Each profile needs its own generated headers, frozen code and object files.
.PHONY: linux-standard linux-debug windows-standard windows-debug
linux-standard linux-debug: linux-%: mpy-cross devices
	$(MAKE) -C "$(MP)/ports/unix" SDL2_DIR= CROSS_COMPILE= BUILD="$(BUILD)-$*" \
	    S3LCD_DEBUG=$(if $(filter debug,$*),1,0) VARIANT_DIR="$(DESKTOP)" USER_C_MODULES="$(MODULES)"
	cp -R devices "$(LINUX_DIR)-$*/"

linux: linux-standard linux-debug vscode
	$(PACKAGE) linux "$(LINUX_DIR)-standard/micropython" --debug-binary "$(LINUX_DIR)-debug/micropython"

windows-standard windows-debug: windows-%: mpy-cross devices
	@test -f "$(SDL2_DIR)/bin/SDL2.dll" || { echo 'Set SDL2_DIR to the MinGW SDL2 target directory'; exit 1; }
	$(MAKE) -C "$(MP)/ports/windows" BUILD="$(WINDOWS_BUILD)-$*" CROSS_COMPILE="$(CROSS_COMPILE)" \
	    S3LCD_DEBUG=$(if $(filter debug,$*),1,0) VARIANT_DIR="$(DESKTOP)" \
	    SDL2_DIR="$(abspath $(SDL2_DIR))" USER_C_MODULES="$(MODULES)"
	# Wine may still have the previous DLL mapped. Replace it in one rename.
	dll="$(WINDOWS_DIR)-$*/SDL2.dll"; tmp="$$dll.$$$$"; cp "$(SDL2_DIR)/bin/SDL2.dll" "$$tmp" && mv -f "$$tmp" "$$dll"
	cp -R devices "$(WINDOWS_DIR)-$*/"

windows: windows-standard windows-debug vscode
	$(PACKAGE) windows "$(WINDOWS_DIR)-standard/micropython.exe" \
	    --debug-binary "$(WINDOWS_DIR)-debug/micropython.exe" --sdl "$(SDL2_DIR)"
