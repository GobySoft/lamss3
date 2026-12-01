cmake_minimum_required(VERSION 3.15...4.2)
project(python-moos CXX)

find_package(MOOS 10 REQUIRED)
set(PYBIND11_FINDPYTHON ON)
find_package(pybind11 CONFIG REQUIRED)

pybind11_add_module(pymoos src/pyMOOS.cpp)
target_include_directories(pymoos PRIVATE ${MOOS_INCLUDE_DIRS})
target_link_libraries(pymoos PRIVATE ${MOOS_LIBRARIES})
