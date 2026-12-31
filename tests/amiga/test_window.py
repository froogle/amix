"""Use amix on emulated Amigas as a person would, and check what is on screen.

drive.c explains the commands. The machines have only the memory they were
sold with. Cases run side by side.
"""

import re
import sys
from concurrent.futures import ThreadPoolExecutor

import emulator

BUILD = emulator.ROOT / "build/amiga"
SAMPLE = '#include <stdio.h>\n\nint main(void)\n{\n\tputs("hello");\n}\n'
MANY_LINES = "".join(f"static int number_{i}(int value) {{ return value * {i} + 17; }} // line\n" for i in range(400))
CODE = (emulator.ROOT / "src/document.c").read_text()
PYTHON = (emulator.ROOT / "tests/amiga/emulator.py").read_text()
M68K = (emulator.ROOT / "tests/amiga/hello.s").read_text()
ALL = list(emulator.MACHINES)
SLOW = ["a1200-3.1", "a600-3.1"]
CLIPBOARD = "assign DEVS DF1:Devs\nassign CLIPS RAM:\n"


class Output:
    """What the driver wrote, one piece for each command that says something."""

    def __init__(self, text):
        self.text = text
        self.screens = [[line[1:] for line in part.splitlines()[1:] if line.startswith("|")] for part in re.split(r"^(?=show |colors )", text, flags=re.M)[1:]]
        self.sizes = [tuple(map(int, m)) for m in re.findall(r"^(?:show|colors) (\d+)x(\d+)", text, re.M)]
        self.times = [int(t) for t in re.findall(r"^time (\d+)", text, re.M)]
        self.states = re.findall(r"^state (.*)", text, re.M)


CASES = []


def case(commands, machines=ALL, **options):
    def add(check):
        CASES.extend((machine, check, commands, options) for machine in machines)
        return check

    return add


@case("""start SYS:amix SYS:a.c
show
keys jjione<esc>
show
close
show
keys u
close
gone
state
start SYS:amix SYS:a.c
keys %yp<C-w>v<C-w>suu
close
gone
state""")
def edit_and_quit(out):
    first, typed, refused = out.screens
    assert first[0] == "   1 #include <stdio.h>" and first[4] == '   5   puts("hello");', first
    assert first[-1] == "Loaded 1 file.", first
    assert first[-2].startswith(" NOR  a.c "), first
    assert typed[2] == "   3 oneint main(void)" and "[+]" in typed[-2], typed
    assert refused[-1] == "1 unsaved buffer remaining: a.c", refused
    # Pens and memory are all given back.
    assert out.states[0] == out.states[1] and "closed" in out.states[0], out.states


@case("""start SYS:amix SYS:a.c
keys iX<esc>:w b.c<ret>
show
keys :theme codecraft<ret>
colors
picture prompt
keys :w ../
show
keys <esc>:cd RAM:<ret>:q<ret>
gone
state
start SYS:amix SYS:b.c
keys :cd RAM:<ret>:cd SYS:<ret>:q<ret>
gone
state""")
def saving_and_quitting(out):
    saved, _, typing = out.screens
    assert saved[-1] == f"'b.c' written, 6L {len(SAMPLE) + 1}B", saved
    assert typing[-1] == ":w ../", typing
    assert (out.drive / "b.c").read_text() == "X" + SAMPLE
    assert out.states[0] == out.states[1] and "closed" in out.states[0], out.states


@case("""altkey 8 [
start SYS:amix SYS:a.c
keys w<A-;>d
show
keys ix<A-s><A-f>e<A-8><esc>
show
keys gg<pagedown><end>
show
keys ggo<tab>a<ret>b<backspace>c<left><del><home>d<C-[>
show""")
def keys(out):
    flipped, typed, _, special = out.screens
    assert flipped[0] == "   1 #<stdio.h>", flipped
    assert typed[0] == "   1 #x\xdf\xe9[]<stdio.h>", typed
    assert "NOR" in special[-2] and special[1].endswith("a") and special[2].endswith("d"), special


@case("""start SYS:amix SYS:a.c
click 9 2
keys d
show
drag 5 0 12 0
keys d
show
click 5 1
click 5 2 alt
keys iX<esc>
show""")
def mouse(out):
    clicked, dragged, two = out.screens
    assert clicked[2] == "   3 int ain(void)", clicked
    assert dragged[0] == "   1  <stdio.h>", dragged
    assert two[1] == "   2 X" and two[2].startswith("   3 X"), two
    assert "2/2 sels" in two[-2], two


@case("""start SYS:amix SYS:many.c
wheel 10 3 down
show
wheel 10 3 up
show
keys gg<A-J>oX<esc>
show""")
def wheel_and_accent_keys(out):
    down, up, opened = out.screens
    assert down[0].startswith("   4 static int number_3("), down
    assert up[0].startswith("   1 "), up
    assert opened[1] == "   2 X", opened


