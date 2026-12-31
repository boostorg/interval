// IEEE 1788.1-2017 conformance report: runs the ITF1788 suite on interval<double>.
// Usage: itf1788 [Boost.Test options] -- <directory of the .itl files> <table to write>
//
// Distributed under the Boost Software License, Version 1.0.

#define BOOST_TEST_NO_MAIN
#define BOOST_TEST_ALTERNATIVE_INIT_API
#include <algorithm>
#include <boost/filesystem.hpp>
#include <boost/mp11/integer_sequence.hpp>
#include <boost/numeric/interval.hpp>
#include <boost/test/included/unit_test.hpp>
#include <boost/variant2/variant.hpp>
#include <cmath>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iterator>
#include <map>
#include <regex>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace bn = boost::numeric;
namespace fs = boost::filesystem;
namespace il = bn::interval_lib;
namespace mp = boost::mp11;
namespace ut = boost::unit_test;
namespace v2 = boost::variant2;
using I =
    bn::interval<double,
                 il::policies<il::save_state<il::rounded_transc_std<double>>,
                              il::checking_base<double>>>;
struct unsupported {}; // text, a list, or a decorated interval
using value = v2::variant<I, double, bool, unsupported>;
using function = std::function<value(std::vector<value> const &)>;

template <class... Args, class F, std::size_t... N>
function call(F f, mp::index_sequence<N...>)
{
  return [f](std::vector<value> const &a) {
    return value(f(v2::get<Args>(a.at(N))...));
  };
}
template <class... Args, class F> function as(F f)
{
  return call<Args...>(f, mp::index_sequence_for<Args...>());
}

// The suite's functions that the library has.
std::map<std::string, function> const functions = {
    {"neg", as<I>([](I x) { return -x; })},
    {"add", as<I, I>([](I x, I y) { return x + y; })},
    {"sub", as<I, I>([](I x, I y) { return x - y; })},
    {"mul", as<I, I>([](I x, I y) { return x * y; })},
    {"div", as<I, I>([](I x, I y) { return x / y; })},
    {"recip", as<I>([](I x) { return il::multiplicative_inverse(x); })},
    {"sqr", as<I>([](I x) { return square(x); })},
    {"sqrt", as<I>([](I x) { return sqrt(x); })},
    {"pown",
     as<I, double>([](I x, double n) { return pow(x, static_cast<int>(n)); })},
    {"exp", as<I>([](I x) { return exp(x); })},
    {"log", as<I>([](I x) { return log(x); })},
    {"sin", as<I>([](I x) { return sin(x); })},
    {"cos", as<I>([](I x) { return cos(x); })},
    {"tan", as<I>([](I x) { return tan(x); })},
    {"asin", as<I>([](I x) { return asin(x); })},
    {"acos", as<I>([](I x) { return acos(x); })},
    {"atan", as<I>([](I x) { return atan(x); })},
    {"sinh", as<I>([](I x) { return sinh(x); })},
    {"cosh", as<I>([](I x) { return cosh(x); })},
    {"tanh", as<I>([](I x) { return tanh(x); })},
    {"asinh", as<I>([](I x) { return asinh(x); })},
    {"acosh", as<I>([](I x) { return acosh(x); })},
    {"atanh", as<I>([](I x) { return atanh(x); })},
    {"abs", as<I>([](I x) { return abs(x); })},
    {"min", as<I, I>([](I x, I y) { return (bn::min)(x, y); })},
    {"max", as<I, I>([](I x, I y) { return (bn::max)(x, y); })},
    {"intersection", as<I, I>([](I x, I y) { return intersect(x, y); })},
    {"convexHull", as<I, I>([](I x, I y) { return hull(x, y); })},
    {"b-numsToInterval",
     as<double, double>([](double l, double u) { return I(l, u); })},
    {"inf", as<I>([](I x) { return x.lower(); })},
    {"sup", as<I>([](I x) { return x.upper(); })},
    {"mid", as<I>([](I x) { return median(x); })},
    {"wid", as<I>([](I x) { return width(x); })},
    {"mag", as<I>([](I x) { return norm(x); })},
    {"isEmpty", as<I>([](I x) { return bn::empty(x); })},
    {"equal", as<I, I>([](I x, I y) { return bn::equal(x, y); })},
    {"subset", as<I, I>([](I x, I y) { return subset(x, y); })},
    {"disjoint", as<I, I>([](I x, I y) { return !overlap(x, y); })},
    {"pos", as<I>([](I x) { return +x; })},
    {"rootn", as<I, double>([](I x, double n) {
       return nth_root(x, static_cast<int>(n));
     })},
    {"isMember", as<double, I>([](double m, I x) { return bn::in(m, x); })},
    {"isSingleton", as<I>([](I x) { return singleton(x); })},
    {"precedes", as<I, I>([](I x, I y) { return il::cerle(x, y); })},
    {"strictPrecedes", as<I, I>([](I x, I y) { return il::cerlt(x, y); })},
};

