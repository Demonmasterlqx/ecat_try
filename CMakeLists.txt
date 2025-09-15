cmake_minimum_required(VERSION 3.22)
project(ecat_try CXX)

find_package(soem REQUIRED)

add_executable(ethercat_master ecat.cpp)

target_include_directories(ethercat_master PRIVATE soem)
target_link_libraries(ethercat_master PRIVATE soem)