# Copyright 2026 Sayan Samanta
# Distributed under the Boost Software License, Version 1.0.
# See accompanying file LICENSE_1_0.txt or copy at http://www.boost.org/LICENSE_1_0.txt

# IEEE 1788.1 conformance report. The ITF1788 suite (LGPL and Apache-2.0) is downloaded to
# the build directory. A wrong result does not fail the test, an unreadable suite does.

include(FetchContent)
FetchContent_Declare(itf1788
  GIT_REPOSITORY https://github.com/oheim/ITF1788.git
  GIT_TAG b6ee1e24d209c289f99a68ddc357839935799eae)
FetchContent_MakeAvailable(itf1788)

set(BOOST_NUMERIC_INTERVAL_IEEE1788_REPORT_DIR ${CMAKE_CURRENT_BINARY_DIR}
  CACHE PATH "Where the conformance report is written")

boost_test(TYPE run NAME ieee1788 SOURCES itf1788.cpp
  LINK_LIBRARIES Boost::filesystem Boost::included_unit_test_framework Boost::mp11 Boost::variant2
  COMPILE_FEATURES cxx_std_11
  ARGUMENTS --logger=JUNIT,warning,${BOOST_NUMERIC_INTERVAL_IEEE1788_REPORT_DIR}/ieee1788.xml
    --result_code=no -- ${itf1788_SOURCE_DIR}/itl ${BOOST_NUMERIC_INTERVAL_IEEE1788_REPORT_DIR}/ieee1788.md)
