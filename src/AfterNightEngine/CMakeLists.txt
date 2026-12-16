# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightEngine: the image engine every product target links.
#
# Two include roots, and the difference between them is the difference between the published surface and the
# implementation: a header reached through `include` is written <AfterNightEngine/Area/Name.h> and is part of the
# contract; one reached through `src` is written "layer/Name.h" and is not. Only the engine gets the private root, so a
# test or an adapter cannot reach past the published surface without the build graph saying so.
#
# No precompiled header, deliberately: one would put every header it holds into every unit, and the include graph
# check_include_layers.py reads from the include lines would not be the one the compiler sees.
#
# Its external libraries: oneTBB; FFTW's single-precision transforms through src/interop/fftw and GSL's Student-t
# distribution through src/interop/gsl; OpenFITS and OpenXISF behind the FITS and XISF codecs; LibRaw behind the RAW
# codec - the private RAW stack's own unless AFTERNIGHT_RAWSPEED leaves it out; libtiff, libpng and libjpeg behind the
# raster codecs; Exiv2 behind the metadata adapter; and FFmpeg behind the video source and sink. Each external header
# stays in its declared adapter or backend layer, which check_include_layers.py reads out of the include lines, where an
# include directory cannot restrict it.

set(_an_raw an::libraw)
set(_an_raw_define "")
if(AFTERNIGHT_RAWSPEED)
    set(_an_raw an::libraw_private)
    set(_an_raw_define AFTERNIGHT_HAS_RAWSPEED)
endif()

# FFTW_DLL is that library's own switch for "this consumer links the DLL rather than containing it". Without it its
# header declares everything it exports as if it were in this binary; the functions survive that, because a linker
# resolves a call through the import library's thunk, but the exported data does not, and FFTW publishes its version as
# exported data alone. So the engine's dependency report names the FFTW it loaded only in a build that states it. Its
# header ignores the switch everywhere but Windows.
set(_an_fftw_define "")
if(WIN32)
    set(_an_fftw_define FFTW_DLL)
endif()

# On Linux the codecs are static archives, and two of them hold zlib: vcpkg's, at the end of Exiv2's closure, and the
# private RAW stack's own. A linker takes each member from the first archive that defines a symbol still wanted, so the
# RAW stack's archives come after Exiv2's and FFmpeg's, and the engine carries vcpkg's zlib - the members Exiv2 pulls
# are the ones the RAW stack then finds defined - rather than some functions of each build. On Windows every codec is
# a DLL's import library, which a position decides nothing for.
set(_an_codecs an::tiff an::png an::jpeg an::exiv2 an::avformat an::avcodec an::avutil an::swscale)
if(WIN32)
    list(PREPEND _an_codecs ${_an_raw})
else()
    list(APPEND _an_codecs ${_an_raw})
endif()

an_library(AfterNightEngine
    GLOB            include src
    PUBLIC_INCLUDE  include
    PRIVATE_INCLUDE src
    DEFINES         AFTERNIGHTENGINE_EXPORTS ${_an_fftw_define} ${_an_raw_define}
    LINK            an::tbb an::fftw3f an::gsl an::gslcblas an::openfits an::openxisf ${_an_codecs}
    INSTALL_RPATH   "$ORIGIN")
unset(_an_codecs)
unset(_an_raw)
unset(_an_raw_define)
unset(_an_fftw_define)

# The codecs' own roots are searched before vcpkg's, so a header either names is the one its install tree holds.
target_include_directories(AfterNightEngine SYSTEM PRIVATE "${AN_OPENFITS_ROOT}/include" "${AN_OPENXISF_ROOT}/include")

# The instruction-set floor, AVX2, and no contraction the source does not write: a vector kernel and the scalar
# reference it is judged against must round in the same places, and /arch:AVX2 makes the fused instruction available in
# every unit. Contraction is written into a kernel with MulAdd and into its reference with std::fma, and nowhere else.
an_vector_floor(AfterNightEngine)
an_no_contraction(AfterNightEngine)
an_link_time_optimization(AfterNightEngine)

# The units the vector library compiles once per packaged instruction set, each completed to the floor's baseline.
an_isa_completion(AfterNightEngine FILES
    src/backends/cpu/SimdKernelTables.cpp
    src/backends/cpu/CalibrationCpu.cpp
    src/backends/cpu/ColorAdjustmentCpu.cpp
    src/backends/cpu/DemosaicAmazeCpu.cpp
    src/backends/cpu/DemosaicBilinearCpu.cpp
    src/backends/cpu/DemosaicFastCpu.cpp
    src/backends/cpu/DemosaicLuminanceAhdCpu.cpp
    src/backends/cpu/DemosaicMarkesteijnOneCpu.cpp
    src/backends/cpu/DemosaicMarkesteijnThreeCpu.cpp
    src/backends/cpu/DemosaicRcdCpu.cpp
    src/backends/cpu/DemosaicXTransFastCpu.cpp
    src/backends/cpu/LocalNormalizationCpu.cpp
    src/backends/cpu/NormalizationCpu.cpp
    src/backends/cpu/PresentationCpu.cpp
    src/backends/cpu/PsfFitCpu.cpp
    src/backends/cpu/StackAccumulatorCpu.cpp
    src/backends/cpu/StackMethodCpu.cpp
    src/backends/cpu/StackRejectionCpu.cpp
    src/backends/cpu/StackSourceCpu.cpp
    src/backends/cpu/StretchCpu.cpp
    src/backends/cpu/WarpCpu.cpp)

# UTF-8 sources and a truthful __cplusplus under the Microsoft compiler, which needs telling; clang-cl does both.
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightEngine PRIVATE /utf-8 /Zc:__cplusplus)
endif()

if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    # The export macro is visibility("default") here, which says nothing unless the default is hidden: with it, only
    # what AFTERNIGHTENGINE_API marks reaches the dynamic symbol table, as only a decorated declaration reaches the
    # export table on Windows, and check_public_api.py --binaries reads the same answer on both.
    target_compile_options(AfterNightEngine PRIVATE -fvisibility=hidden)
    # The static libraries it carries - Exiv2's closure, FFmpeg's, the RAW stack's - stay out of its dynamic symbol
    # table, and its own references bind to its own definitions.
    target_link_options(AfterNightEngine PRIVATE "LINKER:-Bsymbolic" "LINKER:--exclude-libs,ALL")
    # OpenFITS and OpenXISF are copied beside the engine: GNU ld finds the libraries a linked shared library needs
    # through that library's run path, which is $ORIGIN, so every target that links the engine finds them there, and so
    # does a suite that runs.
    add_custom_command(TARGET AfterNightEngine POST_BUILD
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${AN_OPENFITS_SHARED_OBJECT}" "${AN_OPENXISF_SHARED_OBJECT}"
                "$<TARGET_FILE_DIR:AfterNightEngine>"
        VERBATIM)
endif()

# On Linux the libraries the engine needs go into lib/, and FFTW by every name the distribution gives its library.
an_runtime_files(AfterNightEngine CLOSURE)
if(CMAKE_SYSTEM_NAME STREQUAL "Linux")
    find_library(AN_FFTW3F_LIBRARY fftw3f REQUIRED)
    get_filename_component(_an_fftw_directory "${AN_FFTW3F_LIBRARY}" DIRECTORY)
    file(GLOB _an_fftw "${_an_fftw_directory}/libfftw3f.so*")
    an_runtime_files(AfterNightEngine FILES ${_an_fftw} DESTINATION lib)
    unset(_an_fftw_directory)
    unset(_an_fftw)
endif()

an_engine_loop(AfterNightEngine)
