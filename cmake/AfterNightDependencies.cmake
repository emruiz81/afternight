# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# Every external library the build links, as an imported target, found where the dependency steps install it.
#
# This is the only place a dependency's location or a library's file name is written: a target links an imported
# target (an::<name>) and never a path. The roots are the trees the install scripts fill - vcpkg's installed tree for
# the preset's triplet, the OpenFITS and OpenXISF install trees, the repository's Qt and the bundled Python - so moving
# a dependency to another root changes this file alone.
#
# A library's headers are system include directories of its imported target (/external:I, -imsvc, -isystem), so a
# warning inside another project's header is not this repository's to fix and fails no build.
#
# Each imported target is stated here, with its files per configuration, rather than taken from the CMake
# configuration a vcpkg port installs beside it: those configurations add definitions the build was never compiled
# with - oneTBB's TBB_USE_DEBUG in Debug, GoogleTest's GTEST_LINKED_AS_SHARED_LIBRARY - and a definition gained
# without anyone writing it changes what a unit compiles to.

include_guard(GLOBAL)

if(NOT DEFINED AN_VCPKG_TRIPLET OR AN_VCPKG_TRIPLET STREQUAL "")
    message(FATAL_ERROR "AN_VCPKG_TRIPLET names the vcpkg triplet whose installed tree the build links; configure "
                        "through a preset (CMakePresets.json), which names it")
endif()
set(AN_VCPKG_ROOT "${CMAKE_SOURCE_DIR}/vcpkg/installed/${AN_VCPKG_TRIPLET}")
if(NOT IS_DIRECTORY "${AN_VCPKG_ROOT}/include")
    message(FATAL_ERROR "${AN_VCPKG_ROOT} holds no installed tree; install the dependencies first")
endif()

# The interpreter that runs the build's own tools: the suites' launcher and the deployment. The one on the path comes
# first, as it does for every tool a person runs by hand, and the build names the interpreter itself rather than an alias
# in front of it (Windows' app execution aliases start it as another process), so the process CTest starts and stops is
# the launcher's own.
if(NOT CMAKE_SCRIPT_MODE_FILE)
    set(Python3_FIND_REGISTRY LAST)
    find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
    execute_process(COMMAND "${Python3_EXECUTABLE}" -c "import sys; print(sys.executable)"
                    OUTPUT_VARIABLE AN_PYTHON OUTPUT_STRIP_TRAILING_WHITESPACE RESULT_VARIABLE _an_result)
    if(NOT _an_result EQUAL 0 OR NOT EXISTS "${AN_PYTHON}")
        message(FATAL_ERROR "${Python3_EXECUTABLE} does not say where its interpreter is")
    endif()
    file(TO_CMAKE_PATH "${AN_PYTHON}" AN_PYTHON)
    unset(_an_result)
endif()

# The repository's Qt, by the version the Premake definitions name, and the bundled Python.
file(STRINGS "${CMAKE_SOURCE_DIR}/build/premake/afternight-common.lua" _an_qt_version
     REGEX "^AfterNightCommon\\.QT_VERSION = \"[0-9.]+\"")
string(REGEX MATCH "[0-9]+\\.[0-9]+\\.[0-9]+" AN_QT_VERSION "${_an_qt_version}")
unset(_an_qt_version)
set_property(DIRECTORY "${CMAKE_SOURCE_DIR}" APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
             "${CMAKE_SOURCE_DIR}/build/premake/afternight-common.lua")
if(WIN32)
    set(AN_QT_ROOT "${CMAKE_SOURCE_DIR}/Qt6/${AN_QT_VERSION}/msvc2022_64")
    set(AN_OPENFITS_ROOT "${CMAKE_SOURCE_DIR}/openfits/build-msvc-install")
    set(AN_OPENXISF_ROOT "${CMAKE_SOURCE_DIR}/openxisf/build-msvc-install")
    set(AN_PYTHON_ROOT "${CMAKE_SOURCE_DIR}/python/python/tools_msvc")
