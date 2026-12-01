protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS
  ${CMAKE_CURRENT_BINARY_DIR}
  "pFrontSeatData_config.proto"
  )

add_executable(pFrontSeatData
  pFrontSeatData.cpp
  ${PROTO_SRCS} ${PROTO_HDRS}
  )

target_link_libraries(pFrontSeatData
  goby_moos
  ${MOOS_LIBRARIES}
  ${Boost_LIBRARIES}
  ${PROTOBUF_LIBRARY}
  ${CMAKE_DL_LIBS}
  )
