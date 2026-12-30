cmake_minimum_required(VERSION 3.16)
# Gemeinsamer Kern (Zustand, Dekoder, ESP-NOW) liegt neben dem CAN-Gateway in common/
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../common/components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(tesla_display)
