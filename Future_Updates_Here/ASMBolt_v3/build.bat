@echo off
setlocal EnableExtensions
title ASMBolt build
cd /d "%~dp0"
set "ROOT=%~dp0"

rem ===================================================================
rem  ASMBolt build system for Windows  (Qt 6 + the MinGW that ships with Qt)
rem
rem    build.bat                 menu
rem    build.bat portable        folder with ASMBolt.exe + DLLs, plus a .zip
rem    build.bat single          ONE exe with Qt, runtime and fonts inside (needs static Qt, see below)
rem    build.bat installer       ASMBolt-x.y.z-win64-setup.exe  (built with Inno Setup)
rem    build.bat all             all three
rem    build.bat qt              build the static Qt that "single" needs (one time, 20-60 min)
rem    build.bat debug           debug build of the portable folder
rem
rem  Options (combine freely):  clean   nozip   nopause   yes
rem    clean    wipe the build folders first
rem    nozip    do not create the portable .zip
rem    nopause  never wait for a key (scripts, CI)
rem    yes      answer every question with Yes (download Lilex, build static Qt, install Inno Setup)
rem
rem  Overrides, set before running:
rem    set QT_ROOT=D:\Qt                        folder that holds 6.x.y and Tools
rem    set QT_KIT=D:\Qt\6.12.1\mingw_64         a specific Qt kit
rem    set MINGW=D:\Qt\Tools\mingw1510_64       a specific MinGW
rem    set QT_STATIC=D:\Qt\static\6.12.1        where the static Qt lives / is built
rem
rem  Results go to dist\ :  ASMBolt-X.Y.Z-win64-portable.zip   ASMBolt-X.Y.Z-win64-single.exe
rem                         ASMBolt-X.Y.Z-win64-setup.exe      SHA256SUMS-windows.txt
rem ===================================================================

set "CFG=Release"
set "CLEAN="
set "NOPAUSE="
set "NOZIP="
set "YES="
set "SHOWHELP="
set "DO_PORTABLE="
set "DO_SINGLE="
set "DO_INSTALLER="
set "DO_QT="
set "ANYTARGET="
set "FAILS="
set "PORTABLE_REL_DONE="
for %%A in (%*) do call :parse_arg "%%~A"

if defined SHOWHELP goto usage
if "%~1"=="" goto menu
if not defined ANYTARGET set "DO_PORTABLE=1"

:start
echo.
echo  ==== ASMBolt build ====

rem ---- a running ASMBolt.exe cannot be overwritten ----
tasklist /fi "imagename eq ASMBolt.exe" 2>nul | find /i "ASMBolt.exe" >nul && goto still_running

call :detect_env
if errorlevel 1 goto failed_quiet

if defined DO_QT call :step_qt
if defined DO_PORTABLE call :step_portable
if defined DO_SINGLE call :step_single
if defined DO_INSTALLER call :step_installer

call :checksums
goto summary

rem ===================================================================
rem  steps (always return 0; failures are collected in FAILS)
rem ===================================================================
:step_qt
call :build_static_qt
if errorlevel 1 set "FAILS=%FAILS% static-qt"
exit /b 0

:step_portable
call :make_portable %CFG%
if errorlevel 1 set "FAILS=%FAILS% portable"
exit /b 0

:step_single
call :make_single
if errorlevel 1 set "FAILS=%FAILS% single"
exit /b 0

:step_installer
call :make_installer
if errorlevel 1 set "FAILS=%FAILS% installer"
exit /b 0

rem ===================================================================
rem  environment: Qt kit, MinGW, Ninja, CMake, versions
rem ===================================================================
:detect_env
if not defined QT_ROOT if defined QT_KIT for %%I in ("%QT_KIT%\..\..") do set "QT_ROOT=%%~fI"
if not defined QT_ROOT for %%D in (C D E F G H) do if not defined QT_ROOT if exist "%%D:\Qt\" set "QT_ROOT=%%D:\Qt"
if not defined QT_ROOT goto de_no_qt
if "%QT_ROOT:~-1%"=="\" set "QT_ROOT=%QT_ROOT:~0,-1%"

set "CMAKE_EXE="
where cmake >nul 2>&1 && set "CMAKE_EXE=cmake"
if not defined CMAKE_EXE for /d %%C in ("%QT_ROOT%\Tools\CMake*") do if exist "%%~fC\bin\cmake.exe" set "CMAKE_EXE=%%~fC\bin\cmake.exe"
if not defined CMAKE_EXE goto de_no_cmake

