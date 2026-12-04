# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

find_package(Protobuf REQUIRED)
lamss_add_test(lamss_icex_liaison_load
  SOURCES load.cpp LINK_LIBRARIES protobuf::libprotobuf ${CMAKE_DL_LIBS})
target_compile_definitions(lamss_icex_liaison_load
  PRIVATE LAMSS_LIAISON_PLUGIN="$<TARGET_FILE:lamss_icex_liaison>")
add_dependencies(lamss_icex_liaison_load lamss_icex_liaison)

find_program(LAMSS_GOBY_LIAISON goby_liaison)
if(LAMSS_GOBY_LIAISON)
  add_test(NAME lamss_icex_liaison_example_config
    COMMAND ${CMAKE_COMMAND} -E env
      GOBY_LIAISON_PLUGINS=$<TARGET_FILE:lamss_icex_liaison>
      ${LAMSS_GOBY_LIAISON} --example_config)
  set_tests_properties(lamss_icex_liaison_example_config PROPERTIES
    PASS_REGULAR_EXPRESSION "\\[lamss\\.icex\\.acomms_config\\]")
endif()
