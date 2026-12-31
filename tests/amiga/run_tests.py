"""Run the test files on emulated Amigas: run_tests.py <test program>..."""

import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import emulator

# The tests of files run on each kind of disk an Amiga has.
DISKS = {"SYS:": "", "RAM:": "SYS:prepare RAM:\n", "DF0:": "SYS:prepare DF0: format\n"}


def script_for(tests):
    script = ""
    for disk, prepare in DISKS.items():
        script += prepare
        for test in tests:
            if disk == "SYS:" or test in ("test_files", "test_disks"):
                script += f"cd {disk}\nSYS:{test} >SYS:{test}-{disk[:-1]}.txt\n"
    return script


def run_on(job):
    machine, programs = job
    tests = [p.name for p in programs]
    files = {p.name: p for p in programs} | {"prepare": programs[0].parent / "prepare", "build/empty": "/dev/null"}
    # Some tests hold files of 600 KB, more than a plain machine has room for.
    drive = emulator.run(machine, tests[0], files, script_for(tests), seconds=60, options="--fast_memory=8192")
    if not drive:
        return False, f"{machine}: {' '.join(tests)} did not finish\n"
    results = sorted(drive.glob("test_*.txt"))
    texts = [emulator.output(drive, r.name) for r in results]
    ok = all(t.rstrip().endswith(" 0 failed") for t in texts) and len(texts) >= len(tests)
    return ok, "".join(f"{machine} {r.stem}: {t}" for r, t in zip(results, texts))


def main():
    programs = [Path(p) for p in sys.argv[1:]]
    # One test per boot: they finish sooner side by side.
    jobs = [(machine, [p]) for machine in emulator.MACHINES for p in programs]
    with ThreadPoolExecutor(8) as pool:
        results = list(pool.map(run_on, jobs))
    print("".join(text for _, text in results), end="")
    sys.exit(not all(ok for ok, _ in results))


main()
