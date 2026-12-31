"""Unpack dist/amix.lha and install it on emulated Amigas, by typing what
README.md says, and then use what was installed.
"""

import os
import re
import sys
from concurrent.futures import ThreadPoolExecutor

import emulator

BUILD = emulator.ROOT / "build/amiga"
PACKAGE = emulator.ROOT / "package"
LHA = os.environ.get("AMIX_LHA", emulator.AMIGA / "Tools/lha.run")
README_LINES = re.search(r"```\n(lha x .*?)```", (emulator.ROOT / "README.md").read_text(), re.S)[1]
OWN_SETTINGS = 'theme = "amix-light"'
OLD_AMIX = "an old amix"

# What the Startup-Sequence of a Workbench does, as far as it matters here.
# Its programs are copied, so that C: can be written to.
WORKBENCH = """DF1:C/MakeDir SYS:C SYS:Prefs SYS:Prefs/Env-Archive SYS:Locale SYS:Locale/Help
DF1:C/Copy DF1:C SYS:C QUIET
DF1:C/Assign C: SYS:C
Assign LIBS: DF1:Libs
MakeDir RAM:T
Assign T: RAM:T
Assign ENV: RAM:T
"""
ASSIGNS = """Assign LOCALE: SYS:Locale
Assign HELP: LOCALE:Help DEFER
"""
UNPACK_LHA = "MakeDir SYS:lha\ncd SYS:lha\nSYS:lha.run >NIL:\nCopy lha_68k C:lha\ncd SYS:\n"
# For the cases that aren't about unpacking: the drawer is already there.
IN_DRAWER = "cd SYS:amix\nExecute Install-amix\n"


class Result:
    def __init__(self, drive):
        self.drive = drive
        self.typed = emulator.output(drive, "typed.txt")
        self.out = emulator.output(drive, "out.txt")

    def holds(self, name, path):
        """Whether the file on the Amiga is the same as this one here."""
        there = self.drive / name
        return there.exists() and there.read_bytes() == path.read_bytes()


CASES = []


def case(typed, before="", drive="", after="", machines=list(emulator.MACHINES)):
    def add(check):
        CASES.extend((machine, check, typed, before, drive, after) for machine in machines)
        return check

    return add


# The second time there are settings of the user's own, and amix is running.
@case(
    README_LINES + f"Copy ENVARC:amix/config.toml SYS:first.toml\nEcho >ENVARC:amix/config.toml \"{OWN_SETTINGS.replace(chr(34), '*' + chr(34))}\"\n"
    + "Run >NIL: C:amix\nWait 3\nExecute Install-amix\n",
    before=UNPACK_LHA + ASSIGNS,
    drive="close\ngone\nstart C:amix SYS:a.c\nshow\ncolors\nkeys :config-open<ret>\nshow\nkeys :config-reload<ret>\nshow",
)
def as_the_readme_says(result):
    assert result.typed.count("amix is ready") == 2 and "kept as you had them" in result.typed, result.typed
    assert result.holds("C/amix", BUILD / "amix") and not (result.drive / "C/amix-new").exists(), result.typed
    assert result.holds("Locale/Help/amix.guide", PACKAGE / "amix.guide"), result.typed
    assert result.holds("first.toml", PACKAGE / "config.toml"), result.typed
    assert (result.drive / "Prefs/Env-Archive/amix/config.toml").read_text().strip() == OWN_SETTINGS
    assert " int main;" in result.out and "Loaded 1 file." in result.out, result.out
    assert OWN_SETTINGS in result.out and "Config refreshed" in result.out, result.out
    # The window is as light as they ask for.
    assert "22222" in result.out, result.out


# amix has nothing to say about the settings that come with it.
@case(IN_DRAWER, before=ASSIGNS, drive="start C:amix\nshow", machines=["a1200-3.1"])
def first_settings(result):
    assert result.holds("Prefs/Env-Archive/amix/config.toml", PACKAGE / "config.toml"), result.typed
    assert "[scratch]" in result.out and "config.toml" not in result.out, result.out


# AmigaOS makes ENVARC: by itself.
@case(IN_DRAWER, before="Assign ENVARC:\n")
def no_place_for_guide_and_settings(result):
    assert result.holds("C/amix", BUILD / "amix"), result.typed
    assert "there is no ENVARC:" in result.typed and "HELP: can't be used" in result.typed, result.typed
    assert "amix is ready" in result.typed, result.typed


@case("cd SYS:\nExecute SYS:amix/Install-amix\n", before=ASSIGNS)
def in_the_wrong_drawer(result):
    assert "Nothing was changed" in result.typed and "amix is ready" not in result.typed, result.typed
    assert not (result.drive / "C/amix").exists(), result.typed


