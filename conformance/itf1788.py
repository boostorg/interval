#!/usr/bin/env python3
"""IEEE 1788.1-2017 conformance report for Boost.Interval, from the ITF1788 suite.

Usage: itf1788.py <built adapter.cpp> <directory of the .itl files> <directory for the report>
Writes a JUnit report, ieee1788.xml, and its counts per group, ieee1788.md.
A low pass rate is not an error; a suite or adapter that cannot be read or run is.

Distributed under the Boost Software License, Version 1.0.
"""
from __future__ import annotations

import pathlib, re, subprocess, sys
from collections.abc import Iterator
from functools import singledispatch
from math import copysign, inf, isnan
from typing import Any, TypeAlias

import junitparser as jp
import pandas as pd

# Operations 1788.1 requires. "tight": the result shall be tightest (6.5.2, 6.7.3) or exact.
# "valid": it must only contain the exact result (6.4).
REQUIRED: dict[str, tuple[str, str]] = {
    "Basic (4.1)": ("tight", "neg add sub mul div recip sqr sqrt fma"),
    "Power (4.1)": ("valid", "pown pow exp exp2 exp10 log log2 log10"),
    "Trigonometric, hyperbolic (4.1)": ("valid",
        "sin cos tan asin acos atan atan2 sinh cosh tanh asinh acosh atanh"),
    "Integer (4.1)": ("tight", "sign ceil floor trunc roundTiesToEven roundTiesToAway"),
    "Absmax (4.1)": ("tight", "abs min max"),
    "Cancellative (6.7.3)": ("tight", "cancelMinus cancelPlus"),
    "Set (6.7.4)": ("valid", "intersection convexHull"),
    "Constructors (6.7.5)": ("tight",
        "b-numsToInterval d-numsToInterval b-textToInterval d-textToInterval"),
    "Numeric (6.7.6)": ("tight", "inf sup mid rad wid mag mig"),
    "Boolean (6.7.7)": ("tight", "isEmpty isEntire isNaI equal subset interior disjoint"),
    "Decoration (6.7.8)": ("tight", "newDec intervalPart decorationPart setDec"),
}
# Not required by 1788.1 (Annex A), but in the library: tested, not counted in the totals.
# The suite's other operations are ignored.
EXTRA = "Not required by 1788.1"
TESTED = {**REQUIRED, EXTRA: ("tight", "pos rootn isMember isSingleton precedes strictPrecedes")}
GROUP = {op: g for g, (_, ops) in TESTED.items() for op in ops.split()}

NOTE = """
Run: the library has the function, and the case has no decorated interval. Contains: the result contains the exact one.
Tight: it is also the smallest such interval, which 1788.1 requires only for Basic, Integer, Absmax and Cancellative.
A number or a boolean counts in both columns if it is correct.

1788.1, the simplified standard, does not require the functions of the last row. The full 1788-2015 requires
`precedes` and `strictPrecedes`, and recommends `rootn`, `isMember` and `isSingleton`; `pos` is in neither.
"""

# An interval (empty: NaN, NaN), a number or a boolean; None: no type in the library.
Value: TypeAlias = "tuple[float, float] | float | bool | None"
Score: TypeAlias = "tuple[bool, bool]"  # contains the exact result, is the tightest

# The ITF1788 file format: testcase blocks of "op args = results [signal name];".
IGNORED = re.compile(r"\s+|//[^\n]*|/\*[\s\S]*?\*/|testcase\s+\S+\s*\{|\}")
VALUE = r'"[^"]*"|\{[^{}]*\}|\[[^\]]*\](?:_\w+)?|[\w.+-]+'
CASE = re.compile(r"(?P<op>[\w-]+)(?P<args>(?:\s+(?:%s))*)\s*=(?P<expected>(?:\s*(?:%s))+?)"
                  r"(?P<signal>\s+signal\s+\w+)?\s*;" % (VALUE, VALUE))

def number(s: str) -> float: return float.fromhex(s) if "0x" in s.lower() else float(s)

def value(s: str) -> Value:
    if s in ("true", "false"): return s == "true"
    if re.match(r'["{]|\[nai|\[.*\]_|(?!inf|nan)[a-z]', s, re.I): return None
    if s[0] != "[": return number(s)
    body = s[1:-1].replace("entire", "-inf, inf").replace("empty", "").strip() or "nan"
    bounds = [number(b) for b in body.split(",")]
    return bounds[0], bounds[-1]

