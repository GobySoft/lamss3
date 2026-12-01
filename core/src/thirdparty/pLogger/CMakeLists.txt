# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(ZLIB QUIET)
lamss_add_app(pLogger MOOS NO_GOBY
  SOURCES MOOSLogger.cpp pLoggerMain.cpp Zipper.cpp
  LINK_LIBRARIES $<$<BOOL:${ZLIB_FOUND}>:ZLIB::ZLIB>)
if(ZLIB_FOUND)
  target_compile_definitions(pLogger PRIVATE ZLIB_FOUND)
endif()
