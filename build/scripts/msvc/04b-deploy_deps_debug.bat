@echo off
cd /d "%~dp0"
call "%~dp0_toolchain.bat" || exit /b 1

echo ****************04b-deploy_deps_debug****************

python "%~dp0..\tools\deploy_raw_deps.py" --config debug
if errorlevel 1 exit /b 1
echo ****************Deploying MSVC vcpkg deps****************
REM Every library the binaries import is required: a copy that finds no file - a port the triplet does not
REM hold - fails the step here rather than the first program that loads it.
xcopy /Y ..\..\..\openfits\build-msvc-install\bin\openfits-1.0d.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\pugixml.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\openxisf\build-msvc-install\bin\openxisf-1.1d.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\zstd.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libsodium.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\lz4d.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\tiffd.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\tbb12_debug.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
REM A rollback build without the private RAW packages reads camera files through the public
REM LibRaw; the default build imports neither library, and the library parity suite's copy
REM of them is deployed with the tests.
if "%AFTERNIGHT_RAWSPEED%"=="0" (
    xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\raw_rd.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
    xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\lcms2-2.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
)
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libwebp.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libsharpyuv.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\liblzma.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libexpatd.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\Lerc.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\jpeg8.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\intl-8.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\iconv-2.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\gslcblasd.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\gsld.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\fftw3f.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\exiv2.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\deflate.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\brotlidec.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\brotlicommon.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\zd.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\bin\z.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libpng16d.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\avcodec-63.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\avutil-61.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\avformat-63.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\swscale-10.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libx265.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libx264-165.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\aom.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libwebpmux.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\swresample-7.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\debug\bin\libvpld.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1

echo ****************Deploying crashpad_handler****************
xcopy /Y ..\..\..\vcpkg\installed\x64-windows\tools\crashpad\crashpad_handler.exe ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1

REM Qt deployment is handled by windeployqt post-build command in the MSVC solution

xcopy /Y ..\..\..\kddockwidgets\build-msvc-install\bin\kddockwidgets-qt6d.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1

xcopy /Y ..\..\..\python\python\tools_msvc\python3*.dll ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
if exist ..\..\..\python\python\tools_msvc\python.exe xcopy /Y ..\..\..\python\python\tools_msvc\python.exe ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
if exist ..\..\..\python\python\tools_msvc\python3.exe xcopy /Y ..\..\..\python\python\tools_msvc\python3.exe ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
if exist ..\..\..\python\python\tools_msvc\python3.14.exe xcopy /Y ..\..\..\python\python\tools_msvc\python3.14.exe ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
if exist ..\..\..\python\python\tools_msvc\bin\python.exe xcopy /Y ..\..\..\python\python\tools_msvc\bin\python.exe ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
if exist ..\..\..\python\python\tools_msvc\bin\python3.exe xcopy /Y ..\..\..\python\python\tools_msvc\bin\python3.exe ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
if exist ..\..\..\python\python\tools_msvc\bin\python3.14.exe xcopy /Y ..\..\..\python\python\tools_msvc\bin\python3.14.exe ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
xcopy /Y ..\..\..\python\*.zip ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\
REM The bundled runtime is replaced whole: copied over an earlier deployment, it kept every package, distribution record
REM and library its source has since dropped, and the installer ships what this directory holds.
if exist ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\PythonLib rmdir /S /Q ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\PythonLib
xcopy /Y /E ..\..\..\python\python\tools_msvc\DLLs\*.* ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\PythonLib\DLLs\
xcopy /Y /E ..\..\..\python\python\tools_msvc\Lib\site-packages\*.* ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\PythonLib\Lib\site-packages\
xcopy /Y /E ..\..\..\python\python\tools_msvc\Scripts\*.* ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\PythonLib\Scripts\
if exist ..\..\..\python\modules xcopy /Y /I /C /E ..\..\..\python\modules ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\PythonLib\Lib\site-packages\
if exist ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\PythonLib\Lib\site-packages\.gitkeep del /Q ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\PythonLib\Lib\site-packages\.gitkeep


echo ****************Deploying the Visual C++ runtime****************
REM The debug binaries built here import the debug Visual C++ runtime, which the toolset installs with Visual Studio and
REM which may not be redistributed. The release runtime deployed beside them is what the embedded Python and the
REM release-built libraries it loads import: Windows provides the universal CRT and not that runtime, so it is copied
REM from the toolset's own redistributable.
call "%~dp0_setup_vsdev_env.bat" || exit /b 1
cd /d "%~dp0"
set "AFTERNIGHT_VC_CRT="
for /d %%D in ("%VCToolsRedistDir%x64\Microsoft.VC*.CRT") do set "AFTERNIGHT_VC_CRT=%%D"
if not defined AFTERNIGHT_VC_CRT (
    echo The toolset's redistributable Visual C++ runtime was not found under "%VCToolsRedistDir%".
    exit /b 1
)
for %%F in (vcruntime140.dll vcruntime140_1.dll msvcp140.dll) do (
    xcopy /Y "%AFTERNIGHT_VC_CRT%\%%F" ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\ || exit /b 1
)

echo ****************Creating MSVC dirs****************
mkdir ..\..\..\bin\%AFTERNIGHT_BIN_TREE%\debug\accessiblebridge 2>NUL
call deploy_extensions.bat debug

echo Done!
exit /b 0
