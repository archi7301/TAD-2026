import csv
from pathlib import Path
import re
import subprocess
import sys
import tempfile


ROOT = Path(__file__).resolve().parent
ERROR = re.compile(r"^\u041e\u0448\u0438\u0431\u043a\u0430 (\d+): (.*?)(?:, \u0441\u0442\u0440\u043e\u043a\u0430 (\d+), \u043f\u043e\u0437\u0438\u0446\u0438\u044f (\d+))?$", re.M)
TIMEOUT = 8


def main_body(body):
    return "ritual main() = open\n    " + body + "\nclose\n"


def run_case(exe, results, name, source, code=None, output=None,
             stdin="", tbc=False, logged=True, args=None, location=None):
    folder = results / name
    folder.mkdir()
    input_file = folder / "test.tad"
    source_bytes = source.encode("utf-8")
    input_file.write_bytes(source_bytes)
    (folder / "stdin.txt").write_bytes(stdin.encode("ascii"))
    if args is None:
        args = ["-in:test.tad", "-log:test.log", "-out:test.tbc", "-run"]

    stdout = ""
    stderr = ""
    try:
        process = subprocess.run(
            [str(exe), *args], cwd=folder, input=stdin,
            encoding="utf-8", errors="replace", capture_output=True,
            timeout=TIMEOUT,
        )
        stdout, stderr = process.stdout, process.stderr
        status = process.returncode
    except subprocess.TimeoutExpired as error:
        stdout = (error.stdout or b"").decode("utf-8", errors="replace")
        stderr = (error.stderr or b"").decode("utf-8", errors="replace")
        status = "TIMEOUT"
    except OSError as error:
        status = "LAUNCH FAILED"
        stderr = str(error)

    (folder / "stdout.txt").write_text(stdout, encoding="utf-8")
    (folder / "stderr.txt").write_text(stderr, encoding="utf-8")
    logfile = folder / "test.log"
    log = logfile.read_text(encoding="utf-8", errors="replace") if logfile.exists() else ""
    diagnostics = ERROR.findall(stdout)
    actual = [int(item[0]) for item in diagnostics]

    expected = code if isinstance(code, list) else ([] if code is None else [code])
    checks = [
        (status == (0 if code is None else 1), f"exit={status}"),
        (not stderr, "stderr is not empty"),
        (actual == expected, f"diagnostics={actual}"),
        (input_file.is_file() and input_file.read_bytes() == source_bytes, "source file changed"),
        (logfile.exists() == logged, "unexpected log presence"),
        (not logged or ERROR.findall(log) == diagnostics, "log diagnostics differ"),
    ]
    if location is not None:
        checks.append((bool(diagnostics) and diagnostics[0][2:] == location,
                       "diagnostic location differs"))
    bytecode = folder / "test.tbc"
    if tbc:
        checks.append((has_valid_header(bytecode), "invalid or absent TBC1 file"))
    else:
        checks.append((not bytecode.exists(), "unexpected bytecode file"))

    if isinstance(output, str):
        checks.append((stdout == output, "output differs"))
    elif output is not None:
        checks.append((output(stdout), "output differs"))

    problems = [message for ok, message in checks if not ok]
    passed = not problems
    detail = "; ".join(problems)
    print(f"{'PASS' if passed else 'FAIL'} {name}" + (f"  {detail}" if detail else ""))
    fields = tuple(" | ".join(values) for values in zip(*diagnostics))
    if not fields:
        fields = ("", "", "", "")
    return (name, "PASS" if passed else "FAIL", status,
            " | ".join(map(str, expected)), *fields, detail)


def has_valid_header(path):
    if not path.exists():
        return False
    data = path.read_bytes()
    if len(data) < 16 or data[:4] != b"TBC1":
        return False
    entry = int.from_bytes(data[4:8], "little")
    strings = int.from_bytes(data[8:12], "little")
    code = int.from_bytes(data[12:16], "little")
    return entry < code and len(data) == 16 + strings + code


