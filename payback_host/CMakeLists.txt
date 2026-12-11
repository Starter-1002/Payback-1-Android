cmake_minimum_required(VERSION 3.10)
project(payback_host C)
set(CMAKE_C_STANDARD 99)
add_library(payback_engine STATIC engine.c armcore.c hle.c
  lifted/hdr_to16bit.c lifted/hdr_strongblur.c lifted/tmap_full_noclip.c)
target_compile_options(payback_engine PRIVATE -O2 -Wall -Wno-unused-label)
target_link_libraries(payback_engine m)
add_executable(payback_host main.c)
target_link_libraries(payback_host payback_engine)
