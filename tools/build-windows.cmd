@echo off
setlocal
set "config=release"
if /i "%~1"=="debug" set "config=debug"
if not "%~2"=="" goto usage
if not "%~1"=="" if /i not "%~1"=="%config%" goto usage

set "vs=%VSINSTALLDIR%"
if not defined vs (
    for /f "usebackq delims=" %%V in (`"%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "vs=%%V"
)
if not exist "%vs%\Common7\Tools\VsDevCmd.bat" (
    echo Visual Studio with x86 and x64 C++ tools is required. 1>&2
    exit /b 1
)
pushd "%~dp0.." || exit /b 1
call :build x86
if not errorlevel 1 call :build x64
set "result=%errorlevel%"
popd
exit /b %result%

:build
rem Discard each developer shell's PATH, INCLUDE and LIB before the next target.
setlocal
set "preset=windows-%1-%config%"
echo Building %preset%
call "%vs%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=%1 -host_arch=x64 || exit /b 1
set "options=-DLADYBYTE_BUILD_LBX=ON -DBUILD_TESTING=OFF"
if defined LB_UNIVERSAL_BUILD goto universal
cmake --preset "%preset%" %options% || exit /b 1
cmake --build --preset "%preset%"
exit /b %errorlevel%

:universal
set "deps=%LB_SDK_X86%"
if "%1"=="x64" set "deps=%LB_SDK_X64%"
cmake --preset "%preset%" -B "%LB_UNIVERSAL_BUILD%/%1" %options% ^
    "-DLADYBYTE_WINDOWS_DEPS_BUILD_DIR=%LB_UNIVERSAL_BUILD%/_deps/gvsbuild" ^
    "-DLADYBYTE_WINDOWS_DEPS_ROOT=%deps%" "-DLADYBYTE_GVSBUILD_MSYS_DIR=%LB_SDK_MSYS%" || exit /b 1
cmake --build "%LB_UNIVERSAL_BUILD%/%1"
exit /b %errorlevel%

:usage
echo Usage: build-windows.cmd [Release^|Debug] 1>&2
exit /b 2
