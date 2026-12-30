cmake_minimum_required(VERSION 3.21)
project(ASMBolt VERSION 0.2.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)

# Default to an optimised build when nobody picked a configuration (single-config generators).
if(NOT CMAKE_CONFIGURATION_TYPES AND NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(Qt6 REQUIRED COMPONENTS Widgets)

qt_add_executable(ASMBolt
    src/main.cpp
    src/Theme.h
    src/Theme.cpp
    src/Dialect.h
    src/Dialect.cpp
    src/Highlighter.h
    src/Highlighter.cpp
    src/CodeEditor.h
    src/CodeEditor.cpp
    src/Toolchain.h
    src/Toolchain.cpp
    src/ErrorParser.h
    src/ErrorParser.cpp
    src/Builder.h
    src/Builder.cpp
    src/Templates.h
    src/Templates.cpp
    src/MainWindow.h
    src/ToolchainPage.h
    src/ToolchainPage.cpp
    src/MainWindow.cpp
    src/Explorer.cpp
    src/Project.h
    src/Project.cpp
    resources/resources.qrc
)

target_link_libraries(ASMBolt PRIVATE Qt6::Widgets)
target_compile_definitions(ASMBolt PRIVATE ASMBOLT_VERSION="${PROJECT_VERSION}")

# ---- Build flavours --------------------------------------------------------------------
# ASMBOLT_STATIC       one self-contained executable: Qt and the C++ runtime are linked in.
#                      Needs a *static* Qt (build.bat builds one for you: `build.bat qt`).
#                      Switches itself on when the Qt that was found is a static build.
# ASMBOLT_EMBED_FONTS  compile fonts/*.ttf into the executable (the single-file builds use it,
#                      because there is no fonts\ folder beside the exe to load from).
get_target_property(_qt_core_type Qt6::Core TYPE)
if(_qt_core_type STREQUAL "STATIC_LIBRARY")
    set(_static_default ON)
else()
    set(_static_default OFF)
endif()
option(ASMBOLT_STATIC "Single self-contained executable (requires a static Qt)" ${_static_default})
option(ASMBOLT_EMBED_FONTS "Compile fonts/*.ttf into the executable" ${ASMBOLT_STATIC})

if(ASMBOLT_STATIC AND NOT _qt_core_type STREQUAL "STATIC_LIBRARY")
    message(FATAL_ERROR "ASMBOLT_STATIC=ON needs a static Qt, but ${Qt6_DIR} is a shared build.\n"
                        "Windows: run  build.bat qt  once (builds a static Qt), then  build.bat single.")
endif()

if(ASMBOLT_STATIC)
    if(MINGW)
        target_link_options(ASMBolt PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
    # Qt 6 links the default plugins on its own; naming the important ones makes a missing plugin a
    # configure error instead of a start-up failure ("no Qt platform plugin could be initialized").
    foreach(_plugin QWindowsIntegrationPlugin QModernWindowsStylePlugin QCocoaIntegrationPlugin QXcbIntegrationPlugin)
        if(TARGET Qt6::${_plugin})
            target_link_libraries(ASMBolt PRIVATE Qt6::${_plugin})
        endif()
    endforeach()
endif()

if(ASMBOLT_EMBED_FONTS)
    file(GLOB_RECURSE _font_files CONFIGURE_DEPENDS "${CMAKE_SOURCE_DIR}/fonts/*.ttf")
    list(FILTER _font_files EXCLUDE REGEX "[][]")       # variable fonts ("Lilex[wght].ttf") are skipped
    if(_font_files)
        qt_add_resources(ASMBolt embedded_fonts PREFIX "/embedded-fonts" BASE "${CMAKE_SOURCE_DIR}/fonts" FILES ${_font_files})
        target_compile_definitions(ASMBolt PRIVATE ASMBOLT_EMBEDDED_FONTS)
        list(LENGTH _font_files _n)
        message(STATUS "Embedding ${_n} font file(s) from fonts/ into the executable")
    else()
        message(WARNING "ASMBOLT_EMBED_FONTS is ON but fonts/ has no .ttf files. Run install-lilex.ps1 first "
                        "(build.bat does this for you). The editor will fall back to a system font.")
    endif()
endif()

if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    target_compile_options(ASMBolt PRIVATE -Wall -Wextra -Wno-unused-parameter)
endif()

# Windows: embed the application icon + version info (Explorer, taskbar, Alt-Tab, file properties)
if(WIN32)
    enable_language(RC)
    configure_file(resources/app.rc.in ${CMAKE_BINARY_DIR}/app.rc @ONLY)
    target_sources(ASMBolt PRIVATE ${CMAKE_BINARY_DIR}/app.rc)
    # Release exe: strip symbols (smaller exe). Debug keeps them for gdb.
    if(MINGW)
        target_link_options(ASMBolt PRIVATE $<$<CONFIG:Release,MinSizeRel>:-s>)
    endif()
endif()
set_target_properties(ASMBolt PROPERTIES WIN32_EXECUTABLE ON MACOSX_BUNDLE ON)

if(APPLE)
    set(_icns "${CMAKE_SOURCE_DIR}/resources/app.icns")
    target_sources(ASMBolt PRIVATE "${_icns}")
    set_source_files_properties("${_icns}" PROPERTIES MACOSX_PACKAGE_LOCATION Resources)
    set_target_properties(ASMBolt PROPERTIES
        MACOSX_BUNDLE_ICON_FILE "app.icns"
        MACOSX_BUNDLE_GUI_IDENTIFIER "io.github.asmbolt.ASMBolt"
        MACOSX_BUNDLE_BUNDLE_NAME "ASMBolt"
        MACOSX_BUNDLE_BUNDLE_VERSION "${PROJECT_VERSION}"
        MACOSX_BUNDLE_SHORT_VERSION_STRING "${PROJECT_VERSION}")
endif()

# Keep optional editor fonts beside the executable (the app loads fonts/ at startup).
add_custom_command(TARGET ASMBolt POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/fonts
            $<TARGET_FILE_DIR:ASMBolt>/fonts
)

# ---- install / packaging ----------------------------------------------------------------
# Windows and macOS are packaged by build.bat / build.sh (windeployqt, macdeployqt, Inno Setup).
# Linux: `cmake --install build --prefix /usr` gives the layout below; build.sh turns it into
# a .deb (CPack), a .tar.gz and an AppImage.
#   lib/asmbolt/ASMBolt  (+ fonts/ beside it, the app loads them from there)   bin/asmbolt -> symlink
if(WIN32 OR APPLE)
    install(TARGETS ASMBolt RUNTIME DESTINATION bin BUNDLE DESTINATION .)
    install(DIRECTORY fonts/ DESTINATION bin/fonts)
else()
    install(TARGETS ASMBolt RUNTIME DESTINATION lib/asmbolt)
    install(DIRECTORY fonts/ DESTINATION lib/asmbolt/fonts)
    install(DIRECTORY examples/ DESTINATION share/asmbolt/examples)
    install(FILES packaging/linux/asmbolt.desktop DESTINATION share/applications)
    install(FILES resources/app.png DESTINATION share/icons/hicolor/256x256/apps RENAME asmbolt.png)
    install(CODE [[
        file(MAKE_DIRECTORY "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin")
        execute_process(COMMAND ${CMAKE_COMMAND} -E create_symlink ../lib/asmbolt/ASMBolt
                                "$ENV{DESTDIR}${CMAKE_INSTALL_PREFIX}/bin/asmbolt")
    ]])

    set(CPACK_PACKAGE_NAME "asmbolt")
    set(CPACK_PACKAGE_VENDOR "ASMBolt")
    set(CPACK_PACKAGE_VERSION "${PROJECT_VERSION}")
    set(CPACK_PACKAGE_DESCRIPTION_SUMMARY "Assembly workbench: NASM, MASM, GAS, FASM and ARM in one editor")
    set(CPACK_PACKAGE_CONTACT "ASMBolt <noreply@users.noreply.github.com>")
    set(CPACK_PACKAGING_INSTALL_PREFIX "/usr")
    set(CPACK_DEBIAN_FILE_NAME DEB-DEFAULT)
    set(CPACK_DEBIAN_PACKAGE_SECTION "devel")
    set(CPACK_DEBIAN_PACKAGE_SHLIBDEPS ON)
    set(CPACK_DEBIAN_PACKAGE_RECOMMENDS "nasm, binutils, gcc")
    set(CPACK_DEBIAN_PACKAGE_SUGGESTS "fasm")
    include(CPack)
endif()