else()
    set(AN_QT_ROOT "${CMAKE_SOURCE_DIR}/Qt6/${AN_QT_VERSION}/gcc_64")
    set(AN_OPENFITS_ROOT "${CMAKE_SOURCE_DIR}/openfits/build-clang-install")
    set(AN_OPENXISF_ROOT "${CMAKE_SOURCE_DIR}/openxisf/build-clang-install")
    set(AN_PYTHON_ROOT "${CMAKE_SOURCE_DIR}/python/python/tools_linux")
endif()

# Qt, through its own CMake package, as Qt intends it to be used: each module's target carries its include
# directories, its definitions and what it asks of a compiler, and the package brings the resource compiler and moc
# with it; Qt Test is the suites'. It is found in the repository's Qt alone, at the exact version, so a Qt installed
# elsewhere is never taken instead.
if(NOT CMAKE_SCRIPT_MODE_FILE)
    find_package(Qt6 ${AN_QT_VERSION} EXACT REQUIRED COMPONENTS Core Gui Widgets Svg Sql Network Concurrent Test
                 PATHS "${AN_QT_ROOT}" NO_DEFAULT_PATH)
    # On Linux, Qt's Gui module names OpenGL in its link interface - the system's libOpenGL and libGLX - for a program
    # that calls OpenGL itself. The product calls none: Qt's own libraries load what they draw with, and libQt6Gui needs
    # neither of the two, so a binary that linked them would need two libraries of the system Qt does not.
    if(NOT WIN32 AND TARGET WrapOpenGL::WrapOpenGL)
        set_property(TARGET WrapOpenGL::WrapOpenGL PROPERTY INTERFACE_LINK_LIBRARIES "")
    endif()
endif()

# One static or import library of vcpkg's tree as an imported target, by its file's base name: on Windows
# <name>.lib under lib/ and debug/lib/, on Linux lib<name>.a under the same.
function(_an_vcpkg_library target name)
    if(WIN32)
        set(release "${AN_VCPKG_ROOT}/lib/${name}.lib")
        set(debug "${AN_VCPKG_ROOT}/debug/lib/${name}.lib")
    else()
        set(release "${AN_VCPKG_ROOT}/lib/lib${name}.a")
        set(debug "${AN_VCPKG_ROOT}/debug/lib/lib${name}.a")
    endif()
    if(CMAKE_BUILD_TYPE STREQUAL "Debug" AND EXISTS "${debug}")
        set(location "${debug}")
    else()
        set(location "${release}")
    endif()
    if(NOT EXISTS "${location}")
        message(FATAL_ERROR "${location} does not exist; the dependency steps install ${name} there")
    endif()
    add_library(${target} STATIC IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_LOCATION "${location}")
    target_include_directories(${target} SYSTEM INTERFACE "${AN_VCPKG_ROOT}/include")
endfunction()

# vcpkg's header-only libraries, spdlog and fmt among them: the installed tree's include directory.
add_library(an::vcpkg_headers INTERFACE IMPORTED GLOBAL)
target_include_directories(an::vcpkg_headers SYSTEM INTERFACE "${AN_VCPKG_ROOT}/include")

# Crashpad's client: four static libraries, linked in this order. On Linux its headers live under include/crashpad as
# well, and its client references zlib, which resolves to vcpkg's static archive.
_an_vcpkg_library(an::crashpad_client vcpkg_crashpad_client)
_an_vcpkg_library(an::crashpad_util vcpkg_crashpad_util)
_an_vcpkg_library(an::crashpad_base vcpkg_crashpad_base)
_an_vcpkg_library(an::crashpad_client_common vcpkg_crashpad_client_common)
if(NOT WIN32)
    _an_vcpkg_library(an::zlib z)
    foreach(_an_part client util base client_common)
        target_include_directories(an::crashpad_${_an_part} SYSTEM INTERFACE "${AN_VCPKG_ROOT}/include/crashpad")
    endforeach()
    unset(_an_part)
endif()

