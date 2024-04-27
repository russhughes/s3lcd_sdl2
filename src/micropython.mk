# Add all C files to SRC_USERMOD.
SRC_USERMOD += $(USERMOD_DIR)/s3lcd.c
SRC_USERMOD += $(USERMOD_DIR)/mpfile.c
SRC_USERMOD += $(USERMOD_DIR)/jpg/tjpgd565.c
SRC_USERMOD += $(USERMOD_DIR)/png/pngle.c
SRC_USERMOD += $(USERMOD_DIR)/png/miniz.c
SRC_USERMOD += $(USERMOD_DIR)/pngenc/adler32.c
SRC_USERMOD += $(USERMOD_DIR)/pngenc/crc32.c
SRC_USERMOD += $(USERMOD_DIR)/pngenc/deflate.c
SRC_USERMOD += $(USERMOD_DIR)/pngenc/pngenc.c
SRC_USERMOD += $(USERMOD_DIR)/pngenc/trees.c
SRC_USERMOD += $(USERMOD_DIR)/pngenc/zutil.c

# We can add our module folder to include paths if needed
# This is not actually needed in this example.
CFLAGS_USERMOD += -I$(USERMOD_DIR) -I/usr/include/SDL2 -D_REENTRANT
CEXAMPLE_MOD_DIR := $(USERMOD_DIR)
LDFLAGS_USERMOD += -lSDL2
