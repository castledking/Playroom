# Standalone previews link the SDL libraries and FreeType statically. Their
# upstream archives include the vendored FreeType source and license.
include(FetchContent)
# The bundled FreeType still declares a pre-3.5 minimum on CMake 4.
set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
if(POLICY CMP0135)
    cmake_policy(SET CMP0135 NEW)
endif()
set(SDL_SHARED OFF CACHE BOOL "")
set(SDL_STATIC ON CACHE BOOL "")
set(SDL_TEST OFF CACHE BOOL "")
set(SDL2_DISABLE_SDL2MAIN ON CACHE BOOL "")
set(SDL2TTF_VENDORED ON CACHE BOOL "")
set(BUILD_SHARED_LIBS OFF CACHE BOOL "")
FetchContent_Declare(sdl2
    URL https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz
    URL_HASH SHA256=5f5993c530f084535c65a6879e9b26ad441169b3e25d789d83287040a9ca5165)
FetchContent_Declare(sdl2_ttf
    URL https://github.com/libsdl-org/SDL_ttf/releases/download/release-2.24.0/SDL2_ttf-2.24.0.tar.gz
    URL_HASH SHA256=0b2bf1e7b6568adbdbc9bb924643f79d9dedafe061fa1ed687d1d9ac4e453bfd)
FetchContent_MakeAvailable(sdl2 sdl2_ttf)
find_package(OpenGL REQUIRED)
target_link_libraries(playtest PRIVATE SDL2_ttf::SDL2_ttf-static SDL2::SDL2-static OpenGL::GL)
install(FILES "${sdl2_SOURCE_DIR}/LICENSE.txt" DESTINATION Licenses RENAME SDL2.txt)
install(FILES "${sdl2_ttf_SOURCE_DIR}/LICENSE.txt" DESTINATION Licenses RENAME SDL2_ttf.txt)
install(FILES "${sdl2_ttf_SOURCE_DIR}/external/freetype/docs/FTL.TXT" DESTINATION Licenses RENAME FreeType.txt)
