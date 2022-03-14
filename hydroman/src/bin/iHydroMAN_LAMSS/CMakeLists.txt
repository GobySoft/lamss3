#--------------------------------------------------------
# The CMakeLists.txt for:                       iHydroMAN_LAMSS
# Author(s):                              Supun Randeni
#--------------------------------------------------------

SET(SRC
  HydroMAN_LAMSS.cpp
  HydroMAN_LAMSS_Info.cpp
  main.cpp
)

ADD_EXECUTABLE(iHydroMAN_LAMSS ${SRC})

TARGET_LINK_LIBRARIES(iHydroMAN_LAMSS
   ${MOOS_LIBRARIES}
   ${LAMSS_NEWMAT_LIBRARY}
   ${GOBY_LIBRARIES}
   ${LAMSS_PROTOBUF_LIBRARY}
   ${IVP_CONTACTS_LIBRARY}
   ${IVP_GEOMETRY_LIBRARY}
   goby_frontseat_bluefin
   hydroman_tcp
   hydroman_protobuf
   mbutil
   m
   pthread
   )

