# Resets the modification time of any project file that is dated in the FUTURE.
#
# Why: a zip made on a machine whose clock/time zone is ahead of yours unpacks with
# "future" timestamps. Ninja then sees CMakeLists.txt as newer than build.ninja, re-runs
# CMake, writes build.ninja (which is still older than the "future" file) and repeats
# until it gives up with "manifest 'build.ninja' still dirty after 100 tries".
#
# Usage:  cmake -DROOT=<project folder> -P fix-timestamps.cmake
cmake_minimum_required(VERSION 3.21)

if(NOT ROOT)
    message(FATAL_ERROR "fix-timestamps: pass -DROOT=<project folder>")
endif()
file(TO_CMAKE_PATH "${ROOT}" ROOT)

string(TIMESTAMP now "%s" UTC)
math(EXPR limit "${now} + 2")

file(GLOB top LIST_DIRECTORIES false "${ROOT}/*")
file(GLOB_RECURSE nested LIST_DIRECTORIES false
    "${ROOT}/src/*" "${ROOT}/resources/*" "${ROOT}/fonts/*"
    "${ROOT}/examples/*" "${ROOT}/docs/*" "${ROOT}/scripts/*")

set(fixed 0)
foreach(f IN LISTS top nested)
    file(TIMESTAMP "${f}" stamp "%s" UTC)
    if(stamp GREATER limit)
        file(TOUCH_NOCREATE "${f}")
        math(EXPR fixed "${fixed} + 1")
    endif()
endforeach()

if(fixed GREATER 0)
    message(STATUS "Reset ${fixed} file(s) with future timestamps (this stops the endless 'Re-running CMake' loop).")
endif()
