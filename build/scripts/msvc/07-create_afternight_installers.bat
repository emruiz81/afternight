@echo off
cd /d "%~dp0"
call "%~dp0_toolchain.bat" || exit /b 1

echo ****************07-create_afternight_installers****************

PUSHD ..\..\..\installer
CALL "C:\Program Files (x86)\Inno Setup 6\ISCC" win_installer.iss /DBinTree=%AFTERNIGHT_BIN_TREE%
CALL "C:\Program Files (x86)\Inno Setup 6\ISCC" win_installer.iss /DBinTree=%AFTERNIGHT_BIN_TREE% /DADMIN
POPD

echo Done!
