/* Boost interval/detail/ppc_rounding_control.hpp file
 *
 * Copyright 2000 Jens Maurer
 * Copyright 2002 Hervé Brönnimann, Guillaume Melquiond, Sylvain Pion
 * Copyright 2005 Guillaume Melquiond
 *
 * Distributed under the Boost Software License, Version 1.0.
 * (See accompanying file LICENSE_1_0.txt or
 * copy at http://www.boost.org/LICENSE_1_0.txt)
 */

#ifndef BOOST_NUMERIC_INTERVAL_DETAIL_PPC_ROUNDING_CONTROL_HPP
#define BOOST_NUMERIC_INTERVAL_DETAIL_PPC_ROUNDING_CONTROL_HPP

#if !defined(powerpc) && !defined(__powerpc__) && !defined(__ppc__)
#error This header only works on PPC CPUs.
#endif

#if defined(__GNUC__ ) || (__IBMCPP__ >= 700)

namespace boost {
namespace numeric {
namespace interval_lib {
namespace detail {

typedef union {
  ::boost::ulong_long_type uimode;
  double dmode;
} rounding_mode_struct;

// mtfsf 255 loads the FPSCR from the low word of a double, so each mode is
// a double image: ppc_fpscr_image | one RN value.  The image's low word is 0
// (flags clear, traps disabled, NI off); its high word only makes the double
// a quiet NaN.
BOOST_INLINE_CONSTEXPR ::boost::ulong_long_type ppc_fpscr_image   = 0xFFF8000000000000ULL;
// Rounding control RN, the two lowest FPSCR bits.
BOOST_INLINE_CONSTEXPR ::boost::ulong_long_type ppc_rn_to_nearest  = 0x0; // ties to even
BOOST_INLINE_CONSTEXPR ::boost::ulong_long_type ppc_rn_toward_zero = 0x1; // truncate
BOOST_INLINE_CONSTEXPR ::boost::ulong_long_type ppc_rn_upward      = 0x2; // toward +infinity
BOOST_INLINE_CONSTEXPR ::boost::ulong_long_type ppc_rn_downward    = 0x3; // toward -infinity

// A static member of a class template is a single object in the whole program.
template< ::boost::ulong_long_type Rn>
struct ppc_mode
{
  static const rounding_mode_struct value;
};

template< ::boost::ulong_long_type Rn>
const rounding_mode_struct ppc_mode<Rn>::value = { ppc_fpscr_image | Rn };

struct ppc_rounding_control
{
  typedef double rounding_mode;

  // The "memory" clobber makes the instruction a compiler fence, so that
  // rounded results are not moved across the change of rounding mode.
  // Clang moves floating-point operations across it nonetheless, so the
  // change of rounding mode is kept behind a function call there.
#if defined(__clang__)
  BOOST_NOINLINE
#endif
  static void set_rounding_mode(const rounding_mode mode)
  { __asm__ __volatile__ ("mtfsf 255,%0" : : "f"(mode) : "memory"); }

  static void get_rounding_mode(rounding_mode& mode)
  { __asm__ __volatile__ ("mffs %0" : "=f"(mode)); }

  static void downward()    { set_rounding_mode(ppc_mode<ppc_rn_downward>::value.dmode);    }
  static void upward()      { set_rounding_mode(ppc_mode<ppc_rn_upward>::value.dmode);      }
  static void to_nearest()  { set_rounding_mode(ppc_mode<ppc_rn_to_nearest>::value.dmode);  }
  static void toward_zero() { set_rounding_mode(ppc_mode<ppc_rn_toward_zero>::value.dmode); }
};

} // namespace detail

// Do not declare the following C99 symbols if <math.h> provides them.
// Otherwise, conflicts may occur, due to differences between prototypes.
#if !defined(_ISOC99_SOURCE) && !defined(__USE_ISOC99)
extern "C" {
  float rintf(float);
  double rint(double);
  long double rintl(long double);
}
#endif

template<>
struct rounding_control<float>:
  detail::ppc_rounding_control
{
  static float force_rounding(const float r)
  {
    float tmp;
    __asm__ __volatile__ ("frsp %0, %1" : "=f" (tmp) : "f" (r));
    return tmp;
  }
  static float to_int(const float& x) { return rintf(x); }
};

template<>
struct rounding_control<double>:
  detail::ppc_rounding_control
{
  static double force_rounding(const double& r)
  {
    double r_ = r;
    __asm__ __volatile__ ("" : "+d"(r_));
    return r_;
  }
  static double to_int(const double& r) { return rint(r); }
};

template<>
struct rounding_control<long double>:
  detail::ppc_rounding_control
{
  static long double force_rounding(const long double& r)
  {
    long double r_ = r;
#if __SIZEOF_LONG_DOUBLE__ == 8
    // Same format as double.
    __asm__ __volatile__ ("" : "+d"(r_));
#elif defined(__clang__)
    // Clang has no register constraint that works for both 128-bit ABIs.
    __asm__ __volatile__ ("" : "+m"(r_));
#else
    // FPRs for IBM double-double, a VSX register for IEEE 128-bit. A single
    // alternative, as GCC rejects a "+" operand with several when the value
    // is a constant.
    __asm__ __volatile__ ("" : "+wadm"(r_));
#endif
    return r_;
  }
  static long double to_int(const long double& r) { return rintl(r); }
};

} // namespace interval_lib
} // namespace numeric
} // namespace boost

#undef BOOST_NUMERIC_INTERVAL_NO_HARDWARE
#endif

#endif /* BOOST_NUMERIC_INTERVAL_DETAIL_PPC_ROUNDING_CONTROL_HPP */
