#--------------------------------------------------------
# The CMakeLists.txt for:                       pActuatorMap_HybridUUV
# Author(s):                              Supun Randeni
#--------------------------------------------------------

SET(SRC
  ActuatorMap_Glider.cpp
  ActuatorMap_Glider_Info.cpp
  main.cpp
)

ADD_EXECUTABLE(pActuatorMap_HybridUUV ${SRC})

TARGET_LINK_LIBRARIES(pActuatorMap_HybridUUV
  ${MOOS_LIBRARIES}
  ${GOBY_LIBRARIES}
  ${LAMSS_PROTOBUF_LIBRARY}
   apputil
   mbutil
   m
   pthread)

