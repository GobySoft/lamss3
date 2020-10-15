protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${CMAKE_CURRENT_BINARY_DIR}
  config.proto)

add_executable(lamss_icex_optimizer
  icex_optimizer.cpp
  ${PROTO_SRCS} ${PROTO_HDRS})
  
target_link_libraries(lamss_icex_optimizer
  goby
  goby_moos
  ${LAMSS_PROTOBUF_LIBRARY}
  netsim_messages
  )
