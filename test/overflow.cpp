/* Boost test/overflow.cpp
 * test if extended precision exponent does not disturb interval computation
 *
 * Copyright 2002-2003 Guillaume Melquiond
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or
 * copy at http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/numeric/interval.hpp>
#include <boost/core/lightweight_test.hpp>
#include <limits>
#include "bugs.hpp"

template<class I>
void test_one(typename I::base_type x, typename I::base_type f) {
  I y = x;
  typename I::base_type g = 1 / f;
  const int nb = 10000;
  for(int i = 0; i < nb; i++) y *= f;
  for(int i = 0; i < nb; i++) y *= g;
  BOOST_TEST(in(x, y));
# ifdef BOOST_BORLANDC
  ::detail::ignore_unused_variable_warning(nb);
# endif
}

template<class I>
void test() {
  test_one<I>(1., 25.);
  test_one<I>(1., 0.04);
  test_one<I>(-1., 25.);
  test_one<I>(-1., 0.04);
}

// A subnormal result can be lost at division or treated as zero on input
// to the next operation. Check the bounds at normal magnitudes so that
// flushing subnormal operands cannot also make the comparisons pass.
template<class T>
void test_subnormal() {
  if (!std::numeric_limits<T>::is_iec559) return;
  typedef boost::numeric::interval<T> I;
  volatile T min_normal = (std::numeric_limits<T>::min)();
  const I part = I(T(min_normal)) / T(4);
  BOOST_TEST(in(T(min_normal), part * T(4)));

  // Supply a subnormal independently of the division above.
  volatile T tiny = std::numeric_limits<T>::denorm_min();
  const I sum = I(T(1)) + T(tiny);
  BOOST_TEST(sum.lower() <= T(1));
  BOOST_TEST(sum.upper() > T(1));
}

int main() {
  test<boost::numeric::interval<float> >();
  test<boost::numeric::interval<double> >();
  test_subnormal<float>();
  test_subnormal<double>();
  //test<boost::numeric::interval<long double> >();
# ifdef BOOST_BORLANDC
  ::detail::ignore_warnings();
# endif
  return boost::report_errors();
}