@case("""start SYS:amix
show""", ["a1200-3.1"])
def no_file(out):
    assert out.screens[0][-1] == "" and "[scratch]" in out.screens[0][-2], out.screens


@case(CLIPBOARD + """start SYS:amix SYS:a.c
keys jjwb y
paste
copy from another program
keys  P
show""", workbench=True)
def clipboard(out):
    assert re.search(r"^paste int", out.text, re.M), out.text
    assert "from another program" in "\n".join(out.screens[0]), out.screens


@case("""start SYS:amix SYS:a.c
size 200 60
keys jj
show
size 100 40
size 640 200
show
keys <C-w>v
size 160 60
show""")
def resizing(out):
    small, big, _ = out.screens
    assert out.sizes[0][0] < 20 and small[-2].startswith(" NOR"), small
    assert big[2] == "   3 int main(void)" and len(big) > 15, big


@case("""assign ENVARC SYS:envarc
start SYS:amix SYS:a.c
colors
picture theme""")
def theme_from_the_settings(out):
    # A light one: Workbench's pen 2 is white, and 1 is black.
    assert out.screens[0][3].endswith("22222"), out.screens


@case("""screen 640 256 1
start SYS:amix SYS:a.c
keys jjwv
show
colors
picture 2-colours""", ["a1200-3.1"])
def two_colours(out):
    check_readable(out, 1)


@case("""start SYS:amix SYS:a.c
keys jjwvww
show
colors
picture 4-colours""")
def four_colours(out):
    check_readable(out, 2)


@case("""screen 640 256 8
start SYS:amix SYS:a.c
keys jjwvww
show
colors
picture 256-colours""", ["a1200-3.1", "a1200-3.2"])
def many_colours(out):
    check_readable(out, 3)
    # The theme's own colours are there, not the nearest of Workbench's four.
    assert not set(out.screens[1][2]) & set("0123"), out.screens[1]


def check_readable(out, different):
    text, colors = out.screens
    assert "no screen" not in out.text, out.text
    assert text[2].startswith("   3 int main"), text
    assert "?" not in "".join(text), text
    assert len(set(colors[2])) >= different, colors


@case("""start SYS:amix SYS:many.c
keys 40j
time 20 j
time 1 """ + "j" * 50, SLOW)
def speed(out):
    slow = "a600" in out.machine
    one, fifty = out.times
    assert one <= (400 if slow else 150), out.times
    assert fifty < one * 50 / 3, out.times


@case("""start SYS:amix SYS:code.c
picture colours
keys gei/*<esc>
show
keys ggi"
time 5 x
time 5 <ret>
keys <esc>
show""", SLOW)
def typing_in_a_program(out):
    slow = "a600" in out.machine
    assert max(out.times) <= (400 if slow else 150), out.times


@case("""start SYS:amix SYS:code.py
picture python
time 20 j
keys i
time 5 x
time 5 <ret>""", SLOW)
def typing_in_python(out):
    slow = "a600" in out.machine
    assert max(out.times) <= (400 if slow else 150), out.times


@case("""start SYS:amix SYS:code.s
picture m68k
show
time 20 j
keys i
time 5 x
time 5 <ret>""", SLOW)
def typing_in_m68k(out):
    slow = "a600" in out.machine
    assert out.screens[0][1].startswith("   2 ;"), out.screens
    assert max(out.times) <= (400 if slow else 150), out.times


# The /* changes the colours of every line, which takes seconds. The wait is for
# those in sight: a key pressed while they are drawn has to wait for that.
@case("""start SYS:amix SYS:many.c
press i/*<esc>
wait 60
busy h""", SLOW)
def keys_while_colouring(out):
    assert "then busy" in out.text, out.text
    assert out.times[0] <= (400 if "a600" in out.machine else 150), out.times


# There are no entries in it, so that ]e would first colour all of it.
@case("""start SYS:amix SYS:many.c
busy ]e<esc>
show""", SLOW)
def stopping_a_long_search(out):
    assert out.times[0] <= 1500, out.times
    assert out.screens[0][1].startswith("   2 static"), out.screens


@case("""start SYS:amix SYS:code.c
keys jjz
wait 50
picture keys
show
time 1 z
time 1 gw
picture labels
keys ab
show""", SLOW)
def boxes_and_labels(out):
    slow = "a600" in out.machine
    box, after = out.screens
    assert "+View--" in box[6] and "Align view center" in box[7], box
    assert "Align" not in "".join(after) and after[-2].rstrip().endswith("2:13"), after
    assert out.times[1] <= (1200 if slow else 500), out.times