struct group {
  group(char const *n, bool t, char const *f)
      : name(n), tight(t), functions(f) {}
  std::string name;
  bool tight; // 1788.1 requires the tightest result (6.5.2, 6.7.3)
  std::string functions;
  int cases = 0, run = 0, contains = 0, tightest = 0;
};

// The functions 1788.1 requires; the last group is outside it and not in the
// total.
std::vector<group> groups = {
    {"Basic (4.1)", true, "neg add sub mul div recip sqr sqrt fma"},
    {"Power (4.1)", false, "pown pow exp exp2 exp10 log log2 log10"},
    {"Trigonometric, hyperbolic (4.1)", false,
     "sin cos tan asin acos atan atan2 sinh cosh tanh asinh acosh atanh"},
    {"Integer (4.1)", true,
     "sign ceil floor trunc roundTiesToEven roundTiesToAway"},
    {"Absmax (4.1)", true, "abs min max"},
    {"Cancellative (6.7.3)", true, "cancelMinus cancelPlus"},
    {"Set (6.7.4)", false, "intersection convexHull"},
    {"Constructors (6.7.5)", true,
     "b-numsToInterval d-numsToInterval b-textToInterval d-textToInterval"},
    {"Numeric (6.7.6)", true, "inf sup mid rad wid mag mig"},
    {"Boolean (6.7.7)", true,
     "isEmpty isEntire isNaI equal subset interior disjoint"},
    {"Decoration (6.7.8)", true, "newDec intervalPart decorationPart setDec"},
    {"Not required by 1788.1", true,
     "pos rootn isMember isSingleton precedes strictPrecedes"},
};

struct test {
  std::string name, function;
  std::vector<value> arguments, results;
  bool signal;
};

double number(std::string const &s)
{
  char *end;
  double const x = std::strtod(s.c_str(), &end);
  if (*end)
    throw std::runtime_error("not a number: " + s);
  return x;
}

value literal(std::string const &s)
{
  static std::regex const interval(R"(\[\s*([^\s,]*)\s*(?:,\s*([^\s,]*)\s*)?\])");
  static std::regex const other(R"(\[nai\]|\[.*\]_\w+|["{].*|(?!infinity|NaN)[A-Za-z]\w*)");
  std::smatch m;
  if (s == "true" || s == "false")               return s == "true";
  else if (std::regex_match(s, other))           return unsupported();
  else if (!std::regex_match(s, m, interval)) return number(s);
  else if (m[1] == "entire")                     return I::whole();
  else if (m[1] == "empty" || m[1] == "")        return I::empty();
  return I(number(m[1]), number(m[m[2].matched ? 2 : 1]), true);
}

// Reads "function arguments = results [signal name];" statements.
std::vector<test> read(fs::path const &path)
{
  static std::regex const token(
      R"(//.*|/\*[^*]*\*+(?:[^/*][^*]*\*+)*/|testcase\s+\S+\s*\{|"[^"]*"|\{[^{};]*\})"
      R"(|\[[^\]]*\](?:_\w+)?|[\w.+-]+|\n|\S)");
  std::ifstream in(path.string().c_str());
  std::string const text(std::istreambuf_iterator<char>(in), {});
  std::string const file = path.filename().string() + ":";
  std::vector<test> tests;
  std::vector<std::string> t;
  int line = 1;
  for (std::sregex_iterator m(text.begin(), text.end(), token), end; m != end; ++m) {
    std::string const s = m->str();
    if (s == ";")
    {
      auto const equals = std::find(t.begin(), t.end(), "=");
      auto const signal = std::find(t.begin(), t.end(), "signal");
      if (std::count(t.begin(), t.end(), "=") != 1 || t[0] == "=" || equals >= signal - 1)
      {
        throw std::runtime_error(file + std::to_string(line) + ": not a test");
      }

      test x{file + std::to_string(line) + " ", t[0], {}, {}, signal != t.end()};
      for (auto const &word : t)
      {
        x.name += " " + word;
      }
      std::transform(t.begin() + 1, equals, std::back_inserter(x.arguments), literal);
      std::transform(equals + 1, signal, std::back_inserter(x.results), literal);
      tests.push_back(x);
      t.clear();
    }
    else if (s[0] != '\n' && s[0] != '/' && s.compare(0, 8, "testcase") != 0 && (s != "}" || !t.empty()))
    {
      t.push_back(s);
    }
    line += static_cast<int>(std::count(s.begin(), s.end(), '\n'));
  }

  if (!t.empty()) throw std::runtime_error(file + " incomplete test");
  return tests;
}

std::string show(value const &v) {
  std::ostringstream out;
  out << std::setprecision(17) << std::boolalpha;
  if (auto x = v2::get_if<I>(&v))      out << '[' << x->lower() << ", " << x->upper() << ']';
  if (auto x = v2::get_if<double>(&v)) out << *x;
  if (auto x = v2::get_if<bool>(&v))   out << *x;
  return out.str();
}