# Where Crashpad's handler, which the crash handler starts as its own process, is installed.
if(WIN32)
    set(AN_CRASHPAD_HANDLER "${AN_VCPKG_ROOT}/tools/crashpad/crashpad_handler.exe")
else()
    set(AN_CRASHPAD_HANDLER "${AN_VCPKG_ROOT}/tools/crashpad/crashpad_handler")
endif()

if(CMAKE_BUILD_TYPE STREQUAL "Debug")
    set(_an_debug TRUE)
else()
    set(_an_debug FALSE)
endif()

# The folders a deployment finds the dependencies' run-time libraries in, when a binary imports one that no imported
# target declares (a library's own dependency): vcpkg's, OpenFITS's and OpenXISF's, for the configuration.
if(WIN32)
    if(_an_debug)
        set_property(GLOBAL PROPERTY AN_RUNTIME_SEARCH "${AN_VCPKG_ROOT}/debug/bin")
    else()
        set_property(GLOBAL PROPERTY AN_RUNTIME_SEARCH "${AN_VCPKG_ROOT}/bin")
    endif()
    set_property(GLOBAL APPEND PROPERTY AN_RUNTIME_SEARCH "${AN_OPENFITS_ROOT}/bin" "${AN_OPENXISF_ROOT}/bin")
endif()

# One shared library on Windows as an imported target: its import library, which a link names, and its DLL, which a
# deployment copies. LIB and DLL are the files' names in the release configuration; DEBUG_LIB and DEBUG_DLL in the debug
# one, when they differ. ROOT holds lib/ and bin/, and the debug ones under debug/ unless DEBUG_ROOT names another.
function(_an_windows_shared target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "ROOT;DEBUG_ROOT;LIB;DLL;DEBUG_LIB;DEBUG_DLL;LIB_DIRECTORY;DLL_DIRECTORY"
                          "INCLUDE")
    if(NOT ARG_DEBUG_ROOT)
        set(ARG_DEBUG_ROOT "${ARG_ROOT}/debug")
    endif()
    if(NOT ARG_LIB_DIRECTORY)
        set(ARG_LIB_DIRECTORY lib)
    endif()
    if(NOT ARG_DLL_DIRECTORY)
        set(ARG_DLL_DIRECTORY bin)
    endif()
    if(_an_debug)
        set(root "${ARG_DEBUG_ROOT}")
        if(ARG_DEBUG_LIB)
            set(ARG_LIB "${ARG_DEBUG_LIB}")
        endif()
        if(ARG_DEBUG_DLL)
            set(ARG_DLL "${ARG_DEBUG_DLL}")
        endif()
    else()
        set(root "${ARG_ROOT}")
    endif()
    cmake_path(APPEND root "${ARG_LIB_DIRECTORY}" "${ARG_LIB}.lib" OUTPUT_VARIABLE implib)
    cmake_path(APPEND root "${ARG_DLL_DIRECTORY}" "${ARG_DLL}.dll" OUTPUT_VARIABLE dll)
    cmake_path(NORMAL_PATH implib)
    cmake_path(NORMAL_PATH dll)
    foreach(file IN ITEMS "${implib}" "${dll}")
        if(NOT EXISTS "${file}")
            message(FATAL_ERROR "${file} does not exist; the dependency steps install it there")
        endif()
    endforeach()
    add_library(${target} SHARED IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES IMPORTED_IMPLIB "${implib}" IMPORTED_LOCATION "${dll}")
    if(ARG_INCLUDE)
        target_include_directories(${target} SYSTEM INTERFACE ${ARG_INCLUDE})
    endif()
endfunction()

# One of vcpkg's shared libraries on Windows: <lib> and <dll> as above, with the installed tree's headers.
function(_an_vcpkg_shared target lib dll)
    cmake_parse_arguments(PARSE_ARGV 3 ARG "" "" "DEBUG")
    set(debug "")
    if(ARG_DEBUG)
        list(GET ARG_DEBUG 0 debug_lib)
        list(GET ARG_DEBUG 1 debug_dll)
        set(debug DEBUG_LIB "${debug_lib}" DEBUG_DLL "${debug_dll}")
    endif()
    _an_windows_shared(${target} ROOT "${AN_VCPKG_ROOT}" LIB "${lib}" DLL "${dll}" ${debug}
                       INCLUDE "${AN_VCPKG_ROOT}/include")
