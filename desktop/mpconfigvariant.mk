# Keep the common Python modules and add Unix port libraries on Linux.
ifeq ($(notdir $(CURDIR)),unix)
FROZEN_MANIFEST := $(VARIANT_DIR)/manifest_linux.py
else
FROZEN_MANIFEST := $(VARIANT_DIR)/manifest.py
endif
