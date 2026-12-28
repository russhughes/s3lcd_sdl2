# Combined s3lcd and s3raycast desktop builds.
MP ?= $(abspath ../micropython)
RAYCAST ?= $(abspath ../s3raycast)
BUILD ?= build-sdl2-desktop
DESKTOP := $(CURDIR)/desktop
# Windows uses a different integer layout when frozen modules are enabled.
WINDOWS_BUILD := $(BUILD)-frozen
WINDOWS_DLL := $(MP)/ports/windows/$(WINDOWS_BUILD)/SDL2.dll
PYTHON ?= python3
MODULES := $(CURDIR)/src $(abspath $(RAYCAST))/src
PACKAGE = $(PYTHON) utils/package_desktop.py --mp "$(MP)" --game "$(RAYCAST)"

# Prefer an installed cross compiler and a sibling SDL2 SDK. Also support
# the local development toolchain when it is available.
SDL2_DIR ?= $(firstword $(wildcard ../SDL2-*/x86_64-w64-mingw32 NOTES/windows/SDL2-*/x86_64-w64-mingw32))
CROSS_COMPILE ?= x86_64-w64-mingw32-
ifeq ($(shell command -v $(CROSS_COMPILE)gcc),)
ifneq ($(wildcard NOTES/windows/toolchain/usr/bin/$(CROSS_COMPILE)gcc),)
windows: export PATH := $(CURDIR)/NOTES/windows/toolchain/usr/bin:$(PATH)
endif
endif

.PHONY: all linux windows mpy-cross
all: linux windows
	cd builds && sha256sum s3lcd-linux-$$(uname -m).tar.gz s3lcd-win64.zip > SHA256SUMS

# Optional developer check. Standalone builds need no sibling checkout.
S3LCD ?= ../s3lcd
.PHONY: check-drawing
check-drawing:
	@set -e; for part in pixels lines fonts polygon; do \
	    file=src/s3lcd_$$part.h; cmp "$$file" "$(S3LCD)/$$file"; \
	done

mpy-cross:
	$(MAKE) -C "$(MP)/mpy-cross" BUILD=build CROSS_COMPILE=

linux: mpy-cross
	$(MAKE) -C "$(MP)/ports/unix" SDL2_DIR= CROSS_COMPILE= BUILD="$(BUILD)" \
	    VARIANT_DIR="$(DESKTOP)" USER_C_MODULES="$(MODULES)"
	$(PACKAGE) linux "$(MP)/ports/unix/$(BUILD)/micropython"

windows: mpy-cross
	@test -f "$(SDL2_DIR)/bin/SDL2.dll" || { echo 'Set SDL2_DIR to the MinGW SDL2 target directory'; exit 1; }
	$(MAKE) -C "$(MP)/ports/windows" BUILD="$(WINDOWS_BUILD)" CROSS_COMPILE="$(CROSS_COMPILE)" \
	    VARIANT_DIR="$(DESKTOP)" \
	    SDL2_DIR="$(abspath $(SDL2_DIR))" USER_C_MODULES="$(MODULES)"
	# Wine may still have the previous DLL mapped. Replace it in one rename.
	tmp="$(WINDOWS_DLL).$$$$"; cp "$(SDL2_DIR)/bin/SDL2.dll" "$$tmp" && mv -f "$$tmp" "$(WINDOWS_DLL)"
	$(PACKAGE) windows "$(MP)/ports/windows/$(WINDOWS_BUILD)/micropython.exe" --sdl "$(SDL2_DIR)"
