add_executable(playtest Main.cpp Renderer.cpp)
target_link_libraries(playtest PRIVATE playroom_core)
target_compile_features(playtest PRIVATE cxx_std_20)
target_compile_definitions(playtest PRIVATE SDL_MAIN_HANDLED)

if(WIN32 OR APPLE)
    set_target_properties(playtest PROPERTIES OUTPUT_NAME PlayroomPreview)
    set(PLAYROOM_BUNDLED_SDL ON)
else()
    option(PLAYROOM_BUNDLED_SDL "Build the same static dependencies as desktop previews" OFF)
endif()
if(PLAYROOM_BUNDLED_SDL)
    enable_language(C)
    include(Dependencies.cmake)
else()
    find_package(PkgConfig REQUIRED)
    pkg_check_modules(PLAYTEST_DEPS REQUIRED IMPORTED_TARGET sdl2 SDL2_ttf gl)
    target_link_libraries(playtest PRIVATE PkgConfig::PLAYTEST_DEPS)
endif()

if(MSVC)
    target_sources(playtest PRIVATE "${PROJECT_SOURCE_DIR}/Packaging/Preview/Playroom.rc")
    target_include_directories(playtest PRIVATE "${PROJECT_SOURCE_DIR}/Packaging/Preview")
    target_compile_definitions(playtest PRIVATE NOMINMAX)
    set_target_properties(playtest PROPERTIES WIN32_EXECUTABLE TRUE)
    target_link_options(playtest PRIVATE /ENTRY:mainCRTStartup)
elseif(APPLE)
    set(icon "${PROJECT_SOURCE_DIR}/Packaging/Preview/Playroom.icns")
    set_source_files_properties("${icon}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    target_sources(playtest PRIVATE "${icon}")
    set_target_properties(playtest PROPERTIES MACOSX_BUNDLE TRUE
        MACOSX_BUNDLE_ICON_FILE Playroom.icns
        MACOSX_BUNDLE_BUNDLE_NAME "Playroom Preview"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.castledking.PlayroomPreview"
        MACOSX_BUNDLE_BUNDLE_VERSION "4"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "0.4.0")
endif()

# Keep the example beside the executable (in Resources on Mac). Build it
# separately from the test fixture so CTest never modifies a signed app.
foreach(example GrandTour CityExpress)
    set(tour "${CMAKE_CURRENT_BINARY_DIR}/${example}.bin")
    add_custom_command(OUTPUT "${tour}" COMMAND Make${example} "${tour}" DEPENDS Make${example} VERBATIM)
    if(APPLE)
        set_source_files_properties("${tour}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
        target_sources(playtest PRIVATE "${tour}")
    else()
        add_custom_target(playtest_${example} DEPENDS "${tour}")
        add_dependencies(playtest playtest_${example})
        add_custom_command(TARGET playtest POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${tour}" "$<TARGET_FILE_DIR:playtest>/${example}.bin" VERBATIM)
        install(FILES "${tour}" DESTINATION .)
    endif()
endforeach()
install(TARGETS playtest BUNDLE DESTINATION . RUNTIME DESTINATION .)
install(FILES Preview.txt DESTINATION . RENAME README.txt)

if(BUILD_TESTING)
    add_test(NAME PlaytestPreview COMMAND playtest --verify)
    if(UNIX AND NOT APPLE)
        find_program(XVFB_RUN xvfb-run)
        find_program(XAUTH xauth)
        if(XVFB_RUN AND XAUTH)
            add_test(NAME PlaytestWalkthrough
                COMMAND ${XVFB_RUN} -a sh "${CMAKE_CURRENT_SOURCE_DIR}/check.sh" $<TARGET_FILE:playtest>)
            set_tests_properties(PlaytestWalkthrough PROPERTIES ENVIRONMENT "SDL_VIDEODRIVER=x11" TIMEOUT 90)
        endif()
    endif()
endif()
