# Copyright 2026 Sayan Samanta
# Distributed under the Boost Software License, Version 1.0.
# See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt

# IEEE 1788.1 conformance report. The ITF1788 suite (LGPL and Apache-2.0) is downloaded to
# the build directory. Needs Python with the packages in requirements.txt.

include(FetchContent)
FetchContent_Declare(itf1788
  GIT_REPOSITORY https://github.com/oheim/ITF1788.git
  GIT_TAG b6ee1e24d209c289f99a68ddc357839935799eae)
FetchContent_MakeAvailable(itf1788)
find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)

boost_test(TYPE link NAME itf1788 SOURCES adapter.cpp COMPILE_FEATURES cxx_std_11)

set(BOOST_NUMERIC_INTERVAL_IEEE1788_REPORT_DIR ${CMAKE_CURRENT_BINARY_DIR}
  CACHE PATH "Where the conformance report is written")
add_test(NAME boost_numeric_interval-ieee1788
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/itf1788.py
    $<TARGET_FILE:boost_numeric_interval-itf1788> ${itf1788_SOURCE_DIR}/itl
    ${BOOST_NUMERIC_INTERVAL_IEEE1788_REPORT_DIR})
