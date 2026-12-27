/* Boost test/conv_narrow.cpp
 * an interval built from a wider floating type is the tightest enclosure
 *
 * Copyright 2026 Sayan Samanta
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or
 * copy at http://www.boost.org/LICENSE_1_0.txt)
 */

#include <boost/numeric/interval.hpp>
#include <boost/core/lightweight_test.hpp>
#include <boost/limits.hpp>
#include <math.h>

namespace il = boost::numeric::interval_lib;

// Through memory: on x87, newlib returns x + x unrounded when the result overflows.
inline float next_up(float x)
{ volatile float r = nextafterf(x, std::numeric_limits<float>::infinity()); return r; }
inline double next_up(double x)
{ volatile double r = nextafter(x, std::numeric_limits<double>::infinity()); return r; }

template<class T, class Rounding, class U> void check(U v)
{
  Rounding rnd;
  volatile T const dn = rnd.conv_down(v), up = rnd.conv_up(v);
  BOOST_TEST(U(dn) <= v && v <= U(up));
  if (U(dn) == v) BOOST_TEST(up == dn);
  else BOOST_TEST(up == next_up(T(dn)));
}

// A class converting to double, wider than a register (GCC -O0 rejects "+rm").
struct d_wrap { double v, pad[2]; operator double() const { return v; } };

template<class T, class I, class S, class W> void check_from(W w, S x)
{
  I a(w), b;
  b = w;
  T const dn = a.lower(), up = a.upper();
  BOOST_TEST(dn <= x && x <= up);
  if (dn == x) BOOST_TEST(up == dn);
  else BOOST_TEST(up == next_up(dn));
  BOOST_TEST(b.lower() == dn && b.upper() == up);
}

template<class T, class S, class W> void check_froms(W w, S x)
{
  check_from<T, boost::numeric::interval<T>, S>(w, x);
  check_from<T, boost::numeric::interval<T, il::policies<
    il::save_state<il::rounded_arith_std<T> >, il::checking_base<T> > >, S>(w, x);
  check_from<T, boost::numeric::interval<T, il::policies<
    il::save_state<il::rounded_arith_opp<T> >, il::checking_base<T> > >, S>(w, x);
}

template<class T, class U> void test()
{
  typedef std::numeric_limits<T> lim;
  typedef std::numeric_limits<U> ulim;
  volatile U const three = 3, tiny = lim::denorm_min(), min = (lim::min)(), max = (lim::max)();
  U const values[] = { 0, 1, 1 / three, 2 / three, min, min / three, tiny, tiny / three,
                       tiny * 5 / three, max, max * (1 + ulim::epsilon()), max * 2,
                       ulim::infinity() };
  for (unsigned i = 0; i < sizeof values / sizeof values[0]; ++i)
    for (int s = 0; s < 2; ++s)
    {
      U const x = s ? U(-values[i]) : values[i];
      check<T, il::save_state<il::rounded_arith_std<T> > >(x);
      check<T, il::save_state<il::rounded_arith_opp<T> > >(x);
      d_wrap const d = { static_cast<double>(x), { 0, 0 } };
      check_froms<T, double>(d, d.v);
    }
}

#if defined(__SIZEOF_FLOAT128__)
// __float128 converts through a library call (GCC bug 34678 merged two).
template<class T> void test_float128()
{
  volatile double const three = 3;
  __float128 const values[] = { 1 / (__float128)three, -2 / (__float128)three,
                                (__float128)1e-40 / three };
  for (unsigned i = 0; i < sizeof values / sizeof values[0]; ++i)
    check_froms<T, __float128>(values[i], values[i]);
}
#endif

int main()
{
  test<float, double>();
#if defined(__SIZEOF_FLOAT128__)
  test_float128<float>();
  test_float128<double>();
#endif
  return boost::report_errors();
}
