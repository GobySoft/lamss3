#--------------------------------------------------------
# The CMakeLists.txt for:                 iDurip
# Author(s):                                 t. schneider
#--------------------------------------------------------


file(GLOB PROTOS_CONFIGURED ${CMAKE_CURRENT_BINARY_DIR}/*.proto)  

include_directories(${project_INC_DIR}/lamss-internal/lib_durip)  
protobuf_include_dirs(${project_INC_DIR}/lamss-internal/lib_durip)  
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${CMAKE_CURRENT_BINARY_DIR} ${PROTOS_CONFIGURED})

FILE(GLOB SRC *.cpp)

ADD_EXECUTABLE(iDurip ${SRC} ${PROTO_HDRS} ${PROTO_SRCS})
      
TARGET_LINK_LIBRARIES(iDurip
  durip
  ${Boost_LIBRARIES}
  ${MOOS_LIBRARIES}
  ${GOBY_LIBRARIES}
  ${PROTOBUF_LIBRARIES}
  ${LAMSS_PROTOBUF_LIBRARY}
  )
