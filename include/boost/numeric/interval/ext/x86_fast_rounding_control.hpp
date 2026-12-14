/* Boost interval/detail/x86gcc_rounding_control.hpp file
 *
 * This header provides a rounding control policy
 * that avoids flushing results to memory. In
 * order for this optimization to be reliable, it
 * should be used only when no underflow or
 * overflow would happen without it. Indeed, only
 * values in range are correctly rounded.
 *
 * Copyright 2002 Hervé Brönnimann, Guillaume Melquiond, Sylvain Pion
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or
 * copy at http://www.boost.org/LICENSE_1_0.txt)
 */

#ifndef BOOST_NUMERIC_INTERVAL_EXT_X86_FAST_ROUNDING_CONTROL_HPP
#define BOOST_NUMERIC_INTERVAL_EXT_X86_FAST_ROUNDING_CONTROL_HPP

#include <boost/numeric/interval/rounding.hpp>
#include <boost/numeric/interval/detail/x86_rounding_control.hpp>

namespace boost {
namespace numeric {
namespace interval_lib {

namespace detail {

// All exceptions masked; precision and rounding are added below.
BOOST_INLINE_CONSTEXPR unsigned short x87_cw_base = x87_ic_affine | x87_reserved | x87_em_all;
// The base | the precision of each type, so results need no rounding to memory.
BOOST_INLINE_CONSTEXPR unsigned short x87_cw_f = x87_cw_base | x87_pc_24;
BOOST_INLINE_CONSTEXPR unsigned short x87_cw_d = x87_cw_base | x87_pc_53;
BOOST_INLINE_CONSTEXPR unsigned short x87_cw_l = x87_cw_base | x87_pc_64;

typedef x87_rnd_modes<x87_cw_f> rnd_mode_f;
typedef x87_rnd_modes<x87_cw_d> rnd_mode_d;
typedef x87_rnd_modes<x87_cw_l> rnd_mode_l;

} // namespace detail

template<class T>
struct x86_fast_rounding_control;

template<>
struct x86_fast_rounding_control<float>: detail::x86_rounding
{
  static void to_nearest()  { set_rounding_mode(detail::rnd_mode_f::value.to_nearest);  }
  static void downward()    { set_rounding_mode(detail::rnd_mode_f::value.downward);    }
  static void upward()      { set_rounding_mode(detail::rnd_mode_f::value.upward);      }
  static void toward_zero() { set_rounding_mode(detail::rnd_mode_f::value.toward_zero); }
  static const float& force_rounding(const float& r) { return r; }
};

template<>
struct x86_fast_rounding_control<double>: detail::x86_rounding
{
  static void to_nearest()  { set_rounding_mode(detail::rnd_mode_d::value.to_nearest);  }
  static void downward()    { set_rounding_mode(detail::rnd_mode_d::value.downward);    }
  static void upward()      { set_rounding_mode(detail::rnd_mode_d::value.upward);      }
  static void toward_zero() { set_rounding_mode(detail::rnd_mode_d::value.toward_zero); }
  static const double& force_rounding(const double& r) { return r; }
};

template<>
struct x86_fast_rounding_control<long double>: detail::x86_rounding
{
  static void to_nearest()  { set_rounding_mode(detail::rnd_mode_l::value.to_nearest);  }
  static void downward()    { set_rounding_mode(detail::rnd_mode_l::value.downward);    }
  static void upward()      { set_rounding_mode(detail::rnd_mode_l::value.upward);      }
  static void toward_zero() { set_rounding_mode(detail::rnd_mode_l::value.toward_zero); }
  static const long double& force_rounding(const long double& r) { return r; }
};

} // namespace interval_lib
} // namespace numeric
} // namespace boost

#endif // BOOST_NUMERIC_INTERVAL_EXT_X86_FAST_ROUNDING_CONTROL_HPP
