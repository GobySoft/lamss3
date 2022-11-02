#--------------------------------------------------------
# The CMakeLists.txt for:                       pControlEngine_Vlamss
# Author(s):                              Supun Randeni
#--------------------------------------------------------

SET(SRC
  ControlEngine.cpp
  ControlEngine_Info.cpp
  main.cpp
)

ADD_EXECUTABLE(pControlEngine_Vlamss ${SRC})

TARGET_LINK_LIBRARIES(pControlEngine_Vlamss
   ${MOOS_LIBRARIES}
   ${GOBY_LIBRARIES}
   ${LAMSS_PROTOBUF_LIBRARY}
   apputil
   mbutil
   m
   pthread)
