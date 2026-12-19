# SPDX-License-Identifier: GPL-3.0-or-later
# SPDX-FileCopyrightText: 2026 Ezequiel Ruiz
#
# AfterNightEngineOpenClBackend: the opt-in OpenCL proof backend, a non-shipping instrument that proves the engine's
# device seam on a real GPU. Made only when AFTERNIGHT_OPENCL asks for it by name, on Windows, so a contributor who never
# installed a GPU SDK builds everything else. check_gpu_backend_optionality.py holds that; check_build_graph.py holds
# who may link it.
#
# Four include roots: its own published and private headers, the engine's published surface for the reason the
# adapters state, and the OpenCL headers, which only its private sources may include (check_include_layers.py). It
# loads the OpenCL loader on demand, so a host without a GPU driver still loads the backend and is told by it that no
# device is there; the loader is the driver's own and is never deployed.

# An instrumented tree leaves it uninstrumented: it is non-shipping, absent from a default tree, and the work it hands a
# device runs inside a vendor driver no sanitizer here instruments. Its suite is instrumented.
an_uninstrumented(AfterNightEngineOpenClBackend)

an_library(AfterNightEngineOpenClBackend OPTION AFTERNIGHT_OPENCL
    GLOB            include src
    PUBLIC_INCLUDE  include
    PRIVATE_INCLUDE src
    DEFINES         AFTERNIGHTENGINEOPENCLBACKEND_EXPORTS
    LINK            an::opencl delayimp)
target_link_options(AfterNightEngineOpenClBackend PRIVATE /DELAYLOAD:OpenCL.dll)
if(AN_TOOLCHAIN STREQUAL "msvc")
    target_compile_options(AfterNightEngineOpenClBackend PRIVATE /utf-8 /Zc:__cplusplus)
endif()

an_engine_loop(AfterNightEngineOpenClBackend)