# C: is a floppy with room for the old amix only.
@case(
    IN_DRAWER,
    before=ASSIGNS + f"SYS:prepare DF0: format\nCopy DF1:Libs DF0:Libs QUIET\nCopy SYS:C DF0:C QUIET\nCopy SYS:amix/amix DF0:filler\nEcho >DF0:C/amix \"{OLD_AMIX}\"\nAssign C: DF0:C\n",
    after="List >SYS:left.txt C:amix#? NOHEAD LFORMAT %n\nType >>SYS:left.txt C:amix\n",
)
def disk_full(result):
    assert "What was there hasn't changed" in result.typed and "amix is ready" not in result.typed, result.typed
    assert emulator.output(result.drive, "left.txt").split("\n") == ["amix", OLD_AMIX, ""], emulator.output(result.drive, "left.txt")


@case(IN_DRAWER, before=ASSIGNS + f"Echo >C:amix \"{OLD_AMIX}\"\nProtect C:amix D SUB\n")
def old_one_protected(result):
    assert "it is still there" in result.typed and "amix is ready" not in result.typed, result.typed
    assert (result.drive / "C/amix").read_text().strip() == OLD_AMIX
    assert not (result.drive / "C/amix-new").exists(), result.typed


@case(IN_DRAWER, before=ASSIGNS, machines=list(emulator.TOO_OLD))
def system_too_old(result):
    assert "needs AmigaOS 3.0" in result.typed and "amix is ready" not in result.typed, result.typed
    assert not (result.drive / "C/amix").exists(), result.typed


# ---- What needs no Amiga


def check_guide():
    """Its links lead somewhere, it has every typed command and setting, and it
    fits in a window on a plain Workbench."""
    guide = (PACKAGE / "amix.guide").read_text("ascii")
    nodes = re.findall(r"^@NODE (\w+)", guide, re.M)
    missing = [f"node {link}" for link in re.findall(r"LINK (\w+)", guide) if link not in nodes]
    shown = re.sub(r'@\{"([^"]*)"[^}]*\}|@\{u?b\}', r"\1", guide)
    missing += [f"room for: {line}" for line in shown.splitlines() if len(line) > 60 and line[0] != "@"]
    for source in ("typed_files.c", "typed_text.c", "commands_shell.c"):
        names = re.findall(r'^    \{"([a-z-]+)", ', (emulator.ROOT / "src" / source).read_text(), re.M)
        missing += [f":{name}" for name in names if not re.search(rf":{name}(?![\w-])", guide)]
    for name in re.findall(r'^    \{"([a-z.-]+)", SETTING', (emulator.ROOT / "src/settings.c").read_text(), re.M):
        missing += [f"{name} in {file}" for file in ("amix.guide", "config.toml") if name.split(".")[-1] not in (PACKAGE / file).read_text()]
    return [f"the guide or the settings lack {what}" for what in missing]


def check_readmes_agree():
    lines = "".join(f"    {line}\n" for line in README_LINES.splitlines())
    return [] if lines in (PACKAGE / "amix.readme").read_text() else ["amix.readme and README.md install differently"]


# ---- Running them


def run_case(job):
    machine, check, typed, before, drive, after = job
    folder = BUILD / "install-tests"
    folder.mkdir(exist_ok=True)
    texts = {"typed": typed, "cmds": drive + "\n", "a.c": "int main;\n"}
    files = {"prepare": BUILD / "tests/prepare", "drive": BUILD / "tests/drive", "lha.run": LHA, "amix.lha": emulator.ROOT / "dist/amix.lha"}
    if check is not as_the_readme_says:
        files |= {f"amix/{path.name}": path for path in [BUILD / "amix", *PACKAGE.iterdir()]}
    for name, text in texts.items():
        files[name] = folder / f"{check.__name__}-{machine}-{name}"
        files[name].write_text(text, "latin-1")
    script = WORKBENCH + before + "SYS:prepare shell \"Execute SYS:typed\" SYS:typed.txt\n" + ("SYS:drive SYS:cmds >SYS:out.txt\n" if drive else "") + after
    drive_folder = emulator.run(machine, check.__name__, files, script, seconds=60, workbench=True)
    if not drive_folder:
        return f"{machine} {check.__name__}: did not finish"
    try:
        check(Result(drive_folder))
    except (AssertionError, IndexError, OSError) as problem:
        return f"{machine} {check.__name__}: {type(problem).__name__}: {problem}"
    return None


def main():
    wanted = sys.argv[1:]
    jobs = [job for job in CASES if not wanted or job[1].__name__ in wanted]
    with ThreadPoolExecutor(12) as pool:
        problems = check_guide() + check_readmes_agree() + [p for p in pool.map(run_case, jobs) if p]
    print("\n".join(problems + [f"install tests: {len(jobs)} runs, {len(problems)} failed"]))
    sys.exit(bool(problems))


main()
