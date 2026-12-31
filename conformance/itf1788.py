#!/usr/bin/env python3
"""IEEE 1788.1-2017 conformance report for Boost.Interval, from the ITF1788 suite.

Downloads the suite at a pinned commit, parses it, runs its cases through the adapter
(adapter.cpp, built by CMake with BOOST_NUMERIC_INTERVAL_IEEE1788_CONFORMANCE=ON)
and writes a JUnit report, ieee1788.xml, its counts per group, ieee1788.md, and a copy
of the README.md with the current numbers.
A low pass rate is not an error; a suite or adapter that cannot be read or run is.
The suite's files are LGPL and Apache-2.0: never commit them.

Distributed under the Boost Software License, Version 1.0.
"""
from __future__ import annotations

import argparse, hashlib, io, math, pathlib, pickle, re, struct, subprocess, sys, tarfile
from dataclasses import dataclass
from typing import Literal, NamedTuple, TypeAlias, cast

import junitparser as jp
import pyparsing as pp
import requests

COMMIT = "b6ee1e24d209c289f99a68ddc357839935799eae"
URL = "https://codeload.github.com/oheim/ITF1788/tar.gz/" + COMMIT
SUITE_SHA256 = "4f9afb687ee644f237d1a88f90689e75c8fdcf235e66e1f55cb56a7453bcc744"
HERE = pathlib.Path(__file__).resolve().parent

# Operations 1788.1 requires. "tight": the result shall be tightest (6.5.2, 6.7.3).
# "valid": it must only contain the exact result (6.4). "exact": not an interval enclosure.
Accuracy: TypeAlias = Literal["tight", "valid", "exact"]
REQUIRED: dict[str, tuple[Accuracy, str]] = {
    "Basic (4.1)": ("tight", "neg add sub mul div recip sqr sqrt fma"),
    "Power (4.1)": ("valid", "pown pow exp exp2 exp10 log log2 log10"),
    "Trigonometric, hyperbolic (4.1)": ("valid",
        "sin cos tan asin acos atan atan2 sinh cosh tanh asinh acosh atanh"),
    "Integer (4.1)": ("tight", "sign ceil floor trunc roundTiesToEven roundTiesToAway"),
    "Absmax (4.1)": ("tight", "abs min max"),
    "Cancellative (6.7.3)": ("tight", "cancelMinus cancelPlus"),
    "Set (6.7.4)": ("valid", "intersection convexHull"),
    "Constructors (6.7.5)": ("exact",
        "b-numsToInterval d-numsToInterval b-textToInterval d-textToInterval"),
    "Numeric (6.7.6)": ("exact", "inf sup mid rad wid mag mig"),
    "Boolean (6.7.7)": ("exact", "isEmpty isEntire isNaI equal subset interior disjoint"),
    "Decoration (6.7.8)": ("exact", "newDec intervalPart decorationPart setDec"),
}
# Not required by 1788.1 (Annex A), but in the library: tested, not counted in the totals.
# The suite's other operations are ignored.
EXTRA: dict[str, tuple[Accuracy, str]] = {
    "Not required by 1788.1": ("tight", "pos rootn isMember isSingleton precedes strictPrecedes"),
}
TESTED = {**REQUIRED, **EXTRA}
ACCURACY: dict[str, Accuracy] = {op: acc for acc, ops in TESTED.values() for op in ops.split()}
GROUP: dict[str, str] = {op: g for g, (_, ops) in TESTED.items() for op in ops.split()}

@dataclass(frozen=True)
class Interval:
    lo: float  # empty: NaN, NaN
    hi: float
    suffix: str | None  # [1, 2]_com, [nai]: no type in the library

# str: a word (true, com), or a "text" or {...} list with its delimiters.
Value: TypeAlias = Interval | float | str

@dataclass(frozen=True)
class Case:
    file: str
    line: int
    op: str
    args: list[Value]
    expected: list[Value]
    signals: list[str]

