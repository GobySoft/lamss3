protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS
  ${CMAKE_CURRENT_BINARY_DIR}
  "iLamssFrontSeat_config.proto"
  )

add_executable(iLamssFrontSeat
  iLamssFrontSeat.cpp
  ${PROTO_SRCS} ${PROTO_HDRS}
  )

target_link_libraries(iLamssFrontSeat
  goby_moos
  ${MOOS_LIBRARIES}
  ${Boost_LIBRARIES}
  ${PROTOBUF_LIBRARY}
  ${CMAKE_DL_LIBS}
  )