bool contains(value const &got, value const &want) {
  I const *const x = v2::get_if<I>(&got);
  I const *const y = v2::get_if<I>(&want);
  if (!x || !y) return false;
  else if (bn::empty(*y)) // [inf, inf] is no interval
    return bn::empty(*x) || (x->lower() <= x->upper() && std::isfinite(median(*x)));
  return x->lower() <= y->lower() && y->upper() <= x->upper();
}

bool same(value const &got, value const &want)
{
  if (got.index() != want.index())     return false;
  if (auto x = v2::get_if<I>(&got))    return bn::equal(*x, v2::get<I>(want));
  if (auto x = v2::get_if<bool>(&got)) return *x == v2::get<bool>(want);

  double const x = v2::get<double>(got);
  double const y = v2::get<double>(want);
  return std::isnan(y) ? std::isnan(x) : x == y && std::signbit(x) == std::signbit(y);
}

void check(group &g, test const &t)
{
  value want = t.results[0];
  // 6.7.6: a zero from inf is -0, any other +0; one case of the suite differs.
  auto const zero = v2::get_if<double>(&want);
  if (zero && *zero == 0) *zero = t.function == "inf" ? -0.0 : 0.0;

  value const got = functions.at(t.function)(t.arguments);
  bool const tight = !t.signal && same(got, want); // the library never signals
  bool const valid = tight || (!t.signal && contains(got, want));
  g.contains += valid;
  g.tightest += tight;
  BOOST_CHECK_MESSAGE(valid && (tight || !g.tight), (valid ? "not tight: " : "wrong: ") + show(got));
  BOOST_WARN_MESSAGE(tight || !valid || g.tight, "not tight: " + show(got));
}

// Registers a test case; it is skipped if the library lacks the function or an
// operand's type.
void add(group &g, ut::test_suite &suite, test const &t)
{
  auto const supported = [](value const &v) {
    return !v2::holds_alternative<unsupported>(v);
  };
  bool const run =
      functions.count(t.function) &&
      std::all_of(t.arguments.begin(), t.arguments.end(), supported) &&
      std::all_of(t.results.begin(), t.results.end(), supported);
  ++g.cases;
  g.run += run;
  auto *const c = ut::make_test_case([&g, t] { check(g, t); }, t.name, __FILE__, __LINE__);
  if (!run) c->p_default_status.value = ut::test_unit::RS_DISABLED;
  suite.add(c);
}

bool init() {
  auto &master = ut::framework::master_test_suite();
  if (master.argc != 3) throw std::runtime_error("arguments: <suite> <table>");

  std::map<std::string, std::vector<test>> tests; // by function
  for (auto const &f : fs::directory_iterator(master.argv[1]))
  {
    for (test const &t : read(f.path()))
    {
      tests[t.function].push_back(t);
    }
  }

  for (group &g : groups) {
    auto *const suite = BOOST_TEST_SUITE(g.name);
    master.add(suite);
    std::istringstream names(g.functions);
    for (std::string name; names >> name;)
    {
      if (tests[name].empty()) throw std::runtime_error("no tests for " + name);
      for (test const &t : tests[name])
      {
        add(g, *suite, t);
      }
    }
  }
  return true;
}

// The counts in Markdown; the last line is the sentence for README.md.
void write(std::ostream &out)
{
  auto const row = [&out](group const &g) {
    out << "| " << g.name << " | " << g.cases << " | " << g.run << " | "
        << g.contains << " | " << g.tightest << " |\n";
  };
  group total("**Total**", false, "");
  for (auto g = groups.begin(); g != groups.end() - 1; ++g)
  {
    total.cases += g->cases;
    total.run += g->run;
    total.contains += g->contains;
    total.tightest += g->tightest;
  }
  out << "| IEEE 1788.1 (ITF1788) | Cases | Run | Contains | Tight |\n| :--- | "
         "---: | ---: | ---: | ---: |\n";
  std::for_each(groups.begin(), groups.end() - 1, row);
  row(total);
  row(groups.back());
  out << R"(
Run: the library has the function, and the case has no decorated interval. Contains: the result contains the exact one.
Tight: it is also the smallest such interval, which 1788.1 requires only for Basic, Integer, Absmax and Cancellative.
A number or a boolean counts in both columns if it is correct.

1788.1, the simplified standard, does not require the functions of the last row. The full 1788-2015 requires
`precedes` and `strictPrecedes`, and recommends `rootn`, `isMember` and `isSingleton`; `pos` is in neither.

)" << "of "
      << total.cases << " cases, the library can run " << total.run << "; "
      << total.contains << " of these results contain the exact result and "
      << total.tightest << " are also the tightest.\n";
}

int main(int argc, char **argv)
{
  int const result = ut::unit_test_main(init, argc, argv);
  if (result == 0)
  {
    std::ofstream out(argv[argc - 1]);
    write(out);
    if (!out) return 1;
  }
  return result;
}