endfunction()

# A library a Linux link names as -l<name>, with the link directory it is found in when it is not the system's.
function(_an_named_library target)
    cmake_parse_arguments(PARSE_ARGV 1 ARG "" "" "NAMES;DIRECTORY;INCLUDE")
    add_library(${target} INTERFACE IMPORTED GLOBAL)
    set_target_properties(${target} PROPERTIES INTERFACE_LINK_LIBRARIES "${ARG_NAMES}")
    if(ARG_DIRECTORY)
        set_target_properties(${target} PROPERTIES INTERFACE_LINK_DIRECTORIES "${ARG_DIRECTORY}")
    endif()
    if(ARG_INCLUDE)
        target_include_directories(${target} SYSTEM INTERFACE ${ARG_INCLUDE})
    endif()
endfunction()

if(WIN32)
    # The engine's own dependencies, which every binary that loads the engine loads with it.
    _an_vcpkg_shared(an::tbb tbb12 tbb12 DEBUG tbb12_debug tbb12_debug)
    _an_vcpkg_shared(an::fftw3f fftw3f fftw3f)
    _an_vcpkg_shared(an::gsl gsl gsl DEBUG gsld gsld)
    _an_vcpkg_shared(an::gslcblas gslcblas gslcblas DEBUG gslcblasd gslcblasd)
    _an_vcpkg_shared(an::tiff tiff tiff DEBUG tiffd tiffd)
    _an_vcpkg_shared(an::png libpng16 libpng16 DEBUG libpng16d libpng16d)
    _an_vcpkg_shared(an::jpeg jpeg jpeg8)
    _an_vcpkg_shared(an::exiv2 exiv2 exiv2)
    # FFmpeg's libraries carry their major version in the DLL's name.
    _an_vcpkg_shared(an::avformat avformat avformat-63)
    _an_vcpkg_shared(an::avcodec avcodec avcodec-63)
    _an_vcpkg_shared(an::avutil avutil avutil-61)
    _an_vcpkg_shared(an::swscale swscale swscale-10)
    # The FITS and XISF libraries, each from the install tree its own build step makes.
    _an_windows_shared(an::openfits ROOT "${AN_OPENFITS_ROOT}" DEBUG_ROOT "${AN_OPENFITS_ROOT}"
                       LIB openfits DLL openfits-1.0 DEBUG_LIB openfitsd DEBUG_DLL openfits-1.0d
                       INCLUDE "${AN_OPENFITS_ROOT}/include")
    _an_windows_shared(an::openxisf ROOT "${AN_OPENXISF_ROOT}" DEBUG_ROOT "${AN_OPENXISF_ROOT}"
                       LIB openxisf DLL openxisf-1.1 DEBUG_LIB openxisfd DEBUG_DLL openxisf-1.1d
                       INCLUDE "${AN_OPENXISF_ROOT}/include")
    # The camera RAW decoder: the private stack's LibRaw from its own static triplet, whose two DLLs the deployment's
    # checked walk of that closure copies; or, in a build that leaves the stack out, vcpkg's.
    set(_an_raw_root "${CMAKE_SOURCE_DIR}/vcpkg/installed/x64-windows-raw")
    _an_windows_shared(an::libraw_private ROOT "${_an_raw_root}" LIB afternight_libraw_r DLL afternight_libraw_r
                       DEBUG_LIB afternight_libraw_rd DEBUG_DLL afternight_libraw_rd INCLUDE "${_an_raw_root}/include")
    unset(_an_raw_root)
    _an_vcpkg_shared(an::libraw raw_r raw_r DEBUG raw_rd raw_rd)
    # What the product's libraries compress and sign with: Zstandard, libsodium and zlib.
    _an_vcpkg_shared(an::zstd zstd zstd)
    _an_vcpkg_shared(an::sodium libsodium libsodium)
    _an_vcpkg_shared(an::zlib z z DEBUG zd zd)
    # The test framework, shared, and the reference libraries the library-parity suite compares the engine with.
    _an_vcpkg_shared(an::gtest gtest gtest)
    _an_vcpkg_shared(an::opencv_core opencv_core4 opencv_core4 DEBUG opencv_core4d opencv_core4d)
    _an_vcpkg_shared(an::opencv_imgproc opencv_imgproc4 opencv_imgproc4 DEBUG opencv_imgproc4d opencv_imgproc4d)
    target_include_directories(an::opencv_core SYSTEM INTERFACE "${AN_VCPKG_ROOT}/include/opencv4")
    # The bundled Python. Its release import library and DLL in both configurations: the interpreter's units undefine
    # _DEBUG around Python.h, so a debug build links the release runtime rather than a debug CPython nobody ships.
    _an_windows_shared(an::python ROOT "${AN_PYTHON_ROOT}" DEBUG_ROOT "${AN_PYTHON_ROOT}" LIB python314 DLL python314
                       LIB_DIRECTORY libs DLL_DIRECTORY . INCLUDE "${AN_PYTHON_ROOT}/include")
    # The OpenCL loader's import library, for the opt-in proof backend, which loads the loader on demand; the loader is
    # the GPU driver's and is never deployed.
    if(AFTERNIGHT_OPENCL)
        set(_an_opencl_root "${CMAKE_SOURCE_DIR}/vcpkg/installed/x64-windows-opencl")
        if(NOT EXISTS "${_an_opencl_root}/include/CL/cl.h")
            message(FATAL_ERROR "AFTERNIGHT_OPENCL needs the OpenCL headers in ${_an_opencl_root}; run "
                                "build/scripts/msvc/install_opencl_backend_deps.bat first")
        endif()
        add_library(an::opencl UNKNOWN IMPORTED GLOBAL)
        set_target_properties(an::opencl PROPERTIES IMPORTED_LOCATION "${_an_opencl_root}/lib/OpenCL.lib")
        target_include_directories(an::opencl SYSTEM INTERFACE "${_an_opencl_root}/include")
        unset(_an_opencl_root)
    endif()
