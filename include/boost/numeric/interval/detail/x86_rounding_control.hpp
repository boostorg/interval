/* Boost interval/detail/x86_rounding_control.hpp file
 *
 * Copyright 2000 Jens Maurer
 * Copyright 2002 Hervé Brönnimann, Guillaume Melquiond, Sylvain Pion
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or
 * copy at http://www.boost.org/LICENSE_1_0.txt)
 */

#ifndef BOOST_NUMERIC_INTERVAL_DETAIL_X86_ROUNDING_CONTROL_HPP
#define BOOST_NUMERIC_INTERVAL_DETAIL_X86_ROUNDING_CONTROL_HPP

#include <boost/numeric/interval/detail/x86_common.hpp>

#if defined(__GNUC__) || defined(__BORLANDC__) && defined(__clang__)
#  include <boost/numeric/interval/detail/x86gcc_rounding_control.hpp>
#elif defined(__BORLANDC__)
#  include <boost/numeric/interval/detail/bcc_rounding_control.hpp>
#elif defined(_MSC_VER)
#  include <boost/numeric/interval/detail/msvc_rounding_control.hpp>
#elif defined(__MWERKS__) || defined(__ICC) || defined (__SUNPRO_CC)
#  define BOOST_NUMERIC_INTERVAL_USE_C99_SUBSYSTEM
#  include <boost/numeric/interval/detail/c99sub_rounding_control.hpp>
#else
#  error Unsupported C++ compiler.
#endif

namespace boost {
namespace numeric {
namespace interval_lib {

namespace detail {

#ifdef BOOST_NUMERIC_INTERVAL_USE_C99_SUBSYSTEM
typedef c99_rounding_control x86_rounding_control;
#undef BOOST_NUMERIC_INTERVAL_USE_C99_SUBSYSTEM
#else
struct fpu_rounding_modes
{
  unsigned short to_nearest;
  unsigned short downward;
  unsigned short upward;
  unsigned short toward_zero;
};

// Every field but rounding: all exceptions masked, extended precision.  The
// hardware default 0x037f is the same without x87_ic_affine (287 only).
BOOST_INLINE_CONSTEXPR unsigned short x87_cw_extended =
  x87_ic_affine | x87_pc_64 | x87_reserved | x87_em_all;

// One control word per rounding mode: Base | the rounding field.  A static
// member of a class template is a single object in the whole program.
template<unsigned short Base>
struct x87_rnd_modes
{
  static const fpu_rounding_modes value;
};

template<unsigned short Base>
const fpu_rounding_modes x87_rnd_modes<Base>::value = {
  Base | x87_rc_nearest, Base | x87_rc_down, Base | x87_rc_up, Base | x87_rc_zero };

typedef x87_rnd_modes<x87_cw_extended> rnd_mode;

struct x86_rounding_control: x86_rounding
{
  static void to_nearest()  { set_rounding_mode(rnd_mode::value.to_nearest);  }
  static void downward()    { set_rounding_mode(rnd_mode::value.downward);    }
  static void upward()      { set_rounding_mode(rnd_mode::value.upward);      }
  static void toward_zero() { set_rounding_mode(rnd_mode::value.toward_zero); }
};
#endif // BOOST_NUMERIC_INTERVAL_USE_C99_SUBSYSTEM

} // namespace detail

template<>
struct rounding_control<float>: detail::x86_rounding_control
{
  static float force_rounding(const float& r) 
  { volatile float r_ = r; return r_; }
};

template<>
struct rounding_control<double>: detail::x86_rounding_control
{
  /*static double force_rounding(double r) 
  { asm volatile ("" : "+m"(r) : ); return r; }*/
  static double force_rounding(const double& r) 
  { volatile double r_ = r; return r_; }
};

namespace detail {

template<bool>
struct x86_rounding_control_long_double;

template<>
struct x86_rounding_control_long_double<false>: x86_rounding_control
{
  static long double force_rounding(long double const &r)
  { volatile long double r_ = r; return r_; }
};

// An x87 long double needs no rounding to memory, but the result must still be
// computed before the next change of rounding mode.  The empty asm takes the
// value as an operand, which makes the computation a dependency of it, and the
// "memory" clobber keeps it before the mode change.
template<>
struct x86_rounding_control_long_double<true>: x86_rounding_control
{
#if defined(__GNUC__)
  static long double force_rounding(long double r)
  { __asm__ __volatile__ ("" : "+t"(r) : : "memory"); return r; }
#else
  static long double const &force_rounding(long double const &r)
  { return r; }
#endif
};

} // namespace detail

template<>
struct rounding_control<long double>:
  detail::x86_rounding_control_long_double< (sizeof(long double) >= 10) >
{};

} // namespace interval_lib
} // namespace numeric
} // namespace boost

#undef BOOST_NUMERIC_INTERVAL_NO_HARDWARE

#endif /* BOOST_NUMERIC_INTERVAL_DETAIL_X86_ROUNDING_CONTROL_HPP */