# A score: the result and, unless it is a pass, why.
Result: TypeAlias = Literal["pass", "too wide", "wrong"]
Score: TypeAlias = tuple[Result, str]
PASS: Score = ("pass", "")

class SuiteError(Exception): pass

SPECIAL: dict[str, tuple[float, float, str | None]] = {
    "empty": (math.nan, math.nan, None),
    "entire": (-math.inf, math.inf, None),
    "nai": (math.nan, math.nan, "nai"),
}

def grammar() -> pp.ParserElement:
    """The ITF1788 file format: testcase blocks of "op args = results [signal names];"."""
    number = pp.Regex(r"[+-]?(?:0x[0-9a-f]*\.?[0-9a-f]*(?:p[+-]?\d+)?|\d+\.?\d*(?:e[+-]?\d+)?"
                      r"|\.\d+(?:e[+-]?\d+)?|inf(?:inity)?\b|nan\b)", flags=re.I)
    number.set_parse_action(lambda t: float.fromhex(t[0]) if "x" in t[0].lower() else float(t[0]))
    special = pp.one_of(list(SPECIAL), caseless=True, as_keyword=True)
    suffix = pp.Suppress("_").leave_whitespace() + pp.Word(pp.alphas)("suffix").leave_whitespace()
    interval = (pp.Suppress("[") + pp.Group(pp.Optional(special | pp.DelimitedList(number)))("body")
                + pp.Suppress("]") + pp.Optional(suffix))

    @interval.set_parse_action
    def make_interval(t: pp.ParseResults) -> Interval:
        body, suffix = list(t.body) or ["empty"], str(t.suffix).lower()  # "" when absent
        lo, hi, special_suffix = SPECIAL.get(body[0], (body[0], body[-1], None))
        return Interval(lo, hi, suffix or special_suffix)

    name = pp.Word(pp.alphas, pp.alphanums + "_-")
    value = interval | number | pp.QuotedString('"', unquote_results=False) | pp.Regex(r"\{[^}]*\}") | name
    signal = pp.Keyword("signal")
    # The line of a case, taken after pyparsing has skipped space and comments.
    line = pp.Empty().set_parse_action(lambda s, loc, t: pp.lineno(loc, s))
    case = (line("line") + name("op") + pp.Group(pp.ZeroOrMore(value))("args") + pp.Suppress("=")
            + pp.Group(pp.ZeroOrMore(~signal + value))("expected")
            + pp.Group(pp.Optional(pp.Suppress(signal) + pp.OneOrMore(name)))("signals")
            + pp.Suppress(";"))
    testcase = (pp.Suppress(pp.Keyword("testcase") + pp.Word(pp.alphanums + "_.") + "{")
                + pp.ZeroOrMore(pp.Group(case)) + pp.Suppress("}"))
    return pp.ZeroOrMore(testcase).ignore(pp.cpp_style_comment)

GRAMMAR = grammar()

def parse(name: str, text: str) -> list[Case]:
    try: found = GRAMMAR.parse_string(text, parse_all=True)
    except pp.ParseBaseException as e:
        raise SuiteError("%s:%d: %s" % (name, e.lineno, e.msg))
    return [Case(name, c.line, c.op, list(c.args), list(c.expected), list(c.signals)) for c in found]

def encode(a: Value) -> tuple[str, list[str]]:
    """An argument kind and its binary64 bits. Kinds the library has no type for are sent
    as x and come back missing."""
    if isinstance(a, float): return "n", [bits(a)]
    if isinstance(a, Interval) and a.suffix is None: return "i", [bits(a.lo), bits(a.hi)]
    return "x", []

def bits(x: float) -> str: return struct.pack(">d", x).hex()
def unbits(s: str) -> float: return cast(float, struct.unpack(">d", bytes.fromhex(s))[0])