else()
    if(_an_debug)
        set(_an_vcpkg_lib "${AN_VCPKG_ROOT}/debug/lib")
    else()
        set(_an_vcpkg_lib "${AN_VCPKG_ROOT}/lib")
    endif()
    # oneTBB, FFTW, GSL, libtiff and libpng are the distribution's shared libraries, so a process holds one copy of each.
    _an_named_library(an::tbb NAMES tbb)
    _an_named_library(an::fftw3f NAMES fftw3f)
    _an_named_library(an::gsl NAMES gsl)
    _an_named_library(an::gslcblas NAMES gslcblas)
    _an_named_library(an::tiff NAMES tiff)
    _an_named_library(an::png NAMES png)
    _an_named_library(an::jpeg NAMES)
    # Exiv2 and FFmpeg are vcpkg's position-independent static archives, each followed by the static closure it needs,
    # in the order the linker resolves it. FFmpeg's closure is stated once, on an::avformat; the other three name their
    # own archive alone.
    _an_named_library(an::exiv2 NAMES exiv2 INIReader inih expat brotlidec brotlicommon m z
                      DIRECTORY "${_an_vcpkg_lib}" INCLUDE "${AN_VCPKG_ROOT}/include")
    _an_named_library(an::avformat NAMES avformat avcodec vpx x264 pthread x265 stdc++ rt dl swresample swscale avutil m
                      DIRECTORY "${_an_vcpkg_lib}" INCLUDE "${AN_VCPKG_ROOT}/include")
    set_property(TARGET an::avformat APPEND PROPERTY INTERFACE_LINK_OPTIONS -pthread)
    _an_named_library(an::avcodec NAMES)
    _an_named_library(an::avutil NAMES)
    _an_named_library(an::swscale NAMES)
    # OpenFITS and OpenXISF are linked by path, so no other copy a -l could find is taken instead; the engine copies
    # them beside itself, where its run path finds them.
    foreach(_an_codec openfits openxisf)
        string(TOUPPER "${_an_codec}" _an_upper)
        if(_an_debug)
            set(_an_name "lib${_an_codec}d.so")
        else()
            set(_an_name "lib${_an_codec}.so")
        endif()
        add_library(an::${_an_codec} SHARED IMPORTED GLOBAL)
        set_target_properties(an::${_an_codec} PROPERTIES IMPORTED_LOCATION "${AN_${_an_upper}_ROOT}/lib/${_an_name}")
        target_include_directories(an::${_an_codec} SYSTEM INTERFACE "${AN_${_an_upper}_ROOT}/include")
    endforeach()
    unset(_an_codec)
    unset(_an_upper)
    unset(_an_name)
    # The files their sonames name, which the engine copies beside itself.
    if(_an_debug)
        set(AN_OPENFITS_SHARED_OBJECT "${AN_OPENFITS_ROOT}/lib/libopenfitsd.so.1.0")
        set(AN_OPENXISF_SHARED_OBJECT "${AN_OPENXISF_ROOT}/lib/libopenxisfd.so.1.1")
    else()
        set(AN_OPENFITS_SHARED_OBJECT "${AN_OPENFITS_ROOT}/lib/libopenfits.so.1.0")
        set(AN_OPENXISF_SHARED_OBJECT "${AN_OPENXISF_ROOT}/lib/libopenxisf.so.1.1")
    endif()
    # The private RAW stack's static archives, from its own triplet, then the decoder dependencies they need; or vcpkg's
    # LibRaw with its own, whose headers are in vcpkg's tree.
    set(_an_raw_root "${CMAKE_SOURCE_DIR}/vcpkg/installed/x64-linux-raw")
    if(_an_debug)
        set(_an_raw "${_an_raw_root}/debug/lib/libafternight_libraw_rd.a" "${_an_raw_root}/debug/lib/libafternight_rawspeedd.a"
                    "${_an_raw_root}/debug/lib/libpugixml.a" "${_an_raw_root}/debug/lib/liblcms2.a"
                    "${_an_raw_root}/debug/lib/libjpeg.a" "${_an_raw_root}/debug/lib/libz.a" m)
        set(_an_jasper jasperd)
    else()
        set(_an_raw "${_an_raw_root}/lib/libafternight_libraw_r.a" "${_an_raw_root}/lib/libafternight_rawspeed.a"
                    "${_an_raw_root}/lib/libpugixml.a" "${_an_raw_root}/lib/liblcms2.a" "${_an_raw_root}/lib/libjpeg.a"
                    "${_an_raw_root}/lib/libz.a" m)
        set(_an_jasper jasper)
    endif()
    _an_named_library(an::libraw_private NAMES ${_an_raw} INCLUDE "${_an_raw_root}/include")
    _an_named_library(an::libraw NAMES raw_r ${_an_jasper} lcms2 z jpeg m DIRECTORY "${_an_vcpkg_lib}"
                      INCLUDE "${AN_VCPKG_ROOT}/include")
    unset(_an_raw_root)
    unset(_an_raw)
    unset(_an_jasper)
    # What the product's libraries compress and sign with: vcpkg's static Zstandard and libsodium, and the zlib above.
    _an_vcpkg_library(an::zstd zstd)
    _an_vcpkg_library(an::sodium sodium)
    _an_named_library(an::gtest NAMES gtest)
    _an_named_library(an::opencv_core NAMES opencv_core INCLUDE /usr/include/opencv4)
    _an_named_library(an::opencv_imgproc NAMES opencv_imgproc)
    _an_named_library(an::python NAMES python3.14 DIRECTORY "${AN_PYTHON_ROOT}/lib"
                      INCLUDE "${AN_PYTHON_ROOT}/include/python3.14")
    unset(_an_vcpkg_lib)
endif()
unset(_an_debug)
