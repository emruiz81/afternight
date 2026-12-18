@echo off
cd /d "%~dp0"
call "%~dp0_toolchain.bat" || exit /b 1

echo ****************07-create_afternight_installers****************

REM The installer states no version of its own: it is handed the one the application states.
set "AN_VERSION="
for /f tokens^=2^ delims^=^" %%v in ('findstr /L /C:"kProductVersion[] = " "..\..\..\src\AfterNightShellCore\core\ApplicationSession.h"') do set "AN_VERSION=%%v"
if not defined AN_VERSION (
    echo ERROR: src\AfterNightShellCore\core\ApplicationSession.h states no kProductVersion
    exit /b 1
)

PUSHD ..\..\..\installer
CALL "C:\Program Files (x86)\Inno Setup 6\ISCC" win_installer.iss /DMyAppVersion=%AN_VERSION% /DBinTree=%AFTERNIGHT_BIN_TREE%
CALL "C:\Program Files (x86)\Inno Setup 6\ISCC" win_installer.iss /DMyAppVersion=%AN_VERSION% /DBinTree=%AFTERNIGHT_BIN_TREE% /DADMIN
POPD

echo Done!
