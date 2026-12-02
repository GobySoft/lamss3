# Copyright 2026 GobySoft, LLC
# SPDX-License-Identifier: GPL-3.0-or-later

lamss_add_python(lamss_display)

file(RELATIVE_PATH _packages "/${CMAKE_INSTALL_BINDIR}" "/${CMAKE_INSTALL_LIBDIR}/python3/dist-packages")

function(_lamss_display_program _name _from _function _args)
  configure_file(launcher.py.in ${CMAKE_CURRENT_BINARY_DIR}/${_name} @ONLY)
  install(PROGRAMS ${CMAKE_CURRENT_BINARY_DIR}/${_name} DESTINATION ${CMAKE_INSTALL_BINDIR})
endfunction()

# these run in the Display Center's virtual environment, which lamss_display_venv makes
_lamss_display_program(lamssDC_server launch run "'lamss_display.lamssDC_server.lamssDC_server'")
_lamss_display_program(btr_plot launch run "'lamss_display.uPlot.btr_plot'")
_lamss_display_program(tloss_display launch run "'lamss_display.uPlot.tloss_display'")
_lamss_display_program(small_uVis launch run "'lamss_display.uPlot.small_uVis'")
_lamss_display_program(eeof_plot launch run "'lamss_display.uPlot.eeof_plot'")
_lamss_display_program(lamss_display_venv venv main "")
