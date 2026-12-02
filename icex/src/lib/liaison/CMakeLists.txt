protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS "${project_INC_DIR}/lamss-shared/lib_liaison-icex"
  "config.proto")

add_library(lamss_icex_liaison SHARED icex_liaison_load.cpp liaison_icex.cpp ${PROTO_SRCS} ${PROTO_HDRS})
target_link_libraries(lamss_icex_liaison goby_moos ${Wt_LIBRARIES} ${Boost_LIBRARIES} ${LAMSS_PROTOBUF_LIBRARY})

configure_file(goby_liaison_icex.in ${project_BIN_DIR}/goby_liaison_icex @ONLY)