rem newest Qt kit / MinGW / Ninja (scripts\detect-qt.cmake)
set "ENVFILE=%TEMP%\asmbolt-env-%RANDOM%.bat"
"%CMAKE_EXE%" -DOUT="%ENVFILE%" -DROOT="%ROOT:~0,-1%" -DQT_ROOT="%QT_ROOT%" -P "%ROOT%scripts\detect-qt.cmake"
if errorlevel 1 exit /b 1
call "%ENVFILE%"
del "%ENVFILE%" >nul 2>&1

set "GEN=Ninja"
where ninja >nul 2>&1
if errorlevel 1 if not defined NINJA_DIR set "GEN=MinGW Makefiles"
set "PATH=%MINGW%\bin;%QT_KIT%\bin;%NINJA_DIR%;%PATH%"
if not defined APP_VERSION set "APP_VERSION=0.0.0"
if not defined QT_STATIC set "QT_STATIC=%QT_ROOT%\static\%QT_VER%"

echo  Version: %APP_VERSION%
echo  CMake  : %CMAKE_EXE%
echo  Gen    : %GEN%
echo.

rem a zip made on a PC whose clock is ahead unpacks with "future" dates, which makes Ninja loop forever
"%CMAKE_EXE%" -DROOT="%ROOT:~0,-1%" -P "%ROOT%scripts\fix-timestamps.cmake"
if not exist "%ROOT%dist" mkdir "%ROOT%dist"
exit /b 0

:de_no_qt
echo  [!] Could not find a Qt folder on drives C: to H:.
echo      Set it manually, e.g.:   set QT_ROOT=D:\Qt   then run build.bat again.
exit /b 1
:de_no_cmake
echo  [!] CMake not found. Qt Maintenance Tool ^> Add components ^> Developer and Designer Tools ^> CMake.
exit /b 1

rem ===================================================================
rem  helpers
rem ===================================================================
:ask
if defined YES exit /b 0
if defined NOPAUSE exit /b 1
choice /c YN /t 120 /d N /m "%~1"
if errorlevel 2 exit /b 1
exit /b 0

rem Lilex is the default editor font. The portable folder ships it as files, the single exe embeds it.
:ensure_fonts
set "HAVEFONT="
for /r "%ROOT%fonts" %%F in (*.ttf *.otf) do set "HAVEFONT=1"
if defined HAVEFONT exit /b 0
echo.
echo  No fonts in the fonts folder: the editor would fall back to Consolas.
call :ask "Download Lilex (open-source coding font, ~5 MB) now"
if errorlevel 1 exit /b 0
powershell -NoProfile -ExecutionPolicy Bypass -File "%ROOT%install-lilex.ps1"
if errorlevel 1 echo  [!] Could not download Lilex - continuing without it.
exit /b 0

rem  in: BDIR QPREFIX BCFG XARGS    out: %BDIR%\ASMBolt.exe
:compile
set "STAMP=%GEN%;%QPREFIX%;%MINGW%;%BCFG%;%XARGS%"
if defined CLEAN if exist "%BDIR%" rmdir /s /q "%BDIR%"
if exist "%BDIR%\CMakeCache.txt" if not exist "%BDIR%\asmbolt.stamp" rmdir /s /q "%BDIR%"
set "OLDSTAMP="
if exist "%BDIR%\asmbolt.stamp" set /p OLDSTAMP=<"%BDIR%\asmbolt.stamp"
if defined OLDSTAMP if /i not "%OLDSTAMP%"=="%STAMP%" rmdir /s /q "%BDIR%"

echo  [1/3] Configuring %BCFG% ...
"%CMAKE_EXE%" -S . -B "%BDIR%" -G "%GEN%" -DCMAKE_BUILD_TYPE=%BCFG% -DCMAKE_PREFIX_PATH="%QPREFIX%" -DCMAKE_CXX_COMPILER="%MINGW%\bin\g++.exe" %XARGS%
if errorlevel 1 goto cp_failed
>"%BDIR%\asmbolt.stamp" echo %STAMP%
echo.
echo  [2/3] Compiling ...
"%CMAKE_EXE%" --build "%BDIR%" --parallel
if errorlevel 1 goto cp_failed
if not exist "%BDIR%\ASMBolt.exe" goto cp_no_exe
exit /b 0
:cp_failed
echo.
echo  [!] Build failed - scroll up for the first "error:" line.
exit /b 1
:cp_no_exe
echo  [!] The build finished but %BDIR%\ASMBolt.exe was not created.
exit /b 1

