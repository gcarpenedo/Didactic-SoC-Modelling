"""Compare the virtual prototype (VP) with the Questa RTL simulation.

Normally called through make, from the repository root:

  make -C vp ref TEST=hello     run the test on Questa and save the reference
  make -C vp check TEST=hello   run the test on the VP and compare
  make -C vp check              the same, for every saved reference

A reference is the folder vp/ref/<test>/, with:
  program.hex   the image Questa ran; the VP runs this same file
  trace.txt     "pc instruction cycle", one line per executed instruction;
                cycles count from the first instruction at 0x01000080
  uart.txt      bytes received by the testbench on the UART wire
  exit_code.txt value written to the end-of-test register

Standard library only, Python 3.9 or later.
"""

import argparse
import re
import shutil
import subprocess
import sys
from collections import Counter
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
REF_DIR = ROOT / "vp" / "ref"
CHECK_DIR = ROOT / "build" / "vp" / "check"
OBJ_DIR = ROOT / "build" / "vp" / "obj"

IMEM_BASE = 0x01000000
FIRST_PC = "01000080"
TRACE_NAME = "trace_core_00000000.log"
END_WRITE = re.compile(r"PA:0x01020380 store:0x([0-9a-f]{8})")
VP_EXIT = re.compile(rb"\[EndOfTest\] Exit code: (\d+)")


class CompareError(Exception):
    """A problem to show to the user without a traceback."""


def read_trace(path):
    """Read an Ibex trace from the first program instruction.

    Returns (rows, exit_code). rows is a list of (pc, instruction, cycle).
    The RTL trace also holds the boot loop and the debug ROM before the program,
    and garbage after the end-of-test write: both are dropped. The VP stops at
    that write, before the tracer prints it, so there exit_code is None.
    """
    rows, first_cycle = [], None
    with open(path, encoding="ascii", errors="replace") as file:
        for line in file:
            fields = line.split(None, 4)
            if len(fields) < 4 or not fields[1].isdigit():
                continue  # header
            cycle, pc, insn = int(fields[1]), fields[2], fields[3]
            if first_cycle is None:
                if pc != FIRST_PC:
                    continue
                first_cycle = cycle
            end = END_WRITE.search(line)
            if end:
                return rows, int(end.group(1), 16) & 0x7FFFFFFF
            rows.append((pc, insn, cycle - first_cycle))
    return rows, None


def read_uart(path):
    """UART bytes. Questa on Windows may write a newline as CR LF."""
    return path.read_bytes().replace(b"\r\n", b"\n") if path.exists() else b""


def check_trace_matches_hex(rows, hex_path):
    """Make sure that the trace comes from this program and not from another."""
    image = b"".join(int(w, 16).to_bytes(4, "little") for w in hex_path.read_text().split())
    for pc, insn, _ in rows:
        offset = int(pc, 16) - IMEM_BASE
        size = len(insn) // 2
        if int.from_bytes(image[offset:offset + size], "little") != int(insn, 16):
            raise CompareError(f"the trace is not from {hex_path.name}: at {pc} it has {insn}")


def save(args):
    """Turn the output of a Questa run into a reference."""
    hex_path = ROOT / "build" / "sw" / f"{args.test}.hex"
    for path in (args.trace, args.uart, hex_path):
        if not path.exists():
            raise CompareError(f"missing file: {path}")

    rows, exit_code = read_trace(args.trace)
    if exit_code is None:
        raise CompareError(f"{args.trace} has no end-of-test write: the RTL run did not finish")
    check_trace_matches_hex(rows, hex_path)

    folder = REF_DIR / args.test
    folder.mkdir(parents=True, exist_ok=True)
    shutil.copyfile(hex_path, folder / "program.hex")
    with open(folder / "trace.txt", "w", newline="\n") as file:
        file.writelines(f"{pc} {insn} {cycle}\n" for pc, insn, cycle in rows)
    (folder / "uart.txt").write_bytes(read_uart(args.uart))
    (folder / "exit_code.txt").write_bytes(b"%d\n" % exit_code)
    print(f"saved {folder.relative_to(ROOT)}: {len(rows)} instructions, exit code {exit_code}")


def read_reference(folder):
    rows = []
    for line in (folder / "trace.txt").read_text().splitlines():
        pc, insn, cycle = line.split()
        rows.append((pc, insn, int(cycle)))
    return rows, (folder / "uart.txt").read_bytes(), int((folder / "exit_code.txt").read_text())


