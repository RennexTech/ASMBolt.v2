# Finds the newest Qt 6 MinGW kit, the newest MinGW compiler and Ninja inside a Qt install,
# and writes them to a small .bat file that build.bat then "call"s.
#
# Usage:  cmake -DOUT=<file.bat> [-DQT_ROOT=<folder holding 6.x.y and Tools>] -P detect-qt.cmake
#
# Overrides (environment or -D): QT_ROOT, QT_KIT (e.g. D:\Qt\6.12.1\mingw_64), MINGW (e.g. D:\Qt\Tools\mingw1310_64)
# "Newest" is a natural sort, so 6.12.1 beats 6.9.0 and mingw1310_64 beats mingw900_64.
cmake_minimum_required(VERSION 3.21)

if(NOT OUT)
    message(FATAL_ERROR "detect-qt: pass -DOUT=<file.bat>")
endif()

foreach(var QT_ROOT QT_KIT MINGW)
    if(NOT ${var} AND DEFINED ENV{${var}})
        set(${var} "$ENV{${var}}")
    endif()
    if(${var})
        file(TO_CMAKE_PATH "${${var}}" ${var})
        string(REGEX REPLACE "/+$" "" ${var} "${${var}}")
    endif()
endforeach()

# Newest folder matching a glob that also contains <marker> (a file relative to that folder).
function(newest_dir out marker)
    file(GLOB hits LIST_DIRECTORIES true ${ARGN})
    list(SORT hits COMPARE NATURAL ORDER DESCENDING)
    foreach(h IN LISTS hits)
        if(IS_DIRECTORY "${h}" AND EXISTS "${h}/${marker}")
            set(${out} "${h}" PARENT_SCOPE)
            return()
        endif()
    endforeach()
    set(${out} "" PARENT_SCOPE)
endfunction()

if(NOT QT_ROOT AND QT_KIT)
    get_filename_component(QT_ROOT "${QT_KIT}/../.." ABSOLUTE)
endif()
if(NOT QT_ROOT)
    message(FATAL_ERROR "Could not find a Qt folder. Install Qt 6 with the MinGW 64-bit kit, or run:  set QT_ROOT=D:\\Qt")
endif()

if(NOT QT_KIT)
    newest_dir(QT_KIT "bin/qmake.exe" "${QT_ROOT}/6.*/mingw_64")
endif()
if(NOT QT_KIT OR NOT EXISTS "${QT_KIT}/bin/qmake.exe")
    message(FATAL_ERROR "No Qt 6 'MinGW 64-bit' kit found under ${QT_ROOT}.\n"
                        "Qt Maintenance Tool > Add or remove components > Qt 6.x > MinGW 64-bit.")
endif()

if(NOT MINGW)
    newest_dir(MINGW "bin/g++.exe" "${QT_ROOT}/Tools/mingw*_64")
endif()
if(NOT MINGW OR NOT EXISTS "${MINGW}/bin/g++.exe")
    message(FATAL_ERROR "No MinGW compiler found in ${QT_ROOT}/Tools.\n"
                        "Qt Maintenance Tool > Add or remove components > Developer and Designer Tools > MinGW.")
endif()

newest_dir(NINJA_DIR "ninja.exe" "${QT_ROOT}/Tools/Ninja*")

message(STATUS "Qt kit : ${QT_KIT}")
message(STATUS "MinGW  : ${MINGW}")
if(NINJA_DIR)
    message(STATUS "Ninja  : ${NINJA_DIR}")
endif()

set(content "")
foreach(var QT_ROOT QT_KIT MINGW NINJA_DIR)
    if(${var})
        file(TO_NATIVE_PATH "${${var}}" native)
    else()
        set(native "")
    endif()
    string(APPEND content "set \"${var}=${native}\"\r\n")
endforeach()
file(WRITE "${OUT}" "${content}")
