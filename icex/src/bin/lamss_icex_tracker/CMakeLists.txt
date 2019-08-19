protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${CMAKE_CURRENT_BINARY_DIR}
  config.proto)

add_executable(lamss_icex_tracker
  icex_tracker.cpp
  udp_thread.cpp
  ${PROTO_SRCS} ${PROTO_HDRS})

target_link_libraries(lamss_icex_tracker
  goby
  goby_zeromq
  ${LAMSS_PROTOBUF_LIBRARY})
