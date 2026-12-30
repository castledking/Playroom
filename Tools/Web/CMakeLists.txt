add_executable(playroom_web Main.cpp ../Playtest/Renderer.cpp)
target_include_directories(playroom_web PRIVATE ../Playtest)
target_link_libraries(playroom_web PRIVATE playroom_core)
set_target_properties(playroom_web PROPERTIES OUTPUT_NAME playroom SUFFIX ".js")
target_compile_options(playroom_web PRIVATE -fexceptions)
target_link_options(playroom_web PRIVATE
    --no-entry -fexceptions
    -sMIN_WEBGL_VERSION=2 -sMAX_WEBGL_VERSION=2
    -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=4194304
    -sENVIRONMENT=web -sMODULARIZE=1 -sEXPORT_NAME=createPlayroom
    -sFILESYSTEM=0 -sEXPORTED_RUNTIME_METHODS=ccall,UTF8ToString)
install(TARGETS playroom_web RUNTIME DESTINATION .)
install(FILES "${CMAKE_CURRENT_BINARY_DIR}/playroom.wasm"
    style.css app.js train.svg "${PROJECT_SOURCE_DIR}/Examples/GrandTourWeb.bin"
    DESTINATION .)
install(FILES downloads/downloads.js downloads/downloads.css downloads/station.webp DESTINATION downloads)
# Invalidate cached loaders and data as a unit, including room-only updates.
install(CODE "set(web_source \"${CMAKE_CURRENT_SOURCE_DIR}\")")
install(CODE [[
    set(out "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}")
    set(digests "")
    foreach(asset playroom.js playroom.wasm app.js style.css train.svg GrandTourWeb.bin
                  downloads/downloads.js downloads/downloads.css downloads/station.webp)
        file(SHA256 "${out}/${asset}" digest)
        string(APPEND digests "${digest}")
    endforeach()
    string(SHA256 stamp "${digests}")
    string(SUBSTRING "${stamp}" 0 12 version)
    configure_file("${web_source}/index.html" "${out}/index.html" @ONLY)
    configure_file("${web_source}/downloads/index.html" "${out}/downloads/index.html" @ONLY)
]])