rem ===================================================================
rem  FORM 1: portable folder + zip
rem  arg1 = Release or Debug, arg2 = nozip (optional)
rem ===================================================================
:make_portable
set "PCFG=%~1"
set "PBUILD=%ROOT%build-win"
set "PNAME=ASMBolt"
set "PZIPTAG=portable"
if /i "%PCFG%"=="Debug" set "PBUILD=%ROOT%build-win-debug"
if /i "%PCFG%"=="Debug" set "PNAME=ASMBolt-debug"
if /i "%PCFG%"=="Debug" set "PZIPTAG=portable-debug"
if /i "%PCFG%"=="Release" if defined PORTABLE_REL_DONE exit /b 0
set "PDIST=%ROOT%dist\%PNAME%"
set "PZIP=%ROOT%dist\ASMBolt-%APP_VERSION%-win64-%PZIPTAG%.zip"

echo.
echo  ---- Portable folder (%PCFG%) ----
call :ensure_fonts
set "BDIR=%PBUILD%"
set "QPREFIX=%QT_KIT%"
set "BCFG=%PCFG%"
set "XARGS="
call :compile
if errorlevel 1 exit /b 1

echo.
echo  [3/3] Packaging into %PDIST% ...
if not exist "%QT_KIT%\bin\windeployqt.exe" goto mp_no_deploy
if exist "%PDIST%" rmdir /s /q "%PDIST%"
if exist "%PDIST%" goto mp_locked
mkdir "%PDIST%"
copy /y "%PBUILD%\ASMBolt.exe" "%PDIST%\" >nul
if errorlevel 1 exit /b 1
if exist "fonts" xcopy /e /i /y "fonts" "%PDIST%\fonts" >nul
if exist "examples" xcopy /e /i /y "examples" "%PDIST%\examples" >nul

"%QT_KIT%\bin\windeployqt.exe" --no-translations --no-opengl-sw --compiler-runtime "%PDIST%\ASMBolt.exe"
if errorlevel 1 "%QT_KIT%\bin\windeployqt.exe" --no-translations --compiler-runtime "%PDIST%\ASMBolt.exe"
if errorlevel 1 exit /b 1

rem windeployqt normally copies the MinGW runtime; make sure, the app does not start without it
for %%F in (libgcc_s_seh-1.dll libstdc++-6.dll libwinpthread-1.dll) do if not exist "%PDIST%\%%F" if exist "%MINGW%\bin\%%F" copy /y "%MINGW%\bin\%%F" "%PDIST%\" >nul

mkdir "%PDIST%\tools"
echo Drop portable assemblers here (nasm, fasm, uasm, ...) and press Rescan in ASMBolt.> "%PDIST%\tools\README.txt"

set "MISSING="
for %%F in (ASMBolt.exe Qt6Core.dll Qt6Gui.dll Qt6Widgets.dll platforms\qwindows.dll libstdc++-6.dll libwinpthread-1.dll) do if not exist "%PDIST%\%%F" set "MISSING=%%F"
if defined MISSING goto mp_missing

if /i "%~2"=="nozip" goto mp_zip_done
if defined NOZIP goto mp_zip_done
echo  Creating %PZIP% ...
if exist "%PZIP%" del /q "%PZIP%"
"%SystemRoot%\System32\tar.exe" -a -c -f "%PZIP%" -C "%ROOT%dist" "%PNAME%"
if errorlevel 1 powershell -NoProfile -ExecutionPolicy Bypass -Command "Compress-Archive -Path '%PDIST%' -DestinationPath '%PZIP%' -Force"
if errorlevel 1 echo  [!] Could not create the zip. The folder %PDIST% is still complete.
:mp_zip_done
if /i "%PCFG%"=="Release" set "PORTABLE_REL_DONE=1"
echo  Portable build ready: %PDIST%
exit /b 0
:mp_no_deploy
echo  [!] windeployqt.exe not found in %QT_KIT%\bin
exit /b 1
:mp_locked
echo  [!] Could not clear %PDIST% - is a file in it open (ASMBolt running, Explorer window)?
exit /b 1
:mp_missing
echo  [!] The package is incomplete: %MISSING% is missing from %PDIST%.
echo      The compiler and Qt versions may not match. Try:  build.bat clean
exit /b 1

