// Runs ITF1788 cases on Boost.Interval; itf1788.py translates the suite and scores the output.
// Distributed under the Boost Software License, Version 1.0.
//
// in:  <operation> <interval x> <interval y> <number n> <number m>   (unused arguments: 0)
// out: missing | [<lo>, <hi>] | <number> | true | false

#include <boost/numeric/interval.hpp>
#include <cstdlib>
#include <iomanip>
#include <iostream>
#include <string>

namespace bn = boost::numeric;
namespace il = boost::numeric::interval_lib;
using I = bn::interval<double, il::policies<il::save_state<il::rounded_transc_std<double>>,
    il::checking_base<double>>>;

double number(std::istream& in)
{
  std::string s;
  in >> s;
  return std::strtod(s.c_str(), nullptr);
}

I interval(std::istream& in)
{
  double const lo = number(in);
  double const hi = number(in);
  return I(lo, hi, true);
}

template<class T> void put(std::ostream& out, T const& x) { out << x; }
void put(std::ostream& out, I const& x) { out << '[' << x.lower() << ", " << x.upper() << ']'; }

// Writes the result of the case, or "missing" if the library lacks the operation.
void run(std::string const& op, std::istream& in, std::ostream& out)
{
  I const x = interval(in);
  I const y = interval(in);
  double const n = number(in);
  double const m = number(in);

#define CASE(name, expr) if (op == name) return put(out, expr);
  CASE("neg", -x)
  CASE("add", x + y)
  CASE("sub", x - y)
  CASE("mul", x * y)
  CASE("div", x / y)
  CASE("recip", il::multiplicative_inverse(x))
  CASE("sqr", square(x))
  CASE("sqrt", sqrt(x))
  CASE("pown", pow(x, static_cast<int>(n)))
  CASE("exp", exp(x))
  CASE("log", log(x))
  CASE("sin", sin(x))
  CASE("cos", cos(x))
  CASE("tan", tan(x))
  CASE("asin", asin(x))
  CASE("acos", acos(x))
  CASE("atan", atan(x))
  CASE("sinh", sinh(x))
  CASE("cosh", cosh(x))
  CASE("tanh", tanh(x))
  CASE("asinh", asinh(x))
  CASE("acosh", acosh(x))
  CASE("atanh", atanh(x))
  CASE("abs", abs(x))
  CASE("min", (bn::min)(x, y))
  CASE("max", (bn::max)(x, y))
  CASE("intersection", intersect(x, y))
  CASE("convexHull", hull(x, y))
  CASE("b-numsToInterval", I(n, m))
  CASE("inf", x.lower())
  CASE("sup", x.upper())
  CASE("mid", median(x))
  CASE("wid", width(x))
  CASE("mag", norm(x))
  CASE("isEmpty", bn::empty(x))
  CASE("equal", bn::equal(x, y))
  CASE("subset", subset(x, y))
  CASE("disjoint", !overlap(x, y))
  // Not required by 1788.1:
  CASE("pos", +x)
  CASE("isSingleton", singleton(x))
  CASE("precedes", il::cerle(x, y))
  CASE("strictPrecedes", il::cerlt(x, y))
  CASE("isMember", bn::in(n, x))
  CASE("rootn", nth_root(x, static_cast<int>(n)))
#undef CASE
  out << "missing";
}

int main()
{
  std::cout << std::setprecision(17) << std::boolalpha;
  for (std::string op; std::cin >> op; std::cout << "\n") run(op, std::cin, std::cout);
}
