# Create an INTERFACE library for our C module.
add_library(usermod_s3lcd_sdl2 INTERFACE)

# Add our source files to the lib
target_sources(usermod_s3lcd_sdl2 INTERFACE
    ${CMAKE_CURRENT_LIST_DIR}/s3lcd.c
    ${CMAKE_CURRENT_LIST_DIR}/desktop_buses.c
    ${CMAKE_CURRENT_LIST_DIR}/mpfile.c
    ${CMAKE_CURRENT_LIST_DIR}/jpg/tjpgd565.c
    ${CMAKE_CURRENT_LIST_DIR}/png/pngle.c
    ${CMAKE_CURRENT_LIST_DIR}/png/miniz.c
    ${CMAKE_CURRENT_LIST_DIR}/pngenc/adler32.c
    ${CMAKE_CURRENT_LIST_DIR}/pngenc/crc32.c
    ${CMAKE_CURRENT_LIST_DIR}/pngenc/deflate.c
    ${CMAKE_CURRENT_LIST_DIR}/pngenc/pngenc.c
    ${CMAKE_CURRENT_LIST_DIR}/pngenc/trees.c
    ${CMAKE_CURRENT_LIST_DIR}/pngenc/zutil.c
    )

INCLUDE(FindPkgConfig)
PKG_SEARCH_MODULE(SDL2 REQUIRED sdl2)
INCLUDE_DIRECTORIES(${SDL2_INCLUDE_DIRS})

# Link our INTERFACE library to the usermod target.
target_link_libraries(usermod INTERFACE usermod_s3lcd_sdl2 ${SDL2_LIBRARIES})