def demo_output(n, flag):
    def check(stdout):
        lines = stdout.splitlines()
        normal = [
            "Enter octet and truth (for example 7 yes):", "Input:", str(n), flag,
            "Expressions:", "23", "yes" if n % 2 == 0 else "no",
            str(min((n * 2) % 256, 10)), str((n - 1) % 256),
            "1" if flag == "yes" else "0", "0", "yes", "no",
            "Loop:", "0", "1", "4", "Lore (day, month, hour, minute):",
        ]
        if lines[:-4] != normal:
            return False
        return all(value.isascii() and value.isdecimal() and lo <= int(value) <= hi
                   for value, (lo, hi) in zip(lines[-4:], [(1, 31), (1, 12), (0, 23), (0, 59)]))
    return check


def cases():
    simple = main_body("chant 0;")
    demo = (ROOT / "demo.tad").read_text(encoding="ascii")
    for n, flag in [(7, "yes"), (0, "no"), (255, "yes")]:
        yield f"demo_{n}_{flag}", demo, dict(output=demo_output(n, flag),
                                           stdin=f"{n} {flag}\n", tbc=True)

    compile_args = ["-in:test.tad", "-log:test.log", "-out:test.tbc"]
    yield "compile_only", main_body("flux n: octet <- 0; listen n;"), dict(
        args=compile_args, tbc=True, output=lambda stdout: "LENTA_END" in stdout)
    yield "default_paths", simple, dict(args=["-in:test.tad", "-run"], output="0\n", tbc=True)

    limits = main_body(
        "rune abcdefghijklmnop: octet <- 255; "
        "chant abcdefghijklmnop; chant ''; chant '" + "x" * 255 + "'; "
        "chant 2 + 3 * 4; chant (2 + 3) * 4; chant 9 - 3 - 1; "
        "chant ~~255; chant 5 - 10; chant 255 * 2; chant (yes == no);")
    yield "limits_and_order", limits, dict(
        output="255\n\n" + "x" * 255 + "\n14\n20\n5\n255\n251\n254\nno\n", tbc=True)

    loops = main_body(
        "flux i: octet <- 0; cycle flux j: octet <- 0; "
        "cycle chant i * 10 + j; j <- j + 1; until j == 2; "
        "i <- i + 1; until i == 2; rune last: octet <- 99; chant last;")
    yield "nested_loops", loops, dict(output="0\n1\n10\n11\n99\n", tbc=True)

    spin = "spell spin(n: octet) -> octet = spin(n);\n"
    yield "lazy_branches", spin + main_body(
        "chant when yes then 11 else spin(0); chant when no then spin(0) else 22;"), dict(
        output="11\n22\n", tbc=True)
    yield "recursive_function", (
        "spell fact(n: octet) -> octet = when n == 0 then 1 else n * fact(n - 1);\n"
        "ritual label() = open chant 'fact:'; close\n"
        + main_body("label(); chant fact(5); chant fact(0);")), dict(output="fact:\n120\n1\n", tbc=True)

    input_octet = main_body("flux n: octet <- 0; listen n; chant n;")
    input_truth = main_body("flux flag: truth <- no; listen flag; chant flag;")
    for name, value in [("octet_big", "256"), ("octet_negative", "-1"),
                        ("octet_text", "abc"), ("octet_fraction", "1.5"), ("eof", "")]:
        yield "vm_405_" + name, input_octet, dict(code=405, stdin=value, tbc=True)
    yield "vm_405_truth", input_truth, dict(code=405, stdin="true\n", tbc=True)
    yield "vm_402_stack", spin + main_body("chant spin(0);"), dict(code=402, tbc=True)

    for code, args, logged in [
        (1, [], False),
        (2, ["-in:missing.tad", "-log:test.log"], True),
        (3, ["-in:test.tad", "-log:missing/test.log"], False),
        (4, ["-in:test.tad", "-out:missing/test.tbc", "-log:test.log", "-run"], True),
        (5, ["-unknown"], False),
        (6, ["-in:" + "a" * 260], False),
        (7, ["-in:test.tad", "-out:test.tad"], False),
    ]:
        yield f"system_{code:03}", simple, dict(code=code, args=args, logged=logged)

    fun = "spell twice(n: octet) -> octet = n + n;\n"
    proc = "ritual show(n: octet) = open chant n; close\n"
    errors = {
        100: main_body("chant @;"),
        101: main_body("chant 'missing;"),
        102: main_body("chant 01;"),
        103: main_body("flux abcdefghijklmnopq: octet <- 0;"),
        104: main_body("chant '" + "x" * 256 + "';"),
        200: "chant 0;\n" + simple,
        201: fun.replace("twice", "") + simple,
        202: simple.replace("main", ""),
        203: fun.replace("n: octet", "n octet") + simple,
        204: main_body("chant 1 + ;"),
        205: main_body("flux n octet <- 0;"),
        206: main_body("cycle until yes;"),
        207: main_body("chant when yes 1 else 0;"),
        208: fun + main_body("chant twice(1,, 2);"),
        300: simple.replace("main", "entry"),
        301: simple + simple,
        302: main_body("flux n: octet <- 0; flux n: octet <- 1;"),
        303: main_body("cycle rune sq: octet <- 1; until sq == 1;"),
        304: main_body("show(1);") + proc,
        305: main_body("chant day();"),
        306: "summon lore;\n" + main_body("rune day: octet <- 0;"),
        307: main_body("chant yes + 1;"),
        308: main_body("flux n: octet <- yes;"),
        309: fun + main_body("chant twice(1, 2);"),
        310: fun.replace("-> octet", "-> truth") + simple,
        311: main_body("rune n: octet <- 0; n <- 1;"),
        312: main_body("cycle chant 1; until 1;"),
        313: main_body("chant when yes then 0 else no;"),
        314: proc + main_body("chant show(1);"),
        315: main_body("chant 256;"),
        316: fun + main_body("chant yes ~> twice;"),
        317: main_body("main();"),
    }
    locations = {
        100: "2:11", 101: "2:11", 102: "2:11", 103: "2:10", 104: "2:11",
        200: "1:1", 201: "1:7", 202: "1:8", 203: "1:15", 204: "2:15",
        205: "2:12", 206: "2:11", 207: "2:20", 208: "3:19",
        301: "4:8", 302: "2:30", 303: "2:38", 304: "2:5", 305: "2:11",
        306: "3:10", 307: "2:15", 308: "2:22", 309: "3:11", 310: "1:34",
        311: "2:25", 312: "2:20", 313: "2:27", 314: "3:11", 315: "2:11",
        316: "3:18", 317: "2:5",
    }
    for code, source in errors.items():
        location = tuple(locations[code].split(":")) if code in locations else ("", "")
        yield f"source_{code}", source, dict(code=code, location=location)

    yield "source_empty", "", dict(code=200)
    yield "source_truncated", "ritual main() = open cycle chant 1;", dict(code=206)
    yield "source_utf8_bom", "\ufeff" + simple, dict(code=[100, 100, 100])
    yield "source_several_errors", main_body("chant miss; chant 256; flux n: truth <- 0;"), dict(
        code=[303, 315, 308])

    nested = "(" * 128 + "1" + ")" * 128
    yield "long_expression", main_body("chant " + " + ".join([nested] + ["1"] * 300) + ";"), dict(
        output="45\n", tbc=True)



def main():
    if len(sys.argv) != 2:
        print("Usage: python test_tad.py path-to-exe")
        return 2
    exe = Path(sys.argv[1]).resolve()
    if not exe.is_file():
        print(f"EXE not found: {exe}")
        return 2

    output = ROOT / "test-results"
    output.mkdir(exist_ok=True)
    results = Path(tempfile.mkdtemp(prefix="run-", dir=output))
    rows = [run_case(exe, results, name, source, **options)
            for name, source, options in cases()]
    with (results / "summary.tsv").open("w", encoding="utf-8-sig", newline="") as file:
        writer = csv.writer(file, delimiter="\t")
        writer.writerow(["test", "result", "exit", "expected", "actual",
                         "message", "line", "position", "details"])
        writer.writerows(rows)

    passed = sum(row[1] == "PASS" for row in rows)
    print(f"\n{passed}/{len(rows)} passed. Results: {results}")
    return 0 if passed == len(rows) else 1


if __name__ == "__main__":
    sys.exit(main())
