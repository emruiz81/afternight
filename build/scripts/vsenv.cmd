@echo off
REM ===========================================================================
REM vsenv.cmd - runs one command inside the Visual Studio 2026 developer
REM environment for an x64 host and target, from a plain Windows shell.
REM
REM   build\scripts\vsenv.cmd cmake --preset clang-cl-release
REM   build\scripts\vsenv.cmd cmake --build --preset clang-cl-release
REM
REM The CMake presets name their compilers by name - cl, or clang-cl with
REM lld-link and llvm-lib - and build with Ninja, all of which the developer
REM environment puts on the path; Visual Studio and VS Code set it themselves
REM and need none of this. clang-cl is Visual Studio's own LLVM, the "C++
REM Clang tools for Windows" components, whose directory is added here, and
REM CMake and Ninja are the ones Visual Studio carries.
REM
REM Finds Visual Studio through vswhere, the installer's locator, and exits
REM with the command's own exit code.
REM ===========================================================================
setlocal

if "%~1"=="" (
    echo Usage: build\scripts\vsenv.cmd ^<command^> [arguments...]
    exit /b 2
)

if /I "%VSCMD_ARG_HOST_ARCH%"=="x64" if /I "%VSCMD_ARG_TGT_ARCH%"=="x64" goto :run

REM A path under "Program Files (x86)" closes a parenthesized block where it is expanded, so the failures below are
REM reported at labels rather than inside blocks.
set "AN_VSWHERE_DIR=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer"
if not exist "%AN_VSWHERE_DIR%\vswhere.exe" goto :no_vswhere
REM VsDevCmd calls vswhere by name.
set "PATH=%AN_VSWHERE_DIR%;%PATH%"

set "AN_VS="
for /f "usebackq delims=" %%i in (`vswhere.exe -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "AN_VS=%%i"
if not defined AN_VS goto :no_visual_studio
if not exist "%AN_VS%\Common7\Tools\VsDevCmd.bat" goto :no_visual_studio

REM A prompt set up for another architecture is cleared before x64 is set.
if defined VSCMD_VER call "%AN_VS%\Common7\Tools\VsDevCmd.bat" -clean_env -no_logo
call "%AN_VS%\Common7\Tools\VsDevCmd.bat" -arch=x64 -host_arch=x64 -no_logo
if errorlevel 1 exit /b 1
if /I not "%VSCMD_ARG_TGT_ARCH%"=="x64" (
    echo vsenv: the developer environment did not start for x64.
    exit /b 1
)

:run
REM Visual Studio's CMake and Ninja come first, so a CMake installed elsewhere on the path - a newer one, or a release
REM candidate - does not configure the trees this environment is for.
set "AN_VS_CMAKE=%VSINSTALLDIR%Common7\IDE\CommonExtensions\Microsoft\CMake"
if exist "%AN_VS_CMAKE%\Ninja\ninja.exe" set "PATH=%AN_VS_CMAKE%\Ninja;%PATH%"
if exist "%AN_VS_CMAKE%\CMake\bin\cmake.exe" set "PATH=%AN_VS_CMAKE%\CMake\bin;%PATH%"
if exist "%VCINSTALLDIR%Tools\Llvm\x64\bin\clang-cl.exe" set "PATH=%VCINSTALLDIR%Tools\Llvm\x64\bin;%PATH%"
%*
exit /b %ERRORLEVEL%

:no_vswhere
echo vsenv: the Visual Studio installer's vswhere.exe was not found; install Visual Studio 2026.
exit /b 1

:no_visual_studio
echo vsenv: no Visual Studio installation with the C++ build tools was found.
exit /b 1
