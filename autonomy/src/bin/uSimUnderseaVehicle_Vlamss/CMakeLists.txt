#--------------------------------------------------------
# The CMakeLists.txt for:                 uSimUnderseaVehicle_Vlamss
# Author(s):                              Supun Randeni
#--------------------------------------------------------

#find_package(OpenCV REQUIRED)

SET(SRC
  SimUnderseaVehicle.cpp
  SimUnderseaVehicle_Info.cpp
  main.cpp
)

ADD_EXECUTABLE(uSimUnderseaVehicle_Vlamss ${SRC})

TARGET_LINK_LIBRARIES(uSimUnderseaVehicle_Vlamss
   ${MOOS_LIBRARIES}
   ${GOBY_LIBRARIES}
   ${LAMSS_PROTOBUF_LIBRARY}
   ${LAMSS_NEWMAT_LIBRARY}
   #opencv_core
   #opencv_highgui
   apputil
   mbutil
   m
   pthread)