def parse(path: pathlib.Path) -> Iterator[dict[str, Any]]:
    text, pos = path.read_text(encoding="utf-8"), 0
    while pos < len(text):
        m = IGNORED.match(text, pos) or CASE.match(text, pos)
        where = "%s:%d" % (path.name, text.count("\n", 0, pos) + 1)
        if not m: sys.exit("itf1788: %s: not a test" % where)
        pos = m.end()
        if m.re is CASE and m["op"] in GROUP:
            args, expected = ([value(v) for v in re.findall(VALUE, m[k])] for k in ("args", "expected"))
            yield dict(name="%s  %s" % (where, m[0]), op=m["op"], group=GROUP[m["op"]],
                       args=args, expected=expected, signal=m["signal"])

def translate(op: str, args: list[Value]) -> str:
    """One input line for the adapter."""
    intervals = [a for a in args if isinstance(a, tuple)] + [(0.0, 0.0)] * 2
    numbers = [a for a in args if isinstance(a, float)] + [0.0] * 2
    return " ".join(map(str, (op, *intervals[0], *intervals[1], *numbers[:2])))

@singledispatch
def score(want: Value, got: Any, op: str) -> Score: return got == want, got == want

@score.register
def score_number(want: float, got: Any, op: str) -> Score:
    if want == 0: want = -0.0 if op == "inf" else 0.0  # 6.7.6; one suite case differs
    correct = isnan(got) if isnan(want) else (got, copysign(1, got)) == (want, copysign(1, want))
    return correct, correct

@score.register
def score_interval(want: tuple, got: Any, op: str) -> Score:
    if isnan(want[0]): return isnan(got[0]) or -inf < got[1] >= got[0] < inf, isnan(got[0])
    return got[0] <= want[0] and want[1] <= got[1], got == want

def score_case(c: Any) -> Score:
    if not c.run or c.signal: return False, False
    want, got = c.expected[0], value(c.got)
    return score(want, got, c.op) if type(got) is type(want) else (False, False)

def junit(cases: pd.DataFrame) -> jp.JUnitXml:
    """One suite per group, one test per case. A result 1788.1 does not allow is a failure,
    a case the library cannot run is skipped."""
    def test(c: Any) -> jp.TestCase:
        t = jp.TestCase(c.name, classname=c.op)
        if not c.run: t.result = [jp.Skipped()]
        elif not (c.tight or c.contains and TESTED[c.group][0] == "valid"):
            t.result = [jp.Failure("%s; got %s" % ("not tight" if c.contains else "wrong", c.got))]
        return t
    xml = jp.JUnitXml("IEEE 1788.1 conformance (ITF1788)")
    for group, group_cases in cases.groupby("group", sort=False):
        suite = jp.TestSuite(group)
        suite.add_testcases([test(c) for c in group_cases.itertuples()])
        xml.add_testsuite(suite)
    return xml

def table(cases: pd.DataFrame) -> str:
    """The counts per group, in Markdown; the last line is the sentence for README.md."""
    counts = cases.assign(cases=1).groupby("group")[["cases", "run", "contains", "tight"]].sum()
    total = counts.drop(EXTRA).sum()
    counts = pd.concat([counts.loc[list(REQUIRED)], total.to_frame("**Total**").T, counts.loc[[EXTRA]]])
    return "%s\n%s\n%s\n" % (
        counts.rename_axis("IEEE 1788.1 (ITF1788)").rename(columns=str.capitalize).to_markdown(), NOTE,
        "of %d cases, the library can run %d; %d of these results contain the exact result and "
        "%d are also the tightest." % tuple(total))

def main(adapter: str, suite: str, out: str) -> None:
    cases = pd.DataFrame(c for p in sorted(pathlib.Path(suite).glob("*.itl")) for c in parse(p))
    unused = GROUP.keys() - set(cases.get("op", ()))
    if unused: sys.exit("itf1788: no cases for " + ", ".join(sorted(unused)))

    lines = "\n".join(map(translate, cases.op, cases.args))
    cases["got"] = subprocess.run([adapter], input=lines, stdout=subprocess.PIPE, text=True, check=True).stdout.splitlines()
    cases["run"] = [c.got != "missing" and None not in c.args + c.expected for c in cases.itertuples()]
    cases[["contains", "tight"]] = [score_case(c) for c in cases.itertuples()]

    junit(cases).write(str(pathlib.Path(out, "ieee1788.xml")), pretty=True)
    pathlib.Path(out, "ieee1788.md").write_text(table(cases), encoding="utf-8")

if __name__ == "__main__": main(*sys.argv[1:])