def decode(kind: str, *values: str) -> Value:
    """An adapter result as a suite value."""
    if kind == "i": return Interval(unbits(values[0]), unbits(values[1]), None)
    if kind == "n": return unbits(values[0])
    if kind == "b": return "true" if values[0] == "1" else "false"
    raise SuiteError("adapter printed %s" % " ".join((kind,) + values))

def translate(n: int, case: Case) -> str:
    """One input line for the adapter: id, operation/argument kinds, bits."""
    encoded = [encode(a) for a in case.args]
    kinds = "".join(kind for kind, _ in encoded)
    return " ".join([str(n), "%s/%s" % (case.op, kinds)] + [b for _, bs in encoded for b in bs])

def is_empty(x: Interval) -> bool: return math.isnan(x.lo) and math.isnan(x.hi)

def score(case: Case, got: Value) -> Score:
    if len(case.expected) != 1: return "wrong", "wrong number of results"
    if case.signals:            return "wrong", "does not signal " + ", ".join(case.signals)
    want = case.expected[0]
    if isinstance(want, Interval): return score_interval(want, got, ACCURACY[case.op])
    if isinstance(want, float):    return score_number(want, got, case.op)
    return PASS if got == want else ("wrong", "wrong value")

def score_interval(want: Interval, got: Value, accuracy: Accuracy) -> Score:
    if not isinstance(got, Interval):
        return "wrong", "wrong type of result"
    if is_empty(got):
        return PASS if is_empty(want) else ("wrong", "empty, but the exact result is not")
    if not got.lo <= got.hi or got.lo == math.inf or got.hi == -math.inf:
        return "wrong", "not a valid interval"
    if not is_empty(want) and not (got.lo <= want.lo and want.hi <= got.hi):
        return "wrong", "does not contain the exact result"
    if (got.lo, got.hi) == (want.lo, want.hi) or accuracy == "valid":
        return PASS
    if accuracy == "tight":
        return "too wide", "contains the exact result, but the tightest interval is required"
    return "wrong", "not the exact result"

def score_number(want: float, got: Value, op: str) -> Score:
    if not isinstance(got, float): return "wrong", "wrong type of result"
    if math.isnan(want): return PASS if math.isnan(got) else ("wrong", "a number where NaN is expected")

    if want == 0:  # 6.7.6: inf returns -0, the others +0; one suite case differs
        want = -0.0 if op == "inf" else 0.0
    return PASS if bits(got) == bits(want) else ("wrong", "wrong number")

def show(v: Value) -> str:
    if isinstance(v, str): return v
    if isinstance(v, float): return "%.17g" % v  # all digits, so a bound one ulp off shows
    if v.suffix == "nai": return "[nai]"
    body = "[empty]" if is_empty(v) else "[%s, %s]" % (show(v.lo), show(v.hi))
    return body + ("" if v.suffix is None else "_" + v.suffix)

def expression(c: Case) -> str:
    return "%s(%s) = %s" % (c.op, ", ".join(map(show, c.args)), " ".join(map(show, c.expected)))

def load(cache: pathlib.Path) -> list[Case]:
    """The cases for operations 1788.1 requires, parsed once: the pinned suite never changes,
    so the cache only goes stale when this script does."""
    key = hashlib.sha256(__name__.encode() + pathlib.Path(__file__).read_bytes()).hexdigest()
    parsed = cache / ("cases-%s.pickle" % key[:16])
    if parsed.is_file():
        try: return cast("list[Case]", pickle.loads(parsed.read_bytes()))
        except (EOFError, pickle.UnpicklingError): pass  # truncated
    cases: list[Case] = []
    for name, text in download(cache).items():
        cases += [c for c in parse(name, text) if c.op in ACCURACY]
    unused = ACCURACY.keys() - {c.op for c in cases}
    if unused: raise SuiteError("no cases for " + ", ".join(sorted(unused)))

    for old in cache.glob("cases-*.pickle"): old.unlink()

    parsed.write_bytes(pickle.dumps(cases))
    return cases

