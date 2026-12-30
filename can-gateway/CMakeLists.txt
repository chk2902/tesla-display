cmake_minimum_required(VERSION 3.16)
# CAN-Gateway: LilyGO T-2CAN(-FD), ESP32-S3. Gemeinsamer Kern in ../common/components.
set(EXTRA_COMPONENT_DIRS "${CMAKE_CURRENT_LIST_DIR}/../common/components")
include($ENV{IDF_PATH}/tools/cmake/project.cmake)
project(tesla_can_gateway)
