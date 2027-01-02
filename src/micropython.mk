# Add all C files to SRC_USERMOD.
SRC_USERMOD += $(USERMOD_DIR)/s3lcd.c
SRC_USERMOD += $(USERMOD_DIR)/desktop_buses.c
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

S3LCD_SDL2_DIR := $(USERMOD_DIR)
CFLAGS_USERMOD += -I$(S3LCD_SDL2_DIR) -DSDL_MAIN_HANDLED
ifdef SDL2_DIR
CFLAGS_USERMOD += -I$(SDL2_DIR)/include/SDL2
LIBS_USERMOD += -L$(SDL2_DIR)/lib -lSDL2
else
CFLAGS_USERMOD += $(shell pkg-config --cflags sdl2)
LIBS_USERMOD += $(shell pkg-config --libs sdl2)
endif

# The first qstrs in s3lcd.c can come from s3lcd_fonts.h. MicroPython 1.29
# cannot split that translation unit in isolation on incremental builds.
QSTR_GLOBAL_DEPENDENCIES += $(S3LCD_SDL2_DIR)/s3lcd.c $(S3LCD_SDL2_DIR)/s3lcd_devices.h $(S3LCD_SDL2_DIR)/s3lcd_registry.h