def download(cache: pathlib.Path) -> dict[str, str]:
    """The suite's .itl files by name, checked against SUITE_SHA256."""
    suite = cache / ("itf1788-" + COMMIT[:7])
    if not suite.is_dir():
        r = requests.get(URL, timeout=120)
        r.raise_for_status()
        with tarfile.open(fileobj=io.BytesIO(r.content)) as archive:
            data = {pathlib.PurePath(m.name).name: archive.extractfile(m).read()  # type: ignore[union-attr]
                    for m in archive if m.isfile() and m.name.endswith(".itl")}
        suite.mkdir(parents=True)
        for name, content in data.items(): (suite / name).write_bytes(content)

    files: dict[str, str] = {}
    digest = hashlib.sha256()
    for p in sorted(suite.iterdir()):
        content = p.read_bytes()
        digest.update(p.name.encode() + b"\0" + content)
        files[p.name] = content.decode()

    if digest.hexdigest() != SUITE_SHA256:
        raise SuiteError("suite in %s has checksum %s" % (suite, digest.hexdigest()))
    return files

def run(adapter: pathlib.Path, cases: list[Case]) -> tuple[dict[str, str], list[Value | None]]:
    """The adapter's info lines and its result for each case (None: missing)."""
    lines = [translate(n, c) for n, c in enumerate(cases)]
    output = subprocess.run([str(adapter)], input="\n".join(lines) + "\n", stdout=subprocess.PIPE,
                            universal_newlines=True, check=True).stdout.splitlines()
    info: dict[str, str] = {}
    results: dict[int, Value | None] = {}
    for line in output:
        if line.startswith("# "):
            key, value = line[2:].split(" ", 1)
            info[key] = value
            continue
        n, *result = line.split()
        results[int(n)] = None if result == ["missing"] else decode(*result)
    if len(results) != len(cases):
        raise SuiteError("adapter answered %d of %d cases" % (len(results), len(cases)))
    return info, [results[n] for n in range(len(cases))]

def junit(cases: list[Case], results: list[Value | None],
          properties: dict[str, str]) -> jp.JUnitXml:
    """A JUnit report: one suite per group, one test per case. Wrong and too wide results
    are failures (the type says which), missing operations are skipped."""
    tests: dict[str, list[jp.TestCase]] = {g: [] for g in TESTED}
    for c, got in zip(cases, results):
        test = jp.TestCase("%s:%d  %s" % (c.file, c.line, expression(c)), classname=c.op)
        if got is None: test.result = [jp.Skipped("not provided")]
        else:
            result, reason = score(c, got)
            if result != "pass":
                test.result = [jp.Failure("%s; got %s" % (reason, show(got)), result)]
        tests[GROUP[c.op]].append(test)
    xml = jp.JUnitXml("IEEE 1788.1 conformance (ITF1788)")
    for group, group_tests in tests.items():
        suite = jp.TestSuite(group)
        for name, value in properties.items():
            suite.add_property(name, value)
        suite.add_testcases(group_tests)  # counts once; add_testcase recounts every time
        xml.add_testsuite(suite)
    return xml

def is_decorated(c: Case) -> bool:
    return any(isinstance(v, Interval) and v.suffix is not None for v in c.args + c.expected)

class Counts(NamedTuple):
    passed: int
    supported: int
    missing: int
    decorated: int

def count(cases: list[Case], results: list[Value | None], xml: jp.JUnitXml) -> Counts:
    provided = {c.op for c, got in zip(cases, results) if got is not None}
    cases = [c for c in cases if GROUP[c.op] in REQUIRED]
    plain = [c for c in cases if not is_decorated(c)]
    missing = sum(c.op not in provided for c in plain)
    passed = sum(s.tests - s.failures - s.skipped for s in xml if s.name in REQUIRED)
    return Counts(passed, len(plain) - missing, missing, len(cases) - len(plain))

