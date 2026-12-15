@echo off
setlocal EnableExtensions
title ASMBolt build
cd /d "%~dp0"
set "ROOT=%~dp0"

rem ===================================================================
rem  ASMBolt one-click build  (Qt 6 + MinGW, Windows)
rem
rem    build.bat              Release build, output in dist\ASMBolt and dist\ASMBolt-win64.zip
rem    build.bat debug        Debug build, output in dist\ASMBolt-debug
rem    build.bat clean        wipe the build folder first (fresh configure)
rem    build.bat nozip        skip creating the .zip
rem    build.bat nopause      never wait for a key (for scripts / CI)
rem    (options can be combined:  build.bat clean nozip)
rem
rem  Optional overrides, set before running:
rem    set QT_ROOT=D:\Qt                      folder that holds 6.x.y and Tools
rem    set QT_KIT=D:\Qt\6.12.1\mingw_64       a specific Qt kit
rem    set MINGW=D:\Qt\Tools\mingw1310_64     a specific MinGW compiler
rem  By default the NEWEST Qt 6 MinGW kit and the newest MinGW are used.
rem ===================================================================

set "CFG=Release"
set "CLEAN="
set "NOPAUSE="
set "NOZIP="
for %%A in (%*) do call :parse_arg "%%~A"

set "BUILD=%ROOT%build-win"
set "DIST=%ROOT%dist\ASMBolt"
set "ZIPFILE=%ROOT%dist\ASMBolt-win64.zip"
if /i "%CFG%"=="Debug" set "BUILD=%ROOT%build-win-debug"
if /i "%CFG%"=="Debug" set "DIST=%ROOT%dist\ASMBolt-debug"
if /i "%CFG%"=="Debug" set "ZIPFILE=%ROOT%dist\ASMBolt-debug-win64.zip"

echo.
echo  ==== ASMBolt build (%CFG%) ====
echo.

rem ---- 0. A running ASMBolt.exe cannot be overwritten ----
tasklist /fi "imagename eq ASMBolt.exe" 2>nul | find /i "ASMBolt.exe" >nul && goto still_running

rem ---- 1. Qt folder and CMake ----
if not defined QT_ROOT if defined QT_KIT for %%I in ("%QT_KIT%\..\..") do set "QT_ROOT=%%~fI"
if not defined QT_ROOT for %%D in (C D E F G H) do if not defined QT_ROOT if exist "%%D:\Qt\" set "QT_ROOT=%%D:\Qt"
if not defined QT_ROOT goto no_qt
if "%QT_ROOT:~-1%"=="\" set "QT_ROOT=%QT_ROOT:~0,-1%"

set "CMAKE_EXE="
where cmake >nul 2>&1 && set "CMAKE_EXE=cmake"
if not defined CMAKE_EXE for /d %%C in ("%QT_ROOT%\Tools\CMake*") do if exist "%%~fC\bin\cmake.exe" set "CMAKE_EXE=%%~fC\bin\cmake.exe"
if not defined CMAKE_EXE goto no_cmake

rem ---- 2. Pick the newest Qt kit / MinGW / Ninja (scripts\detect-qt.cmake) ----
set "ENVFILE=%TEMP%\asmbolt-env-%RANDOM%.bat"
"%CMAKE_EXE%" -DOUT="%ENVFILE%" -DQT_ROOT="%QT_ROOT%" -P "%ROOT%scripts\detect-qt.cmake"
if errorlevel 1 goto failed_quiet
call "%ENVFILE%"
del "%ENVFILE%" >nul 2>&1

set "GEN=Ninja"
where ninja >nul 2>&1 || if not defined NINJA_DIR set "GEN=MinGW Makefiles"
set "PATH=%MINGW%\bin;%QT_KIT%\bin;%NINJA_DIR%;%PATH%"

echo  CMake  : %CMAKE_EXE%
echo  Gen    : %GEN%
echo.

rem ---- 3. Zip files unpack with "future" dates, which makes Ninja re-run CMake forever ----
"%CMAKE_EXE%" -DROOT="%ROOT:~0,-1%" -P "%ROOT%scripts\fix-timestamps.cmake"

rem ---- 4. Start from scratch when the compiler / Qt / generator changed since last time ----
set "STAMP=%GEN%;%QT_KIT%;%MINGW%"
if defined CLEAN call :wipe_build
if exist "%BUILD%\CMakeCache.txt" if not exist "%BUILD%\asmbolt.stamp" call :wipe_build
set "OLDSTAMP="
if exist "%BUILD%\asmbolt.stamp" set /p OLDSTAMP=<"%BUILD%\asmbolt.stamp"
if defined OLDSTAMP if /i not "%OLDSTAMP%"=="%STAMP%" call :wipe_build

rem ---- 5. Configure ----
echo  [1/4] Configuring...
"%CMAKE_EXE%" -S . -B "%BUILD%" -G "%GEN%" -DCMAKE_BUILD_TYPE=%CFG% -DCMAKE_PREFIX_PATH="%QT_KIT%" -DCMAKE_CXX_COMPILER="%MINGW%\bin\g++.exe"
if errorlevel 1 goto failed
>"%BUILD%\asmbolt.stamp" echo %STAMP%

