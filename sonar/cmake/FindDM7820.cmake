# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

# Finds RTD's DM7820 userspace library (librtd-dm7820 and dm7820_library.h, from RTD's Linux
# software for the DM7820) and defines DM7820::DM7820. Set DM7820_ROOT to its install prefix.

find_path(DM7820_INCLUDE_DIR dm7820_library.h PATH_SUFFIXES rtd-dm7820 dm7820)
find_library(DM7820_LIBRARY rtd-dm7820)

include(FindPackageHandleStandardArgs)
find_package_handle_standard_args(DM7820 REQUIRED_VARS DM7820_LIBRARY DM7820_INCLUDE_DIR)

if(DM7820_FOUND AND NOT TARGET DM7820::DM7820)
  add_library(DM7820::DM7820 UNKNOWN IMPORTED)
  set_target_properties(DM7820::DM7820 PROPERTIES
    IMPORTED_LOCATION "${DM7820_LIBRARY}"
    INTERFACE_INCLUDE_DIRECTORIES "${DM7820_INCLUDE_DIR}")
endif()
mark_as_advanced(DM7820_INCLUDE_DIR DM7820_LIBRARY)
