# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

# BELLHOP and toasc, the programs iBellhop runs, from the Acoustics Toolbox (GPL-3.0-or-later)

set(_misc ReadHeader beampattern MathConstants RefCoef SourceReceiverPositions pchipMod AttenMod
  sspMod WriteHeader errout interpolation MergeVectors munk ReadEnvironmentMod SortMod splinec
  subtabulate twersky calculateweights xerror norms cross_products monotonicMod PolyMod PekerisRoot)
list(TRANSFORM _misc PREPEND misc/)
list(TRANSFORM _misc APPEND .f90)
add_library(lamss_at_misc STATIC ${_misc})
set_target_properties(lamss_at_misc PROPERTIES
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/misc_mod)
target_include_directories(lamss_at_misc INTERFACE ${CMAKE_CURRENT_BINARY_DIR}/misc_mod)

set(_bellhop angleMod ArrMod bdryMod bellhopMod sspMod Cone ReflectMod WriteRay influence
  ReadEnvironmentBell bellhop)
list(TRANSFORM _bellhop PREPEND Bellhop/)
list(TRANSFORM _bellhop APPEND .f90)
add_executable(lamss_bellhop ${_bellhop})
# BELLHOP's own sspMod takes the place of misc's, so its modules are searched first
set_target_properties(lamss_bellhop PROPERTIES OUTPUT_NAME bellhop.exe
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/bellhop_mod)
target_include_directories(lamss_bellhop BEFORE PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/bellhop_mod)
target_link_libraries(lamss_bellhop lamss_at_misc)

add_executable(lamss_toasc misc/toasc_2019.f90)
set_target_properties(lamss_toasc PROPERTIES OUTPUT_NAME toasc.exe
  Fortran_MODULE_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/toasc_mod)

foreach(_target lamss_at_misc lamss_bellhop lamss_toasc)
  # third-party code: its own warnings are not ours to fix
  target_compile_options(${_target} PRIVATE -w -O3 -ffast-math -std=gnu)
endforeach()
install(TARGETS lamss_bellhop lamss_toasc RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
