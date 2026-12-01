file(GLOB SRC *.cpp *.c)

configure_file(${CMAKE_CURRENT_SOURCE_DIR}/durip_config.proto.in ${project_INC_DIR}/lamss-internal/lib_durip/durip_config.proto @ONLY)

protobuf_include_dirs(${project_INC_DIR}/lamss-internal/lib_durip)
protobuf_generate_cpp(PROTO_SRCS PROTO_HDRS "${project_INC_DIR}/lamss-internal/lib_durip" ${project_INC_DIR}/lamss-internal/lib_durip/durip_config.proto)
include_directories("${project_INC_DIR}/lamss-internal/lib_durip")

add_library(durip ${BUILD_STATIC_OR_SHARED_LIBRARIES} ${SRC} ${PROTO_SRCS} ${PROTO_HDRS})

target_link_libraries(durip rtd-dm7820 pthread ${Boost_LIBRARIES} ${PROTOBUF_LIBRARY} )

set_target_properties(durip PROPERTIES VERSION "${PROJECT_VERSION}" SOVERSION "${PROJECT_SOVERSION}")
