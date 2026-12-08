# CMakeLists.txt
#
# Test application for the vscpl2drv-tasmota driver.
#
# Copyright (C) 2000-2026 Ake Hedman and contributors,
# the VSCP project <info@vscp.org>
#
# Licensed under the MIT license. See the LICENSE file in the project root.

add_executable(testapp main.cpp)
target_include_directories(testapp PRIVATE "${VSCP_INCLUDE_DIR}")
target_link_libraries(testapp PRIVATE vscpl2drv-tasmota Threads::Threads)
