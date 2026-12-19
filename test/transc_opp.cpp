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
// function is its exact value, rounded by a quarter in the direction of the
// current mode. The exact value of sin, tan, asin, atan, sinh, tanh, asinh and
// atanh is x: they are odd in rounding to nearest. The exact value of exp,
// log, cos, acos, cosh and acosh is x * x: not odd, so a bound computed as
// -f(-x) for them is far from the exact value.
namespace mock {

int mode = 1; // -1 downward, 0 to nearest, +1 upward

struct num { double v; };
inline num operator-(num x) { num r = { -x.v }; return r; }

#define MOCK_ODD(f) \
  inline num f(num x) { num r = { x.v + mode * 0.25 }; return r; }
#define MOCK_EVEN(f) \
  inline num f(num x) { num r = { x.v * x.v + mode * 0.25 }; return r; }
MOCK_EVEN(exp) MOCK_EVEN(log) MOCK_EVEN(cos) MOCK_EVEN(acos) MOCK_EVEN(cosh)
MOCK_ODD(sin) MOCK_ODD(tan) MOCK_ODD(asin) MOCK_ODD(atan) MOCK_ODD(sinh)
MOCK_ODD(tanh) MOCK_ODD(asinh) MOCK_EVEN(acosh) MOCK_ODD(atanh)
#undef MOCK_ODD
#undef MOCK_EVEN

struct rounding {
  void downward() { mode = -1; }
  void upward() { mode = 1; }
  void to_nearest() { mode = 0; }
  num force_rounding(num x) { return x; }
};

} // namespace mock

typedef boost::numeric::interval_lib::rounded_transc_opp<mock::num, mock::rounding> R;

// The opp policy runs in upward mode and must leave it so. With e the exact
// value of the mock function at x, f_down(x) must be within one rounding step
// of e, below it, and f_up(x) within one step above it.
#define CHECK(f, e) \
  for (int i = 0; i < 3; ++i) { \
    mock::num x = { xs[i] }; \
    mock::mode = 1; \
    BOOST_TEST_LE(r.f##_down(x).v, e); \
    BOOST_TEST_GE(r.f##_down(x).v, e - 0.25); \
    BOOST_TEST_EQ(mock::mode, 1); \
    BOOST_TEST_GE(r.f##_up(x).v, e); \
    BOOST_TEST_LE(r.f##_up(x).v, e + 0.25); \
    BOOST_TEST_EQ(mock::mode, 1); \
  }

int main() {
  R r;
  const double xs[3] = { 0.5, 2, -3 };
  CHECK(exp, x.v * x.v) CHECK(log, x.v * x.v) CHECK(cos, x.v * x.v)
  CHECK(acos, x.v * x.v) CHECK(cosh, x.v * x.v)
  CHECK(sin, x.v) CHECK(tan, x.v) CHECK(asin, x.v) CHECK(atan, x.v)
  CHECK(sinh, x.v) CHECK(tanh, x.v) CHECK(asinh, x.v)
  CHECK(acosh, x.v * x.v) CHECK(atanh, x.v)
  return boost::report_errors();
}