rem ---- 6. Build ----
echo.
echo  [2/4] Compiling...
"%CMAKE_EXE%" --build "%BUILD%" --parallel
if errorlevel 1 goto failed
if not exist "%BUILD%\ASMBolt.exe" goto no_exe

rem ---- 7. Package: exe, Qt DLLs and MinGW runtime go to dist\ASMBolt ----
echo.
echo  [3/4] Packaging into %DIST% ...
if not exist "%QT_KIT%\bin\windeployqt.exe" goto no_deploy
if exist "%DIST%" rmdir /s /q "%DIST%"
if exist "%DIST%" goto locked
mkdir "%DIST%"
copy /y "%BUILD%\ASMBolt.exe" "%DIST%\" >nul
if errorlevel 1 goto failed
if exist "fonts" xcopy /e /i /y "fonts" "%DIST%\fonts" >nul
if exist "examples" xcopy /e /i /y "examples" "%DIST%\examples" >nul

"%QT_KIT%\bin\windeployqt.exe" --no-translations --no-opengl-sw --compiler-runtime "%DIST%\ASMBolt.exe"
if errorlevel 1 "%QT_KIT%\bin\windeployqt.exe" --no-translations --compiler-runtime "%DIST%\ASMBolt.exe"
if errorlevel 1 goto failed

rem  windeployqt normally copies the MinGW runtime; make sure, because the app will not start without it
for %%F in (libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll) do if not exist "%DIST%\%%F" if exist "%MINGW%\bin\%%F" copy /y "%MINGW%\bin\%%F" "%DIST%\" >nul

mkdir "%DIST%\tools"
echo Drop portable assemblers here (nasm, fasm, uasm, ...) and press Rescan in ASMBolt.> "%DIST%\tools\README.txt"

rem ---- 8. Check that nothing essential is missing ----
set "MISSING="
for %%F in (ASMBolt.exe Qt6Core.dll Qt6Gui.dll Qt6Widgets.dll platforms\qwindows.dll libstdc++-6.dll libwinpthread-1.dll) do if not exist "%DIST%\%%F" set "MISSING=%%F"
if defined MISSING goto missing_file

rem ---- 9. Zip for sharing ----
if defined NOZIP goto zip_done
echo.
echo  [4/4] Creating %ZIPFILE% ...
if exist "%ZIPFILE%" del /q "%ZIPFILE%"
powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path '%DIST%\*' -DestinationPath '%ZIPFILE%' -Force"
if errorlevel 1 echo  [!] Could not create the zip (PowerShell unavailable?). The dist folder is still complete.
:zip_done

echo.
echo  ============================================================
echo   DONE
echo   Run it : %DIST%\ASMBolt.exe
if not defined NOZIP if exist "%ZIPFILE%" echo   Share  : %ZIPFILE%
echo  ============================================================
echo.
if defined NOPAUSE goto end
choice /c YN /t 20 /d N /m "Launch ASMBolt now"
if errorlevel 2 goto end
start "" "%DIST%\ASMBolt.exe"
goto end

rem ===================================================================
:parse_arg
if /i "%~1"=="debug" set "CFG=Debug"
if /i "%~1"=="clean" set "CLEAN=1"
if /i "%~1"=="nopause" set "NOPAUSE=1"
if /i "%~1"=="nozip" set "NOZIP=1"
exit /b 0

:wipe_build
echo  Cleaning old build folder...
if exist "%BUILD%" rmdir /s /q "%BUILD%"
exit /b 0

:still_running
echo  [!] ASMBolt.exe is still running. Close it, then run build.bat again.
goto fail_pause
:no_qt
echo  [!] Could not find a Qt folder on drives C: to H:.
echo      Set it manually, e.g.:   set QT_ROOT=D:\Qt   then run build.bat again.
goto fail_pause
:no_cmake
echo  [!] CMake not found. Qt Maintenance Tool ^> Add components ^> Developer and Designer Tools ^> CMake.
goto fail_pause
:no_exe
echo  [!] The build finished but %BUILD%\ASMBolt.exe was not created.
goto fail_pause
:no_deploy
echo  [!] windeployqt.exe not found in %QT_KIT%\bin
goto fail_pause
:locked
echo  [!] Could not clear %DIST% - is a file in it open (ASMBolt running, Explorer window)?
goto fail_pause
:missing_file
echo  [!] The package is incomplete: %MISSING% is missing from %DIST%.
echo      The compiler / Qt versions may not match. Try:  build.bat clean
goto fail_pause
:failed_quiet
echo.
echo  [!] Setup failed - see the message above.
goto fail_pause
:failed
echo.
echo  [!] Build failed - scroll up for the first "error:" line.
:fail_pause
echo.
if not defined NOPAUSE pause
endlocal
exit /b 1

:end
endlocal
exit /b 0
