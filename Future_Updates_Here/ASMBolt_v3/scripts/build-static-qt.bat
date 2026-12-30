@echo off
rem ===================================================================
rem  Builds a STATIC Qt (qtbase only) with the MinGW that ships with Qt, one time.
rem  Needed for the single-exe build. Do not run this file directly: run   build.bat qt
rem  (build.bat finds Qt / MinGW / Ninja / CMake and sets the variables used here).
rem
rem  In : QT_ROOT QT_VER QT_KIT QT_STATIC CMAKE_EXE  (QT_SRC optional, YES / NOPAUSE optional)
rem       PATH must already start with the MinGW and Ninja folders.
rem  Out: %QT_STATIC%\lib\cmake\Qt6\Qt6Config.cmake   (exit code 0 on success)
rem ===================================================================
setlocal EnableExtensions

if not defined QT_VER goto not_from_build
if not defined QT_STATIC goto not_from_build
if not defined CMAKE_EXE goto not_from_build

if exist "%QT_STATIC%\lib\cmake\Qt6\Qt6Config.cmake" goto already

echo.
echo  ==== Building static Qt %QT_VER%  (one time) ====
echo   Target folder : %QT_STATIC%
echo   Takes about 20-60 minutes and needs ~6 GB of free disk space while it runs.
echo   You can keep using the PC; do not close this window.
echo.
call :ask "Start now"
if errorlevel 1 exit /b 2

for /f "tokens=1,2 delims=." %%a in ("%QT_VER%") do set "QT_MAJMIN=%%a.%%b"
set "WORK=%QT_ROOT%\static"
set "QBUILD=%WORK%\_b"
if not exist "%WORK%" mkdir "%WORK%"

rem ---- 1. Qt sources: the "Sources" component if installed, otherwise download qtbase ----
set "SRC="
set "SRCMODE=top"
if defined QT_SRC if exist "%QT_SRC%\configure.bat" set "SRC=%QT_SRC%"
if defined SRC goto have_src

set "SRCMODE=qtbase"
set "SRCDIR=%WORK%\qtbase-everywhere-src-%QT_VER%"
if exist "%SRCDIR%\configure.bat" set "SRC=%SRCDIR%"
if defined SRC goto have_src

echo  The Qt "Sources" component is not installed for %QT_VER%.
echo  ASMBolt can download just qtbase (about 50 MB) from download.qt.io instead.
call :ask "Download qtbase %QT_VER% now"
if errorlevel 1 goto no_source
set "TARBALL=%TEMP%\qtbase-everywhere-src-%QT_VER%.tar.xz"
set "URL=https://download.qt.io/official_releases/qt/%QT_MAJMIN%/%QT_VER%/submodules/qtbase-everywhere-src-%QT_VER%.tar.xz"
echo  Downloading %URL%
powershell -NoProfile -ExecutionPolicy Bypass -Command "[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12; $ProgressPreference='SilentlyContinue'; Invoke-WebRequest -UseBasicParsing -Uri '%URL%' -OutFile '%TARBALL%'"
if errorlevel 1 goto download_failed
if not exist "%TARBALL%" goto download_failed
echo  Unpacking...
"%SystemRoot%\System32\tar.exe" -xf "%TARBALL%" -C "%WORK%"
if errorlevel 1 goto unpack_failed
del "%TARBALL%" >nul 2>&1
if not exist "%SRCDIR%\configure.bat" goto unpack_failed
set "SRC=%SRCDIR%"

:have_src
echo  Qt sources : %SRC%

rem ---- 2. Configure (short build folder, the sources have very long paths) ----
if exist "%QBUILD%" rmdir /s /q "%QBUILD%"
mkdir "%QBUILD%"
pushd "%QBUILD%"
set "SUBMODULES="
if /i "%SRCMODE%"=="top" set "SUBMODULES=-submodules qtbase"

echo.
echo  [1/3] Configuring...
call "%SRC%\configure.bat" -static -release -prefix "%QT_STATIC%" -opensource -confirm-license -platform win32-g++ -no-opengl -nomake examples -nomake tests %SUBMODULES%
if errorlevel 1 goto build_failed

echo.
echo  [2/3] Compiling (this is the long part)...
"%CMAKE_EXE%" --build . --parallel
if errorlevel 1 goto build_failed

echo.
echo  [3/3] Installing to %QT_STATIC% ...
"%CMAKE_EXE%" --install .
if errorlevel 1 goto build_failed
popd

if not exist "%QT_STATIC%\lib\cmake\Qt6\Qt6Config.cmake" goto build_failed_nopop
if not exist "%QT_STATIC%\lib\libQt6Widgets.a" goto build_failed_nopop

rem the build tree is several GB and not needed any more
rmdir /s /q "%QBUILD%" >nul 2>&1
echo.
echo  Static Qt %QT_VER% is ready: %QT_STATIC%
exit /b 0

rem ===================================================================
:ask
if defined YES exit /b 0
if defined NOPAUSE exit /b 1
choice /c YN /t 120 /d N /m "%~1"
if errorlevel 2 exit /b 1
exit /b 0

:already
echo  Static Qt %QT_VER% is already built: %QT_STATIC%
exit /b 0
:not_from_build
echo  [!] Run this through build.bat:   build.bat qt
exit /b 1
:no_source
echo  [!] No Qt sources available. Either add the "Sources" component to Qt %QT_VER% in the Qt
echo      Maintenance Tool, or let ASMBolt download qtbase when asked.
exit /b 1
:download_failed
echo  [!] Download failed. Check your connection, or download this file yourself:
echo      %URL%
echo      and unpack it to %WORK%  (so that %WORK%\qtbase-everywhere-src-%QT_VER%\configure.bat exists).
exit /b 1
:unpack_failed
echo  [!] Could not unpack the Qt sources (needs Windows 10+ tar.exe).
exit /b 1
:build_failed
popd
:build_failed_nopop
echo.
echo  [!] The static Qt build failed - scroll up for the first "error" line.
echo      Common causes: not enough disk space, or a previous run was interrupted: delete %WORK%\_b and retry.
exit /b 1