rem ===================================================================
rem  FORM 2: single exe (static Qt, static runtime, fonts compiled in)
rem ===================================================================
:make_single
echo.
echo  ---- Single exe ----
if /i "%CFG%"=="Debug" echo  Note: the single exe is always a Release build.
if exist "%QT_STATIC%\lib\cmake\Qt6\Qt6Config.cmake" goto ms_have_qt
echo  A single exe needs a static Qt, which is not built yet.
call :build_static_qt
if errorlevel 1 exit /b 1
:ms_have_qt
call :ensure_fonts
set "BDIR=%ROOT%build-win-static"
set "QPREFIX=%QT_STATIC%"
set "BCFG=Release"
set "XARGS=-DASMBOLT_STATIC=ON"
call :compile
if errorlevel 1 exit /b 1

rem prove it is self-contained: no Qt / MinGW DLL may be imported
"%MINGW%\bin\objdump.exe" -p "%BDIR%\ASMBolt.exe" | findstr /i /c:"DLL Name" > "%TEMP%\asmbolt-dlls.txt"
findstr /i "Qt6 libstdc libgcc_s libwinpthread" "%TEMP%\asmbolt-dlls.txt" >nul && goto ms_not_static
del "%TEMP%\asmbolt-dlls.txt" >nul 2>&1

set "SEXE=%ROOT%dist\ASMBolt-%APP_VERSION%-win64-single.exe"
copy /y "%BDIR%\ASMBolt.exe" "%SEXE%" >nul
if errorlevel 1 exit /b 1
echo  Single exe ready: %SEXE%
exit /b 0
:ms_not_static
echo  [!] The exe still depends on these DLLs, so it is not self-contained:
type "%TEMP%\asmbolt-dlls.txt"
echo      Is QT_STATIC pointing at a static Qt?  Current: %QT_STATIC%
exit /b 1

:build_static_qt
call "%ROOT%scripts\build-static-qt.bat"
if errorlevel 1 exit /b 1
exit /b 0

rem ===================================================================
rem  FORM 3: installer (Inno Setup compiles the portable folder into one setup exe)
rem ===================================================================
:make_installer
echo.
echo  ---- Installer ----
call :make_portable Release nozip
if errorlevel 1 exit /b 1
call :find_iscc
if defined ISCC goto mi_have
call :install_inno
call :find_iscc
if defined ISCC goto mi_have
echo  [!] Inno Setup is required to build the installer. Install it from https://jrsoftware.org/isdl.php
echo      (or run  build.bat installer yes  to let this script do it), then run this again.
exit /b 1
:mi_have
echo  Inno Setup: %ISCC%
"%ISCC%" /Q "/DAppVersion=%APP_VERSION%" "/DSourceDir=%ROOT%dist\ASMBolt" "/DOutDir=%ROOT%dist" "%ROOT%installer\ASMBolt.iss"
if errorlevel 1 exit /b 1
echo  Installer ready: %ROOT%dist\ASMBolt-%APP_VERSION%-win64-setup.exe
exit /b 0

:find_iscc
set "ISCC="
where ISCC >nul 2>&1 && set "ISCC=ISCC"
if defined ISCC exit /b 0
set "PF86=%ProgramFiles(x86)%"
for /d %%D in ("%LOCALAPPDATA%\Programs\Inno Setup*" "%PF86%\Inno Setup*" "%ProgramFiles%\Inno Setup*") do if exist "%%~fD\ISCC.exe" set "ISCC=%%~fD\ISCC.exe"
exit /b 0

:install_inno
echo.
echo  Inno Setup (the free tool that builds installers) was not found.
call :ask "Download and install it now (about 7 MB, no admin rights needed)"
if errorlevel 1 exit /b 1
set "INNOEXE=%TEMP%\asmbolt-innosetup.exe"
set "INNODIR=%LOCALAPPDATA%\Programs\Inno Setup 6"
echo  Downloading from jrsoftware.org ...
powershell -NoProfile -ExecutionPolicy Bypass -Command "[Net.ServicePointManager]::SecurityProtocol=[Net.SecurityProtocolType]::Tls12; $ProgressPreference='SilentlyContinue'; Invoke-WebRequest -UseBasicParsing -Uri 'https://jrsoftware.org/download.php/is.exe' -OutFile '%INNOEXE%'"
if errorlevel 1 exit /b 1
echo  Installing ...
start /wait "" "%INNOEXE%" /VERYSILENT /SUPPRESSMSGBOXES /NORESTART /SP- /CURRENTUSER "/DIR=%INNODIR%"
del "%INNOEXE%" >nul 2>&1
exit /b 0