def run_vp(test, timeout):
    """Run the VP on the reference image, in its own folder."""
    exe = next((p for p in (OBJ_DIR / "didactic_vp.exe", OBJ_DIR / "didactic_vp") if p.exists()), None)
    if exe is None:
        raise CompareError("the VP is not built: run make -C vp")
    folder = CHECK_DIR / test
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    with open(folder / "stdout.txt", "wb") as out:
        try:
            subprocess.run([str(exe), str(REF_DIR / test / "program.hex")], cwd=folder,
                           stdout=out, stderr=subprocess.STDOUT, timeout=timeout)
        except subprocess.TimeoutExpired:
            raise CompareError(f"{test}: the VP did not finish in {timeout} s") from None

    if not (folder / TRACE_NAME).exists():
        raise CompareError(f"{test}: the VP wrote no trace, see {folder / 'stdout.txt'}")
    rows, _ = read_trace(folder / TRACE_NAME)
    match = VP_EXIT.search((folder / "stdout.txt").read_bytes())
    return rows, read_uart(folder / "uart.log"), int(match.group(1)) if match else None


def durations(rows):
    """Cycles between each instruction and the previous one."""
    return [b[2] - a[2] for a, b in zip(rows, rows[1:])]


def check_one(test, timeout):
    """Compare one test. Returns True if everything is identical."""
    rtl, rtl_uart, rtl_exit = read_reference(REF_DIR / test)
    vp, vp_uart, vp_exit = run_vp(test, timeout)
    problems = []

    if vp_exit is None:
        problems.append(f"exit code: RTL {rtl_exit}, the VP never reached the end of the test")
    elif vp_exit != rtl_exit:
        problems.append(f"exit code: RTL {rtl_exit}, VP {vp_exit}")
    if vp_uart != rtl_uart:
        problems.append(f"UART: RTL {rtl_uart[:60]!r}, VP {vp_uart[:60]!r}")

    # Same instructions, in the same order?
    same = next((i for i, (a, b) in enumerate(zip(rtl, vp)) if a[:2] != b[:2]), min(len(rtl), len(vp)))
    if same < max(len(rtl), len(vp)):
        def describe(rows):
            return f"{rows[same][0]} ({rows[same][1]})" if same < len(rows) else "nothing, trace ended"
        after = f" after {rtl[same - 1][0]}" if same else ""
        problems.append(f"program flow: instruction number {same}{after}: "
                        f"RTL {describe(rtl)}, VP {describe(vp)}")

    # Same timing? Only where both executed the same instructions. An extra cycle
    # moves everything after it, so look at each step and not at absolute cycles.
    slips = [(rtl[i + 1][0], b - a)
             for i, (a, b) in enumerate(zip(durations(rtl[:same]), durations(vp[:same]))) if a != b]
    rtl_total = rtl[same - 1][2] if same else 0
    vp_total = vp[same - 1][2] if same else 0
    if slips:
        error = 100 * (vp_total - rtl_total) / rtl_total
        problems.append(f"timing: RTL {rtl_total} cycles, VP {vp_total} ({error:+.2f}%); "
                        f"{len(slips)} steps of {same} differ, the first at {slips[0][0]} ({slips[0][1]:+d})")
        cost = Counter()
        for pc, slip in slips:
            cost[pc] += slip
        worst = sorted(cost.items(), key=lambda item: -abs(item[1]))[:5]
        problems.append("        cycles gained or lost by PC: " + ", ".join(f"{pc} {c:+d}" for pc, c in worst))

    print(f"{'DIFF' if problems else 'OK':4}  {test:16} {same} instructions, {rtl_total} RTL cycles, "
          f"{len(rtl_uart)} UART bytes, exit code {rtl_exit}")
    for problem in problems:
        print(f"      {problem}")
    return not problems


def check(args):
    saved = sorted(p.parent.name for p in REF_DIR.glob("*/trace.txt"))
    tests = args.tests or saved
    if not tests:
        raise CompareError("no references yet: run make -C vp ref TEST=<name>")
    for test in tests:
        if test not in saved:
            raise CompareError(f"no reference for {test}: run make -C vp ref TEST={test}")
    results = [check_one(test, args.timeout) for test in tests]
    print(f"{sum(results)} of {len(results)} tests identical to the RTL")
    return 0 if all(results) else 1


def main():
    parser = argparse.ArgumentParser(description="Compare the VP with the Questa RTL simulation.")
    commands = parser.add_subparsers(dest="command", required=True)

    p = commands.add_parser("save", help="save the last Questa run as reference")
    p.add_argument("test")
    p.add_argument("--trace", type=Path, default=ROOT / "sim" / TRACE_NAME)
    p.add_argument("--uart", type=Path, default=ROOT / "sim" / "stdout" / "uart")
    p.set_defaults(function=save)

    p = commands.add_parser("check", help="run the VP and compare it with the references")
    p.add_argument("tests", nargs="*", help="default: all the saved references")
    p.add_argument("--timeout", type=int, default=600, help="seconds for each VP run")
    p.set_defaults(function=check)

    args = parser.parse_args()
    try:
        return args.function(args) or 0
    except CompareError as error:
        print(f"error: {error}", file=sys.stderr)
        return 2


if __name__ == "__main__":
    sys.exit(main())
