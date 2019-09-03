protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${CMAKE_CURRENT_BINARY_DIR}
  config.proto)

add_executable(lamss_icex_tracker
  icex_tracker.cpp
  ${PROTO_SRCS} ${PROTO_HDRS})

target_link_libraries(lamss_icex_tracker
  goby
  goby_zeromq
  ${LAMSS_PROTOBUF_LIBRARY})

configure_file(sim_position_socat.in ${project_BIN_DIR}/icex_sim_position_socat @ONLY)
