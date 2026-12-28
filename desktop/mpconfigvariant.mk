# Keep the common Python modules and add Unix port libraries on Linux.
ifeq ($(notdir $(CURDIR)),unix)
FROZEN_MANIFEST := $(VARIANT_DIR)/manifest_linux.py
# FAT stores calendar fields without a zone. Write UTC to match time.localtime().
$(BUILD)/fatfs_port.o: private CFLAGS += -Dlocaltime=gmtime
$(BUILD)/fatfs_port.o: $(VARIANT_DIR)/mpconfigvariant.mk
# MicroPython 1.29 read_mem compares an int transfer result with a size_t.
$(BUILD)/extmod/machine_i2c.o: private CFLAGS += -Wno-error=sign-compare
else
# Keep local checkout paths out of MinGW assertion messages.
CFLAGS += -fmacro-prefix-map=$(abspath $(VARIANT_DIR)/..)=.
FROZEN_MANIFEST := $(VARIANT_DIR)/manifest.py
SHARED_SRC_C_EXTRA += timeutils/timeutils.c
endif

# Use the board epoch for Python without changing the host clock.
$(BUILD)/extmod/modtime.o $(BUILD)/extmod/vfs_fat.o $(BUILD)/extmod/vfs_lfs.o: private CFLAGS += -DMP_CONFIGFILE='"desktop_time_config.h"'
$(BUILD)/extmod/vfs_lfs.o: private CFLAGS += -include $(VARIANT_DIR)/desktop_epoch.h
$(BUILD)/extmod/modtime.o $(BUILD)/extmod/modasyncio.o: private CFLAGS += -include $(VARIANT_DIR)/desktop_ticks.h

# MicroPython 1.29's POSIX VFS hardcodes unsigned Unix timestamps. Adapt only
# the three Python stat fields in a build copy. Leave the host struct stat intact.
$(BUILD)/extmod/vfs_posix.o: $(BUILD)/extmod/desktop_vfs_posix.c
	$(call compile_c)

$(BUILD)/extmod/desktop_vfs_posix.c: $(TOP)/extmod/vfs_posix.c $(VARIANT_DIR)/mpconfigvariant.mk
	$(Q)mkdir -p "$(@D)"
	$(Q)sed -E 's/mp_obj_new_int_from_uint\(sb\.(st_[amc]time)\)/mp_obj_new_int_from_ll((int64_t)sb.\1 - TIMEUTILS_SECONDS_1970_TO_2000)/' "$<" > "$@.tmp"
	$(Q)test "$$(grep -c TIMEUTILS_SECONDS_1970_TO_2000 "$@.tmp")" = 3 || { echo "Check MicroPython POSIX stat timestamp conversions"; exit 1; }
	$(Q)mv "$@.tmp" "$@"

$(BUILD)/extmod/vfs_posix.o: private CFLAGS += -include shared/timeutils/timeutils.h

ifeq ($(S3LCD_DEBUG),1)
CFLAGS += -DMICROPY_PY_SYS_SETTRACE=1

# Build a private overlay for desktop frame.f_locals. All translation units
# must see the same extended prelude, including generated frozen modules.
LOCALS_DIR := $(BUILD)/desktop-locals
INC += -I$(LOCALS_DIR)
QSTR_DEFS += $(VARIANT_DIR)/desktop_qstrdefs.h
QSTR_GLOBAL_REQUIREMENTS += $(LOCALS_DIR)/py/bc.h
LOCALS_FILES := bc.h emitbc.c profile.c
$(addprefix $(LOCALS_DIR)/py/,$(LOCALS_FILES)) &: $(addprefix $(TOP)/py/,$(LOCALS_FILES)) $(VARIANT_DIR)/frame_locals.patch
	$(Q)mkdir -p $(LOCALS_DIR)/py $(LOCALS_DIR)/stage
	$(Q)cp $(addprefix $(TOP)/py/,$(LOCALS_FILES)) $(LOCALS_DIR)/stage/
	$(Q)patch --batch --fuzz=0 -d $(LOCALS_DIR)/stage -p0 < $(VARIANT_DIR)/frame_locals.patch
	$(Q)mv $(addprefix $(LOCALS_DIR)/stage/,$(LOCALS_FILES)) $(LOCALS_DIR)/py/

$(BUILD)/py/emitbc.o: $(LOCALS_DIR)/py/emitbc.c
	$(call compile_c)

$(BUILD)/py/profile.o: $(LOCALS_DIR)/py/profile.c
	$(call compile_c)
endif
