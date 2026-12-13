/* Boost test/transc_opp.cpp
 * test the bounds computed by rounded_transc_opp
 *
 * Copyright 2026 vera-rubin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or
 * copy at http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/numeric/interval/rounded_transc.hpp>
#include <boost/core/lightweight_test.hpp>

// A number type with its own elementary functions and rounding control, so
// that the test does not depend on how the platform's libm rounds. Each
// function is exactly the identity, rounded by a quarter in the direction of
// the current mode. In rounding to nearest it is odd, like sin, tan, asin,
// atan, sinh, tanh, asinh and atanh.
namespace mock {

int mode = 1; // -1 downward, 0 to nearest, +1 upward

struct num { double v; };
inline num operator-(num x) { num r = { -x.v }; return r; }

#define MOCK_FUNC(f) \
  inline num f(num x) { num r = { x.v + mode * 0.25 }; return r; }
MOCK_FUNC(exp) MOCK_FUNC(log) MOCK_FUNC(cos) MOCK_FUNC(acos) MOCK_FUNC(cosh)
MOCK_FUNC(sin) MOCK_FUNC(tan) MOCK_FUNC(asin) MOCK_FUNC(atan) MOCK_FUNC(sinh)
MOCK_FUNC(tanh) MOCK_FUNC(asinh) MOCK_FUNC(acosh) MOCK_FUNC(atanh)
#undef MOCK_FUNC

struct rounding {
  void downward() { mode = -1; }
  void upward() { mode = 1; }
  void to_nearest() { mode = 0; }
  num force_rounding(num x) { return x; }
};

} // namespace mock

typedef boost::numeric::interval_lib::rounded_transc_opp<mock::num, mock::rounding> R;

// The opp policy runs in upward mode and must leave it so. The exact value
// of every mock function at x is x, so f_down(x) <= x <= f_up(x).
#define CHECK(f) \
  for (int i = 0; i < 3; ++i) { \
    mock::num x = { xs[i] }; \
    mock::mode = 1; \
    BOOST_TEST_LE(r.f##_down(x).v, x.v); \
    BOOST_TEST_EQ(mock::mode, 1); \
    BOOST_TEST_GE(r.f##_up(x).v, x.v); \
    BOOST_TEST_EQ(mock::mode, 1); \
  }

int main() {
  R r;
  const double xs[3] = { 0.5, 2, -3 };
  CHECK(exp) CHECK(log) CHECK(cos) CHECK(acos) CHECK(cosh)
  CHECK(sin) CHECK(tan) CHECK(asin) CHECK(atan) CHECK(sinh)
  CHECK(tanh) CHECK(asinh) CHECK(acosh) CHECK(atanh)
  return boost::report_errors();
}
