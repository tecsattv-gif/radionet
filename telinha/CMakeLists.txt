cmake_minimum_required(VERSION 3.16)
set(PROJECT_VER "0.11.1")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
# As peças da tela (LVGL) são centenas de bocados pequenos: vão para a PSRAM, senão falta memória interna ao Wi-Fi.
idf_build_set_property(COMPILE_OPTIONS "-DLV_MEM_CUSTOM_ALLOC(n)=heap_caps_malloc(n,MALLOC_CAP_SPIRAM)" APPEND)
idf_build_set_property(COMPILE_OPTIONS "-DLV_MEM_CUSTOM_REALLOC(p,n)=heap_caps_realloc(p,n,MALLOC_CAP_SPIRAM)" APPEND)
project(radionet-telinha)
