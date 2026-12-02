protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${CMAKE_CURRENT_BINARY_DIR}
  config.proto)
  
find_package(PythonLibs)
if(PYTHONLIBS_FOUND)
  include_directories("${PYTHON_INCLUDE_DIRS}")
else()
  message(FATAL_ERROR "Unable to find PythonLibs.")
endif()

find_package(Boost COMPONENTS python3)

if(NOT Boost_PYTHON3_FOUND)
  find_package(Boost COMPONENTS python38)
endif()


set(Boost_USE_STATIC_LIBS     ON)
set(Boost_USE_MULTITHREADED    ON)
set(Boost_USE_STATIC_RUNTIME     ON)

add_executable(lamss_icex_tracker
  icex_tracker.cpp
  ${PROTO_SRCS} ${PROTO_HDRS})
  
include_directories(${CMAKE_CURRENT_SOURCE_DIR} ${Boost_INCLUDE_DIRS} ${PYTHON_INCLUDE_DIRS})

target_link_libraries(lamss_icex_tracker
  goby
  goby_zeromq
  goby_moos
  ${Boost_LIBRARIES}
  ${PYTHON_LIBRARIES}
  ${LAMSS_PROTOBUF_LIBRARY}
  opencv_core
  netsim_messages
  )

configure_file(sim_position_socat.in ${project_BIN_DIR}/icex_sim_position_socat @ONLY)
configure_file(sim_octoport_setup.in ${project_BIN_DIR}/icex_sim_octoport_setup @ONLY)

FILE(COPY icex_tracker_trilateration.py DESTINATION ${CMAKE_CURRENT_SOURCE_DIR}/../../../../missions-lamss/topside/)
