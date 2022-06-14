#set (CMAKE_CXX_FLAGS_RELEASE "-g")

file(GLOB PROTOS *.proto)  
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS ${CMAKE_CURRENT_BINARY_DIR} ${PROTOS})

FILE(GLOB SRC *.cpp)

add_executable(uSimADCP_OceanModel
  ${SRC}
  ${PROTO_SRCS} ${PROTO_HDRS})

target_link_libraries(uSimADCP_OceanModel
  ${GOBY_LIBRARIES}
  ${MOOS_LIBRARIES}
  ${MOOSGeodesy_LIBRARIES}
  ${Boost_LIBRARIES}
  ${PROTOBUF_LIBRARY}
  ${LAMSS_PROTOBUF_LIBRARY}
  ${CMAKE_DL_LIBS}
  netsim_acousticstoolbox
  ${LAMSS_HENRIK_UTIL_LIBRARY}
  netcdf
)

