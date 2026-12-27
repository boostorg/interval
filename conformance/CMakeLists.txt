# Copyright 2026 Sayan Samanta
# Distributed under the Boost Software License, Version 1.0.
# See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt

# IEEE 1788.1 conformance report from the ITF1788 suite, which is downloaded when the test runs.
# Needs Python with the packages in requirements.txt.

find_package(Python3 3.10 REQUIRED COMPONENTS Interpreter)
execute_process(COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/itf1788.py --help
  RESULT_VARIABLE missing_packages OUTPUT_QUIET ERROR_VARIABLE python_error)
if(missing_packages)
  message(FATAL_ERROR "${python_error}The conformance report needs: ${Python3_EXECUTABLE} -m pip install -r ${CMAKE_CURRENT_SOURCE_DIR}/requirements.txt")
endif()

boost_test(TYPE link NAME itf1788 SOURCES adapter.cpp)

set(BOOST_NUMERIC_INTERVAL_IEEE1788_REPORT_DIR ${CMAKE_CURRENT_BINARY_DIR}/report
  CACHE PATH "Where the conformance report is written")
add_test(NAME boost_numeric_interval-ieee1788
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/itf1788.py
    --adapter $<TARGET_FILE:boost_numeric_interval-itf1788>
    --out ${BOOST_NUMERIC_INTERVAL_IEEE1788_REPORT_DIR}
    --build "CMake $<CONFIG>, ${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}, ${BOOST_TEST_COMPILE_OPTIONS}")
