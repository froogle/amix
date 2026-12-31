"""Run the test files on emulated Amigas: run_tests.py <test program>..."""

import sys
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

import emulator

# Each kind of disk an Amiga has, and what makes it ready.
DISKS = {"SYS:": "", "RAM:": "SYS:prepare RAM:\n", "DF0:": "SYS:prepare DF0: format\n"}
# The tests that care which disk they run on. The others use the hard drive.
# test_typed makes and deletes files over 2,000 times, and test_completion and
# test_picker many. The hard drive is a folder of this machine, and the emulator hung on that in 5 runs of 30; on the
# RAM disk in none of 30.
DISKS_FOR = {"test_files": list(DISKS), "test_disks": ["DF0:"], "test_typed": ["RAM:"], "test_completion": ["RAM:"], "test_picker": ["RAM:"]}
SLOWEST_FIRST = ["test_highlight", "test_changing", "test_files", "test_screen"]
CLIPBOARD = "SYS:prepare assign DEVS DF1:Devs\nSYS:prepare assign CLIPS RAM:\n"


def run_on(job):
    machine, program, disk = job
    test = program.name
    uses_clipboard = test == "test_mouse"
    files = {test: program, "prepare": program.parent / "prepare", "helper": program.parent / "helper", "build/empty": "/dev/null"}
    script = (CLIPBOARD if uses_clipboard else "") + DISKS[disk] + f"cd {disk}\nSYS:{test} >SYS:said.txt\n"
    name = f"{test}-{disk[:-1]}"
    # Some tests hold files of 600 KB, more than a plain machine has room for.
    # Nothing here measures time, so the emulator needn't get it exactly right,
    # nor draw most frames. The window tests need both: skipping frames also
    # makes the time wrong.
    drive = emulator.run(machine, name, files, script, seconds=90, options="--fast_memory=8192 --accuracy=-1 --uae_gfx_framerate=20", workbench=uses_clipboard)
    if not drive:
        return False, f"{machine} {name}: did not finish\n"
    said = emulator.output(drive, "said.txt")
    return " checks, 0 failed" in said, f"{machine} {name}: {said}"


def main():
    programs = sorted((Path(p) for p in sys.argv[1:]), key=lambda p: p.name not in SLOWEST_FIRST)
    jobs = [(machine, p, disk) for p in programs for machine in emulator.MACHINES for disk in DISKS_FOR.get(p.name, ["SYS:"])]
    with ThreadPoolExecutor(7) as pool:
        results = list(pool.map(run_on, jobs))
    print("".join(text for _, text in results), end="")
    sys.exit(not all(ok for ok, _ in results))


main()
