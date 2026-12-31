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
#include <climits>
#include <ostream>
#include <stdexcept>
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

template<class T>
void test_int(T a, T b, T m) {
  typedef interval<T> I;
  test_rounding<T, rounded_arith_exact<T> >(a, b, m);
  test_rounding<T, rounded_arith_std<T> >(a, b, m);
  test_rounding<T, rounded_arith_opp<T> >(a, b, m);
  test_interval<I>(a, b, m);
}

// x + y overflows when both bounds are near the same limit
template<class T>
void test_signed() {
  const T lo = (std::numeric_limits<T>::min)();
  const T hi = (std::numeric_limits<T>::max)();
  test_int<T>(hi - 2, hi, hi - 1);
  test_int<T>(hi - 1, hi, hi - 1);
  test_int<T>(hi, hi, hi);
  test_int<T>(lo, lo, lo);
  test_int<T>(lo, lo + 2, lo + 1);
  test_int<T>(lo + 1, lo + 3, lo + 2);
  test_int<T>(lo, lo + 1, lo + 1); // rounded toward zero, as (x + y) / 2
  test_int<T>(-3, -1, -2);
  test_int<T>(-5, -2, -3);
  // bounds of opposite signs keep (x + y) / 2
  test_int<T>(lo, hi, 0);
  test_int<T>(-4, 1, -1);
}

template<class T>
void test_unsigned() {
  const T hi = (std::numeric_limits<T>::max)();
  test_int<T>(hi - 2, hi, hi - 1);
  test_int<T>(hi - 1, hi, hi - 1);
  test_int<T>(hi, hi, hi);
  test_int<T>(0, hi, hi / 2);
}

// a user-defined integer without %, unary minus, < or !=: median is (x + y) / 2
struct udint {
  int v;
  udint(int v_ = 0): v(v_) {}
};
inline udint operator+(udint a, udint b) { return udint(a.v + b.v); }
inline udint operator/(udint a, int b) { return udint(a.v / b); }
inline bool operator==(udint a, udint b) { return a.v == b.v; }
inline std::ostream& operator<<(std::ostream& os, udint a) { return os << a.v; }

// % without <
struct only_mod: udint { only_mod(int v_): udint(v_) {} };
inline only_mod operator+(only_mod a, only_mod b) { return only_mod(a.v + b.v); }
inline only_mod operator/(only_mod a, int b) { return only_mod(a.v / b); }
inline only_mod operator%(only_mod a, int b) { return only_mod(a.v % b); }

// % and < only through int, so that x / 2 + x % 2 is ambiguous
struct convertible: udint {
  convertible(int v_): udint(v_) {}
  operator int() const { return v; }
};
inline convertible operator+(convertible a, convertible b) { return convertible(a.v + b.v); }
inline convertible operator/(convertible a, int b) { return convertible(a.v / b); }
inline bool operator==(convertible a, convertible b) { return a.v == b.v; }

// a user-defined integer of fixed width with % and <, whose sum wraps
struct wrapping {
  int v; // -128 to 127
  wrapping(int v_): v(((v_ + 128) & 255) - 128) {}
};
inline wrapping operator+(wrapping a, wrapping b) { return wrapping(a.v + b.v); }
inline wrapping operator/(wrapping a, int b) { return wrapping(a.v / b); }
inline wrapping operator%(wrapping a, int b) { return wrapping(a.v % b); }
inline bool operator<(wrapping a, wrapping b) { return a.v < b.v; }
inline bool operator==(wrapping a, wrapping b) { return a.v == b.v; }
inline std::ostream& operator<<(std::ostream& os, wrapping a) { return os << a.v; }

// a user-defined integer limited to Min to Max, which may leave out 0; as in
// Boost.Safe Numerics, the results of its operators have a wider type
template<int Min, int Max>
struct ranged {
  int v;
  ranged(int v_): v(v_) { if (v < Min || v > Max) throw std::out_of_range("ranged"); }
};
template<int Min, int Max> int operator+(ranged<Min, Max> a, ranged<Min, Max> b) { return a.v + b.v; }
template<int Min, int Max> int operator/(ranged<Min, Max> a, int b) { return a.v / b; }
template<int Min, int Max> int operator%(ranged<Min, Max> a, int b) { return a.v % b; }
template<int Min, int Max> bool operator<(ranged<Min, Max> a, int b) { return a.v < b; }
template<int Min, int Max> bool operator==(ranged<Min, Max> a, ranged<Min, Max> b) { return a.v == b.v; }
template<int Min, int Max> std::ostream& operator<<(std::ostream& os, ranged<Min, Max> a) { return os << a.v; }

namespace std {
template<> struct numeric_limits<udint>: numeric_limits<int> {};
template<> struct numeric_limits<only_mod>: numeric_limits<int> {};
template<> struct numeric_limits<convertible>: numeric_limits<int> {};
template<> struct numeric_limits<wrapping>: numeric_limits<signed char> {};
template<int Min, int Max> struct numeric_limits<ranged<Min, Max> >: numeric_limits<int> {};
}

void test_wrapping() {
  typedef wrapping W;
  typedef rounded_arith_exact<W> Rounding;
  test_rounding<W, Rounding>(W(125), W(127), W(126));
  test_rounding<W, Rounding>(W(126), W(127), W(126));
  test_rounding<W, Rounding>(W(-128), W(-126), W(-127));
  test_rounding<W, Rounding>(W(-128), W(-127), W(-127));
  test_rounding<W, Rounding>(W(-128), W(127), W(0));
  test_rounding<W, Rounding>(W(-5), W(-2), W(-3));
}

template<class T>
void test_ranged(int a, int b, int m) {
  test_rounding<T, rounded_arith_exact<T> >(T(a), T(b), T(m));
}

int main() {
  test<float>();
  test<double>();
  // the sum of two bounds of a type narrower than int is computed in int
  test_int<short>(20000, 30000, 25000);
  test_int<signed char>(93, 127, 110);
  test_signed<signed char>();
  test_signed<short>();
  test_signed<int>();
  test_signed<long>();
  test_unsigned<unsigned char>();
  test_unsigned<unsigned short>();
  test_unsigned<unsigned>();
  test_unsigned<unsigned long>();
#if defined(BOOST_HAS_LONG_LONG)
  test_signed<boost::long_long_type>();
  test_unsigned<boost::ulong_long_type>();
#endif
  test_rounding<udint, rounded_arith_exact<udint> >(-7, 2, -2);
  test_rounding<udint, rounded_arith_exact<udint> >(3, 6, 4);
  test_rounding<only_mod, rounded_arith_exact<only_mod> >(3, 6, 4);
  test_rounding<convertible, rounded_arith_exact<convertible> >(3, 6, 4);
  test_ranged<ranged<10, 100> >(20, 31, 25);
  test_ranged<ranged<10, 100> >(21, 31, 26);
  test_ranged<ranged<10, 100> >(10, 11, 10);
  test_ranged<ranged<-100, -10> >(-31, -20, -25);
  test_ranged<ranged<-100, -10> >(-31, -21, -26);
#ifndef BOOST_NO_SFINAE_EXPR  // Otherwise only built-in integers avoid the sum.
  test_wrapping();
  test_ranged<ranged<10, INT_MAX> >(INT_MAX - 2, INT_MAX, INT_MAX - 1);
#endif
  return boost::report_errors();
}
