@echo off
cd /d "%~dp0"

call "%~dp0_setup_vsdev_env.bat"
if errorlevel 1 exit /b 1
call "%~dp0_toolchain.bat" || exit /b 1

echo ****************09b-build_afternight_tests_debug****************

REM Objects whose recorded header dependencies are incomplete would otherwise be linked
REM in stale, mixing header revisions inside one binary. Deleting them here costs one
REM recompile; leaving them costs a crash nobody can attribute.
call "%~dp0check_msbuild_dependency_tracking.bat" --fix

PUSHD ..\..\%AFTERNIGHT_PROJECT_TREE%\tests
REM Build test projects in parallel, but skip per-project post-build deploys.
REM We replay the Qt runtime deployment serially afterward to avoid shared
REM output-folder races between multiple windeployqt invocations.
call msbuild AfterNightTest.slnx /t:Build /p:Configuration=Debug;Platform=x64;PostBuildEventUseInBuild=false /m
if errorlevel 1 exit /b 1
POPD
call "%~dp0_deploy_msvc_test_qt_runtime.bat" debug _d
if errorlevel 1 exit /b 1
PUSHD ..\..\%AFTERNIGHT_PROJECT_TREE%
call msbuild AfterNight.slnx /t:AfterNightExtensionHostLite /p:Configuration=Debug;Platform=x64
if errorlevel 1 exit /b 1
call msbuild AfterNight.slnx /t:AfterNightExtensionHost /p:Configuration=Debug;Platform=x64
if errorlevel 1 exit /b 1
call msbuild AfterNight.slnx /t:AfterNightExtensionRuntimeBackend /p:Configuration=Debug;Platform=x64
if errorlevel 1 exit /b 1
POPD

xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\gtest.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
REM The library parity suite's reference implementations, which nothing that ships imports.
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\raw_rd.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\lcms2-2.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\opencv_imgproc4d.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\opencv_core4d.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libsodium.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\

if not exist "..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\platforms" mkdir "..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\platforms"
REM Qt 6.10.3 package naming remains msvc2022_64 for MSVC toolchains
xcopy /Y ..\..\..\Qt6\6.10.3\msvc2022_64\plugins\platforms\qoffscreend.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\platforms\

echo Done!
