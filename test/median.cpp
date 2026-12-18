/* Boost test/median.cpp
 * test median and bisect near the overflow threshold
 *
 * Copyright 2026 vera-rubin
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or
 * copy at http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/numeric/interval.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/limits.hpp>
#include <utility>

using namespace boost::numeric;
using namespace interval_lib;

template<class T, class Rounding>
void test_rounding(T a, T b, T m) {
  Rounding rnd;
  BOOST_TEST_EQ(rnd.median(a, b), m);
}

template<class I>
void test_interval(typename I::base_type a, typename I::base_type b, typename I::base_type m) {
  I x(a, b);
  BOOST_TEST_EQ(median(x), m);
  std::pair<I, I> h = bisect(x);
  BOOST_TEST_EQ(h.first.lower(), a);
  BOOST_TEST_EQ(h.first.upper(), m);
  BOOST_TEST_EQ(h.second.lower(), m);
  BOOST_TEST_EQ(h.second.upper(), b);
}

template<class T>
void test() {
  typedef interval<T> I;
  typedef interval<T, policies<save_state<rounded_arith_opp<T> >, checking_base<T> > > J;
  const T big = std::numeric_limits<T>::max() / 4 * 3; // the sum of two of them overflows
  const T top = std::numeric_limits<T>::max();
  volatile T vb = big, vt = top, two = 2;
  const T m = vb / two + vt / two;  // both halvings are exact
  BOOST_TEST(m > big && m < top);
  test_rounding<T, rounded_arith_exact<T> >(big, top, m);
  test_rounding<T, save_state<rounded_arith_std<T> > >(big, top, m);
  test_rounding<T, save_state<rounded_arith_opp<T> > >(big, top, m);
  test_rounding<T, save_state<rounded_arith_std<T> > >(-top, -big, -m);
  test_interval<I>(big, top, m);
  test_interval<I>(-top, -big, -m);
  test_interval<J>(big, top, m);
  // values where x + y does not overflow keep (x + y) / 2
  test_interval<I>(1, 2, static_cast<T>(1.5));
  test_interval<I>(-top, top, 0);
  const T tiny = std::numeric_limits<T>::denorm_min();
  if (tiny > 0) BOOST_TEST_EQ(median(I(tiny, tiny)), tiny);
}

// the sum of two bounds of a type narrower than int is computed in int
template<class T>
void test_narrow(T a, T b, T m) {
  typedef interval<T> I;
  test_rounding<T, rounded_arith_exact<T> >(a, b, m);
  test_interval<I>(a, b, m);
}

int main() {
  test<float>();
  test<double>();
  test_narrow<short>(20000, 30000, 25000);
  test_narrow<signed char>(93, 127, 110);
  return boost::report_errors();
}
