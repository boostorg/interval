// Runs ITF1788 cases on Boost.Interval; itf1788.py translates the suite and scores the output.
// Distributed under the Boost Software License, Version 1.0.
//
// in:  <id> <operation>/<argument kinds> <bits>...   (bits: binary64 as 16 hex digits; i takes two)
// out: <id> missing | <id> i <lo> <hi> | <id> n <x> | <id> b 0|1

#include <boost/numeric/interval.hpp>
#include <boost/core/bit.hpp>
#include <boost/cstdint.hpp>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string>
#ifdef __GLIBC__
#include <gnu/libc-version.h>
#endif

namespace bn = boost::numeric;
namespace il = boost::numeric::interval_lib;
typedef bn::interval<double, il::policies<il::save_state<il::rounded_transc_std<double> >,
    il::checking_base<double> > > I;

double number(std::istream& in)
{
  boost::uint64_t bits = 0;
  in >> bits;
  return boost::core::bit_cast<double>(bits);
}

I interval(std::istream& in)
{
  double const lo = number(in);
  double const hi = number(in);
  return I(lo, hi, true);
}

void put(std::ostream& out, double x)
{
  out << std::setw(16) << boost::core::bit_cast<boost::uint64_t>(x);
}
bool result(std::ostream& out, double x) { out << " n "; put(out, x); return true; }
bool result(std::ostream& out, bool x) { out << " b " << x; return true; }
bool result(std::ostream& out, I const& x)
{
  out << " i ";
  put(out, x.lower());
  out << ' ';
  put(out, x.upper());
  return true;
}

// Writes the result of the case and returns true, or returns false if the library lacks it.
bool run(std::string const& key, std::istream& in, std::ostream& out)
{
#define UNARY(name, expr) \
  if (key == name "/i") { I const x = interval(in); return result(out, expr); }
#define BINARY(name, expr) \
  if (key == name "/ii") { I const x = interval(in); I const y = interval(in); return result(out, expr); }

  UNARY("neg", -x)
  BINARY("add", x + y)
  BINARY("sub", x - y)
  BINARY("mul", x * y)
  BINARY("div", x / y)
  UNARY("recip", il::multiplicative_inverse(x))
  UNARY("sqr", square(x))
  UNARY("sqrt", sqrt(x))
  if (key == "pown/in") {
    I const x = interval(in);
    return result(out, pow(x, static_cast<int>(number(in))));
  }
  UNARY("exp", exp(x))
  UNARY("log", log(x))
  UNARY("sin", sin(x))
  UNARY("cos", cos(x))
  UNARY("tan", tan(x))
  UNARY("asin", asin(x))
  UNARY("acos", acos(x))
  UNARY("atan", atan(x))
  UNARY("sinh", sinh(x))
  UNARY("cosh", cosh(x))
  UNARY("tanh", tanh(x))
  UNARY("asinh", asinh(x))
  UNARY("acosh", acosh(x))
  UNARY("atanh", atanh(x))
  UNARY("abs", abs(x))
  BINARY("min", (bn::min)(x, y))
  BINARY("max", (bn::max)(x, y))
  BINARY("intersection", intersect(x, y))
  BINARY("convexHull", hull(x, y))
  UNARY("inf", x.lower())
  UNARY("sup", x.upper())
  UNARY("mid", median(x))
  UNARY("wid", width(x))
  UNARY("mag", norm(x))
  UNARY("isEmpty", bn::empty(x))
  BINARY("equal", bn::equal(x, y))
  BINARY("subset", subset(x, y))
  BINARY("disjoint", !overlap(x, y))
  // Not required by 1788.1:
  UNARY("pos", +x)
  UNARY("isSingleton", singleton(x))
  BINARY("precedes", il::cerle(x, y))
  BINARY("strictPrecedes", il::cerlt(x, y))
  if (key == "isMember/ni") {
    double const m = number(in);
    return result(out, bn::in(m, interval(in)));
  }
  if (key == "rootn/in") {
    I const x = interval(in);
    return result(out, nth_root(x, static_cast<int>(number(in))));
  }
  if (key == "b-numsToInterval/nn") {
    double const lo = number(in);
    double const hi = number(in);
    return result(out, I(lo, hi));
  }
#undef UNARY
#undef BINARY
  return false;
}

int main()
{
#ifdef __GLIBC__
  std::cout << "# libm glibc " << gnu_get_libc_version() << "\n";
#else
  std::cout << "# libm unknown\n";
#endif
  std::cout << "# compiler " << BOOST_COMPILER << "\n";

  std::string line;
  while (std::getline(std::cin, line)) {
    std::istringstream in(line);
    std::string id, key;
    in >> id >> key >> std::hex;
    std::ostringstream out;
    out << std::hex << std::setfill('0');
    std::cout << id << (run(key, in, out) ? out.str() : std::string(" missing")) << "\n";
  }
}
