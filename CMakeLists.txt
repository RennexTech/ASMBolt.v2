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
    src/MainWindow.cpp
    src/Explorer.cpp
    src/Project.h
    src/Project.cpp
    resources/resources.qrc
)

target_link_libraries(ASMBolt PRIVATE Qt6::Widgets)
target_compile_definitions(ASMBolt PRIVATE ASMBOLT_VERSION="${PROJECT_VERSION}")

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

# Keep optional editor fonts beside the executable (the app loads fonts/ at startup).
add_custom_command(TARGET ASMBolt POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            ${CMAKE_SOURCE_DIR}/fonts
            $<TARGET_FILE_DIR:ASMBolt>/fonts
)

# `cmake --install <build> --prefix <dir>` (Linux / macOS packaging; Windows uses build.bat + windeployqt)
install(TARGETS ASMBolt RUNTIME DESTINATION bin BUNDLE DESTINATION .)
install(DIRECTORY fonts/ DESTINATION bin/fonts)
