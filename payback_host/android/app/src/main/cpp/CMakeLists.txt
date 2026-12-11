cmake_minimum_required(VERSION 3.18)
project(payback_engine C)
set(ENG ${CMAKE_SOURCE_DIR}/../../../../..)          # carpeta payback_host
set(CMAKE_C_STANDARD 99)
add_library(payback_engine SHARED
  payback_jni.c
  ${ENG}/engine.c ${ENG}/armcore.c ${ENG}/hle.c
  ${ENG}/lifted/hdr_to16bit.c ${ENG}/lifted/hdr_strongblur.c ${ENG}/lifted/tmap_full_noclip.c)
target_include_directories(payback_engine PRIVATE ${ENG})
target_compile_options(payback_engine PRIVATE -O3 -ffast-math -flto -Wno-unused-label)
target_link_libraries(payback_engine m log)
