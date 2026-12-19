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
// log, cos, acos, cosh and acosh is x * x + x: neither odd nor even, so a
// bound computed as -f(-x), or as f(-x) in downward mode, is far from the
// exact value. The mock also records the operand of its last call.
namespace mock {

int mode = 1; // -1 downward, 0 to nearest, +1 upward
double last = 0; // operand of the last call to a function

struct num { double v; };
inline num operator-(num x) { num r = { -x.v }; return r; }

#define MOCK_ODD(f) \
  inline num f(num x) { last = x.v; num r = { x.v + mode * 0.25 }; return r; }
#define MOCK_NONODD(f) \
  inline num f(num x) { \
    last = x.v; num r = { x.v * x.v + x.v + mode * 0.25 }; return r; }
MOCK_NONODD(exp) MOCK_NONODD(log) MOCK_NONODD(cos) MOCK_NONODD(acos)
MOCK_NONODD(cosh) MOCK_NONODD(acosh)
MOCK_ODD(sin) MOCK_ODD(tan) MOCK_ODD(asin) MOCK_ODD(atan) MOCK_ODD(sinh)
MOCK_ODD(tanh) MOCK_ODD(asinh) MOCK_ODD(atanh)
#undef MOCK_ODD
#undef MOCK_NONODD

struct rounding {
  void downward() { mode = -1; }
  void upward() { mode = 1; }
  void to_nearest() { mode = 0; }
  num force_rounding(num x) { return x; }
};

} // namespace mock

typedef boost::numeric::interval_lib::rounded_transc_opp<mock::num, mock::rounding> R;

// The opp policy runs in upward mode and must leave it so. With e the exact
// value of the mock function at x, f_down(x) must be exactly e - 0.25 and
// f_up(x) exactly e + 0.25. With arg set, both wrappers must also pass x
// itself, not -x, to the function.
#define CHECK(f, e, xs, arg) \
  for (int i = 0; i < 3; ++i) { \
    mock::num x = { xs[i] }; \
    mock::mode = 1; \
    mock::num d = r.f##_down(x); \
    BOOST_TEST_EQ(d.v, (e) - 0.25); \
    BOOST_TEST_EQ(mock::mode, 1); \
    BOOST_TEST(!(arg) || mock::last == x.v); \
    mock::num u = r.f##_up(x); \
    BOOST_TEST_EQ(u.v, (e) + 0.25); \
    BOOST_TEST_EQ(mock::mode, 1); \
    BOOST_TEST(!(arg) || mock::last == x.v); \
  }

int main() {
  R r;
  const double xs[3] = { 0.5, 2, -3 };
  const double xa[3] = { 1, 2, 5 }; // acosh is defined for x >= 1
  CHECK(exp, x.v * x.v + x.v, xs, 1) CHECK(log, x.v * x.v + x.v, xs, 1)
  CHECK(cos, x.v * x.v + x.v, xs, 1) CHECK(acos, x.v * x.v + x.v, xs, 1)
  CHECK(cosh, x.v * x.v + x.v, xs, 1) CHECK(acosh, x.v * x.v + x.v, xa, 1)
  CHECK(sin, x.v, xs, 0) CHECK(tan, x.v, xs, 0) CHECK(asin, x.v, xs, 0)
  CHECK(atan, x.v, xs, 0) CHECK(sinh, x.v, xs, 0) CHECK(tanh, x.v, xs, 0)
  CHECK(asinh, x.v, xs, 0) CHECK(atanh, x.v, xs, 0)
  return boost::report_errors();
}