rem ===================================================================
:checksums
powershell -NoProfile -ExecutionPolicy Bypass -Command "Get-ChildItem -LiteralPath '%ROOT%dist' -File | Where-Object { $_.Name -like 'ASMBolt-*-win64-*' } | ForEach-Object { '{0}  {1}' -f (Get-FileHash -LiteralPath $_.FullName -Algorithm SHA256).Hash.ToLower(), $_.Name } | Set-Content -Encoding ascii -LiteralPath '%ROOT%dist\SHA256SUMS-windows.txt'" >nul 2>&1
exit /b 0

:summary
echo.
echo  ============================================================
if defined FAILS echo   FINISHED WITH PROBLEMS - failed:%FAILS%
if not defined FAILS echo   DONE
echo   Files in %ROOT%dist :
for %%F in ("%ROOT%dist\ASMBolt-*-win64-*.*") do echo      %%~nxF   %%~zF bytes
echo  ============================================================
echo.
if defined FAILS goto fail_pause
if defined NOPAUSE goto end
if not exist "%ROOT%dist\ASMBolt\ASMBolt.exe" goto end
choice /c YN /t 20 /d N /m "Launch the portable ASMBolt now"
if errorlevel 2 goto end
start "" "%ROOT%dist\ASMBolt\ASMBolt.exe"
goto end

rem ===================================================================
:menu
echo.
echo  ==== ASMBolt build menu ====
echo.
echo   1  Portable folder + zip     exe + DLLs, no install
echo   2  Single exe                everything inside one file
echo   3  Installer                 ASMBolt-x.y.z-win64-setup.exe
echo   4  All three
echo   5  Build the static Qt       one time, needed by option 2
echo   Q  Quit
echo.
choice /c 12345Q /n /m " Choose: "
if errorlevel 6 goto end
if errorlevel 5 set "DO_QT=1" & goto start
if errorlevel 4 set "DO_PORTABLE=1" & set "DO_SINGLE=1" & set "DO_INSTALLER=1" & goto start
if errorlevel 3 set "DO_INSTALLER=1" & goto start
if errorlevel 2 set "DO_SINGLE=1" & goto start
set "DO_PORTABLE=1"
goto start

:parse_arg
if /i "%~1"=="debug" set "CFG=Debug"
if /i "%~1"=="clean" set "CLEAN=1"
if /i "%~1"=="nopause" set "NOPAUSE=1"
if /i "%~1"=="nozip" set "NOZIP=1"
if /i "%~1"=="yes" set "YES=1"
if /i "%~1"=="y" set "YES=1"
if /i "%~1"=="help" set "SHOWHELP=1"
if /i "%~1"=="/?" set "SHOWHELP=1"
if /i "%~1"=="-h" set "SHOWHELP=1"
if /i "%~1"=="--help" set "SHOWHELP=1"
if /i "%~1"=="portable" set "DO_PORTABLE=1" & set "ANYTARGET=1"
if /i "%~1"=="single" set "DO_SINGLE=1" & set "ANYTARGET=1"
if /i "%~1"=="onefile" set "DO_SINGLE=1" & set "ANYTARGET=1"
if /i "%~1"=="installer" set "DO_INSTALLER=1" & set "ANYTARGET=1"
if /i "%~1"=="setup" set "DO_INSTALLER=1" & set "ANYTARGET=1"
if /i "%~1"=="all" set "DO_PORTABLE=1" & set "DO_SINGLE=1" & set "DO_INSTALLER=1" & set "ANYTARGET=1"
if /i "%~1"=="qt" set "DO_QT=1" & set "ANYTARGET=1"
exit /b 0

:usage
echo.
echo  ASMBolt build.bat
echo.
echo    build.bat                 menu
echo    build.bat portable        folder with exe + DLLs, plus a zip
echo    build.bat single          one exe with everything inside (needs a static Qt)
echo    build.bat installer       setup exe built with Inno Setup
echo    build.bat all             all three
echo    build.bat qt              build the static Qt once (20-60 min)
echo    build.bat debug           debug build of the portable folder
echo.
echo    options: clean  nozip  nopause  yes
echo    details: docs\BUILDING.md
echo.
goto end

rem ===================================================================
:still_running
echo  [!] ASMBolt.exe is still running. Close it, then run build.bat again.
goto fail_pause
:failed_quiet
echo.
echo  [!] Setup failed - see the message above.
:fail_pause
echo.
if not defined NOPAUSE pause
endlocal
exit /b 1

:end
endlocal
exit /b 0