# On a screen wide enough for the preview.
@case("""screen 800 400 3
start SYS:amix SYS:a.c
keys :cd SYS:<ret>
keys :o a.c<ret><space>fcode
wait 50
show
picture picker
time 1 <down>
time 1 <up>
time 1 a
time 1 <esc>
time 1 <space>f
keys <esc><space>fmany.c<ret>
show
keys <space>e
show
keys <esc>:q<ret>
gone
state
start SYS:amix SYS:a.c
keys :cd SYS:<ret><space>fmany.c<ret><space>e<esc>:q<ret>
gone
state
start SYS:amix SYS:a.c
keys :cd SYS:<ret><space>fmany.c<ret><space>e<esc>:q<ret>
gone
state""")
def picking_a_file(out):
    slow = "a600" in out.machine
    found, picked, disk = out.screens
    assert found[1].startswith("| code") and "2/" in found[1] and found[3].startswith("|> code.c"), found
    assert "document" in found[1][len(found[1]) // 2 :], found
    assert "many.c" in picked[-2] and picked[0].startswith("   1 static int number_0"), picked
    assert disk[4].startswith("|> envarc/") and "S/" in "".join(disk), disk
    assert max(out.times[:4]) <= (900 if slow else 400), out.times
    # The first time, the machine itself keeps a few bytes.
    assert out.states[1] == out.states[2] and "closed" in out.states[0], out.states


@case("""screen 800 400 3
start SYS:amix SYS:a.c
keys :cd SYS:<ret>
keys <space>/^void document_comm.t|number_39[9]
wait 400
show
picture search
time 1 <esc>
keys <space>/number_39[9]<ret>
show
keys :bc<ret>:o code.c<ret>
time 1 <space>s
wait 100
show
picture symbols
time 1 <esc>
time 1 <space>?
show
picture commands
time 1 g
keys <esc><space>/zzzz
wait 40
time 1 <esc>
keys :q<ret>
gone
state
start SYS:amix SYS:a.c
keys :cd SYS:<ret><space>/number_3<ret><space>s<esc><space>?<esc>:q<ret>
gone
state
start SYS:amix SYS:a.c
keys :cd SYS:<ret><space>/number_3<ret><space>s<esc><space>?<esc>:q<ret>
gone
state""")
def searching_and_listing(out):
    slow = "a600" in out.machine
    hits, picked, symbols, commands = out.screens
    assert hits[3].startswith("|> code.c:") and hits[4].startswith("|  many.c:400 "), hits
    assert "many.c" in picked[-2] and "number_399" in "".join(picked), picked
    assert symbols[3].startswith("|> void edit_add(EditList *list") and "#include" in symbols[1], symbols
    assert "Move left" in commands[3] and "h <left>" in commands[3], commands
    assert out.times[3] <= (4500 if slow else 1500), out.times
    # Nothing is kept once it is closed. The first run may take some for good.
    assert out.states[1] == out.states[2], out.states


# A disk that isn't there must not bring up a question, which would stop amix.
@case("""start SYS:amix SYS:many.c
keys :cd SYS:<ret>:o a.c:3:2<ret>
show
keys :o new.c:3<ret>
show
keys %cstd::string<esc>gf
show""", SLOW)
def names_with_colons(out):
    placed, missing, no_file = out.screens
    assert placed[-2].startswith(" NOR  a.c") and placed[-2].rstrip().endswith("3:2"), placed
    assert missing[-1] and missing[-2].startswith(" NOR  a.c"), missing
    assert no_file[-1] and no_file[-2].startswith(" NOR  a.c"), no_file


@case("""start SYS:amix SYS:a.c
keys :o nosuch:x
wait 50
show
keys <C-u>o SYS:man
wait 50
picture completion
show
time 1 <tab>
keys <ret>
show
time 1 :<tab>
time 1 <tab>
keys <S-tab>
show
keys <esc>:q<ret>
gone
state
start SYS:amix SYS:a.c
keys :q<ret>
gone
state""", SLOW)
def completing(out):
    slow = "a600" in out.machine
    missing, files, opened, back = out.screens
    assert missing[-1].rstrip() == ":o nosuch:x" and "Open a file from disk" in "".join(missing), missing
    assert files[-2].rstrip() == "many.c", files
    assert opened[0].startswith("   1 static int number_0"), opened
    assert back[-1].rstrip() == ":quit", back
    chosen, listed, next_one = out.times
    assert listed <= (1200 if slow else 500) and max(chosen, next_one) <= (400 if slow else 150), out.times
    assert out.states[0] == out.states[1], out.states


@case("""start SYS:amix SYS:a.c
keys x|SYS:helper upper<ret>
show
press :sh SYS:helper loop<ret>
wait 50
show
keys <esc>
show
keys <esc>:sh SYS:helper fail<ret>
picture output
show
press <esc>:sh SYS:helper stubborn<ret>
wait 25
keys <esc>
show
keys :q!<ret>
gone
wait 250
state
start SYS:amix SYS:a.c
keys x|SYS:helper upper<ret>:q!<ret>
gone
state""")
def shell_commands(out):
    piped, running, stopped, failed, left = out.screens
    assert piped[0] == "   1 #INCLUDE <STDIO.H>", piped
    assert running[-1].startswith("Running SYS:helper loop (Esc"), running
    assert stopped[-1] == "Shell command: stopped" and "| waiting" in "".join(stopped), stopped
    assert failed[-1] == "Shell command failed: status 20" and "line 3: a mistake" in "".join(failed), failed
    assert left[-1].startswith("Shell command: it doesn't stop"), left
    # What it left behind ended before amix did, and nothing of it stays.
    assert out.states[0] == out.states[1], out.states


@case("""start SYS:amix SYS:many.c
keys /NUMBER_399<backspace>8
show
keys <esc>/number_399<backspace>8
show
keys <ret>*N
time 1 /nothing<ret>
time 1 ?[a-z]+9x<ret>
busy /[a-z ]+(9|8)+x
keys <esc>%s398<ret>
show""", SLOW)
def searching(out):
    missed, found, selected = out.screens
    assert missed[-1].rstrip() == "search:NUMBER_398" and missed[0].startswith("   1 static"), missed
    assert found[-1].rstrip() == "search:number_398", found
    assert any(row.startswith(" 399 static int number_398") for row in found), found
    assert "1/2 sels" in selected[-2], selected
    # The first two wait for the whole text, 30 KB.
    slow = "a600" in out.machine
    assert out.times[0] <= (2500 if slow else 1000) and out.times[1] <= 15000, out.times
    assert out.times[2] <= (400 if slow else 150), out.times


@case("""start SYS:amix SYS:big.c SYS:a.c
show
keys gn
show
close
gone
state""", ["a600-3.1"])
def file_too_big(out):
    assert "Out of memory" in out.screens[0][-1], out.screens[0]
    assert "closed" in out.states[0], out.states


@case("""start SYS:amix SYS:many.c
fill 12000
keys %y
show
size 300 100
size 640 200
keys <esc>gg
show""", SLOW)
def memory_running_out(out):
    assert "Out of memory" in out.screens[0][-1], out.screens[0]
    assert out.screens[1][0].startswith("   1 static int"), out.screens[1]


@case("""icon SYS:amix a.c
show
close
gone
state""")
def started_by_an_icon(out):
    assert out.screens[0][0] == "   1 #include <stdio.h>", out.screens
    assert "closed" in out.states[0], out.states


@case("""start SYS:amix SYS:none/a.c
show
keys ix<esc>
show""")
def bad_name(out):
    assert out.screens[0][-1] != "" and "Loaded" not in out.screens[0][-1], out.screens[0]
    assert out.screens[1][0] == "   1 x", out.screens[1]


def run_case(job):
    machine, check, commands, options = job
    folder = BUILD / "window-tests"
    folder.mkdir(exist_ok=True)
    texts = {"cmds": commands + "\n", "a.c": SAMPLE, "many.c": MANY_LINES, "code.c": CODE, "code.py": PYTHON, "code.s": M68K, "envarc/amix/config.toml": 'theme = "amix-light"\n', "big.c": MANY_LINES * 25}
    files = {"amix": BUILD / "amix", "drive": BUILD / "tests/drive", "helper": BUILD / "tests/helper"}
    for name, text in texts.items():
        if name in ("big.c", "code.s") and name not in commands:
            continue
        files[name] = folder / f"{check.__name__}-{machine}-{name.replace('/', '-')}"
        files[name].write_text(text, "latin-1")
    drive = emulator.run(machine, check.__name__, files, "SYS:drive SYS:cmds >SYS:out.txt", seconds=90, **options)
    if not drive:
        return f"{machine} {check.__name__}: did not finish"
    out = Output(emulator.output(drive, "out.txt"))
    out.machine = machine
    out.drive = drive
    try:
        check(out)
    except (AssertionError, ValueError, IndexError) as problem:
        return f"{machine} {check.__name__}: {type(problem).__name__}: {problem}"
    return None


def main():
    wanted = sys.argv[1:]
    jobs = [job for job in CASES if not wanted or job[1].__name__ in wanted]
    with ThreadPoolExecutor(7) as pool:
        problems = [p for p in pool.map(run_case, jobs) if p]
    print("\n".join(problems + [f"window tests: {len(jobs)} runs, {len(problems)} failed"]))
    sys.exit(bool(problems))


main()