def summary(n: Counts) -> str:
    total = n.supported + n.missing + n.decorated
    def share(k: int, of: int) -> str: return "%.1f %% (%d of %d)" % (100.0 * k / of if of else 0.0, k, of)
    return "IEEE 1788.1: %s pass. Supported functions: %s pass. Missing functions: %s. Decorated intervals: %s." % (
        share(n.passed, total), share(n.passed, n.supported), share(n.missing, total), share(n.decorated, total))

def readme(text: str, n: Counts) -> str:
    """README.md with the current numbers between its ieee1788 markers."""
    numbers = ("of %d cases, %d are for functions the library has, and %d of these pass (%.1f %%); "
               "%d need functions it does not have, and %d need decorated intervals, which it does not support."
               % (n.supported + n.missing + n.decorated, n.supported, n.passed,
                  100.0 * n.passed / n.supported if n.supported else 0.0, n.missing, n.decorated))
    text, found = re.subn("(<!-- ieee1788 -->).*?(<!-- /ieee1788 -->)",
                          lambda m: m[1] + numbers + m[2], text, flags=re.S)
    if found != 1: raise SuiteError("README.md needs one pair of ieee1788 markers")
    return text

def table(xml: jp.JUnitXml) -> str:
    """The counts per group, in Markdown."""
    def cell(n: int, icon: str) -> str: return "%d %s" % (n, icon) if n else ""
    suites = sorted(xml, key=lambda s: (s.name in EXTRA, str(s.name)))
    counts = [(s.name, s.tests - s.failures - s.skipped, s.failures, s.skipped) for s in suites]
    passed, failed, skipped = (sum(c[i] for c in counts if c[0] in REQUIRED) for i in (1, 2, 3))
    lines = ["%d tests were completed with %d passed, %d failed and %d skipped."
             % (passed + failed + skipped, passed, failed, skipped), "",
             "| IEEE 1788.1 (ITF1788) | Passed | Failed | Skipped |", "| :--- | ---: | ---: | ---: |"]
    lines += ["| %s | %s | %s | %s |" % (name, cell(p, "\u2705"), cell(f, "\u274c"), cell(k, "\u26aa"))
              for name, p, f, k in counts]
    lines += ["", "The last row is not counted in the totals: 1788.1, the simplified standard, does not require these "
              "functions. The full 1788-2015 requires `precedes` and `strictPrecedes`, and recommends `rootn`, "
              "`isMember` and `isSingleton`; `pos` is in neither."]
    return "\n".join(lines) + "\n"

def main() -> None:
    p = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    p.add_argument("--adapter", required=True, type=pathlib.Path, help="the built adapter.cpp")
    p.add_argument("--out", required=True, type=pathlib.Path, help="directory for the report")
    p.add_argument("--cache", type=pathlib.Path, help="where the suite is kept (default: OUT/suite)")
    p.add_argument("--build", default="", help="how the adapter was built, for the report")
    o = p.parse_args()
    o.out.mkdir(parents=True, exist_ok=True)

    cases = load(o.cache or o.out / "suite")
    info, results = run(o.adapter, cases)
    git = subprocess.run(["git", "-C", str(HERE), "describe", "--always", "--dirty"],
                         stdout=subprocess.PIPE, universal_newlines=True).stdout.strip()
    info.update(library=git or "unknown", suite="ITF1788 " + COMMIT[:7], build=o.build)
    xml = junit(cases, results, info)
    xml.write(str(o.out / "ieee1788.xml"), pretty=True)
    (o.out / "ieee1788.md").write_text(table(xml), encoding="utf-8")

    n = count(cases, results, xml)
    text = (HERE.parent / "README.md").read_text(encoding="utf-8")
    (o.out / "README.md").write_text(readme(text, n), encoding="utf-8")

    print(summary(n))

if __name__ == "__main__":
    try: main()
    except (SuiteError, subprocess.CalledProcessError, OSError, requests.RequestException) as e:
        sys.exit("itf1788: %s" % e)
