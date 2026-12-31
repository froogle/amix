#!/usr/bin/env python3
"""Colour source files in amix and in the real Helix, and show where they differ.

compare_colours.py [--all] FILE...

Counts the differences by the names Helix gives the two colours. Without --all,
stops with an error only for those that must never differ: comments, strings,
numbers, preprocessor lines and keywords.
"""
import collections
import fcntl
import os
import pty
import re
import select
import struct
import subprocess
import sys
import tempfile
import termios
import time
from concurrent.futures import ThreadPoolExecutor

COLOURS = "build/host/colours"
WIDTH, HEIGHT = 200, 250
MUST_MATCH = re.compile(r"comment|string|constant\.(numeric|character)|keyword|markup|tag|info|hint|warning|error")
CONFIG = """theme = "scopes"
[editor]
auto-format = false
true-color = true
scrolloff = 0
gutters = []
[editor.lsp]
enable = false
"""
ESCAPE = re.compile(rb"\x1b\[([0-9;?<>=]*)([A-Za-z])|\x1b[^\[]|\x1b\[")


def scopes():
    return subprocess.run([COLOURS, "--names"], capture_output=True, text=True, check=True).stdout.split()


def theme(names):
    lines = ['"ui.text" = "#ff00ff"', '"ui.selection" = {}']
    lines += [f'"{name}" = "#{100:02x}{n:02x}00"' for n, name in enumerate(names) if not name.startswith("ui.")]
    lines += [f'"{name}" = {{ modifiers = ["dim"] }}' for name in ("ui.cursor", "ui.cursor.primary", "ui.cursor.match")]
    return "\n".join(lines) + "\n"


class Screen:
    """Just enough of a terminal to follow what Helix draws."""

    def __init__(self):
        self.cells = [[(" ", None)] * WIDTH for _ in range(HEIGHT)]
        self.x = self.y = 0
        self.colour = None
        self.left_over = b""

    def set_colour(self, parameters):
        numbers = [int(n or 0) for n in re.split(rb"[;:]", parameters)]
        while numbers:
            n = numbers.pop(0)
            if n in (38, 48, 58) and numbers and numbers[0] == 2:
                red, green = numbers[1:3]
                if n == 38:
                    self.colour = green if red == 100 else None
                del numbers[:4]
            elif n in (38, 48, 58) and numbers and numbers[0] == 5:
                del numbers[:2]
            elif n in (0, 39):
                self.colour = None

    def feed(self, data):
        data = self.left_over + data
        self.left_over = b""
        at = 0
        while at < len(data):
            if data[at] == 0x1B:
                found = ESCAPE.match(data, at)
                if not found or found[0] == b"\x1b[":
                    self.left_over = data[at:]
                    return
                at = found.end()
                if found[2] == b"H":
                    row, _, column = found[1].partition(b";")
                    self.y, self.x = int(row or 1) - 1, int(column or 1) - 1
                elif found[2] == b"m":
                    self.set_colour(found[1])
                elif found[2] == b"J":
                    self.cells = [[(" ", None)] * WIDTH for _ in range(HEIGHT)]
                continue
            goes_on = 0x80 <= data[at] < 0xC0  # the rest of a UTF-8 character
            if data[at] >= 0x20 and not goes_on and self.y < HEIGHT and self.x < WIDTH:
                self.cells[self.y][self.x] = (chr(data[at]), self.colour)
                self.x += 1
            at += 1


def expand(line, colours, tab_width):
    """The line as it is on screen, with the colour of each column."""
    cells = []
    for char, colour in zip(line, colours):
        if char == "\t":
            cells += [(" ", None)] * (tab_width - len(cells) % tab_width)
        else:
            cells.append((char, colour))
    return cells[:WIDTH - 1]


def helix_colours(folder, path, lines, names, tab_width):
    config = os.path.join(folder, "helix")
    os.makedirs(os.path.join(config, "themes"), exist_ok=True)
    with open(os.path.join(config, "config.toml"), "w") as out:
        out.write(CONFIG)
    with open(os.path.join(config, "themes", "scopes.toml"), "w") as out:
        out.write(theme(names))
    pid, terminal = pty.fork()
    if pid == 0:
        os.environ.update(TERM="xterm-256color", COLORTERM="truecolor", XDG_CONFIG_HOME=folder)
        time.sleep(0.1)
        os.execvp("helix", ["helix", "--log", os.path.join(folder, "log"), path])
    fcntl.ioctl(terminal, termios.TIOCSWINSZ, struct.pack("HHHH", HEIGHT, WIDTH, 0, 0))
    screen = Screen()

    def settle(quiet):
        while select.select([terminal], [], [], quiet)[0]:
            data = os.read(terminal, 65536)
            if b"\x1b[c" in data:
                os.write(terminal, b"\x1b[?62c")
            screen.feed(data)

    rows = HEIGHT - 2
    result = []
    try:
        for first in range(0, len(lines), rows):
            wanted = ["".join(c for c, _ in expand(line, line, tab_width)) for line in lines[first:first + rows]]
            if first:
                os.write(terminal, f"{first + 1}ggzt".encode())
            for _ in range(20):
                settle(0.25)
                got = screen.cells[:len(wanted)]
                if all("".join(c for c, _ in row[:WIDTH - 1]).rstrip() == text.rstrip() for row, text in zip(got, wanted)):
                    break
            else:
                row = next(n for n, text in enumerate(wanted) if "".join(c for c, _ in got[n][:WIDTH - 1]).rstrip() != text.rstrip())
                raise RuntimeError(f"Helix never showed line {first + row + 1}")
            settle(0.25)
            result += [[colour for _, colour in row] for row in screen.cells[:len(wanted)]]
    finally:
        os.kill(pid, 9)
        os.waitpid(pid, 0)
        os.close(terminal)
    return result


def compare(path, names):
    """Each difference: line number, column, the word, Helix's colour, ours."""
    with tempfile.TemporaryDirectory() as folder:
        ending = os.path.splitext(path)[1]
        tab_width = 4 if ending == ".py" else 2
        copy = os.path.join(folder, "source" + ending)
        with open(path, "rb") as source:
            text = source.read().decode("latin-1").replace("\r", "")
        # Characters outside ASCII take several bytes in amix and one column in Helix.
        text = re.sub(r"[^\n\t -~]", "x", text).rstrip("\n") + "\n"
        with open(copy, "w") as out:
            out.write(text)
        with open(os.path.join(folder, "languages.toml"), "w"):
            pass
        lines = text.split("\n")[:-1]
        theirs = helix_colours(folder, copy, lines, names, tab_width)
        ours = subprocess.run([COLOURS, copy], capture_output=True, check=True).stdout.split(b"\n")
    differences = []
    plain = names.index("ui.text")
    for number, (line, their_row, our_row) in enumerate(zip(lines, theirs, ours)):
        previous = None
        for column, (char, colour) in enumerate(expand(line, [c - 33 for c in our_row], tab_width)):
            their = plain if their_row[column] is None else their_row[column]
            if char == " " or their == colour:
                previous = None
                continue
            if (their, colour) != previous:
                shown = "".join(c for c, _ in expand(line, line, tab_width))
                differences.append((number + 1, column, shown, names[their], names[colour]))
            previous = (their, colour)
    return len(lines), differences


def main():
    arguments = sys.argv[1:]
    show_all = "--all" in arguments
    paths = [a for a in arguments if a != "--all"]
    names = scopes()
    counts = collections.Counter()
    examples = collections.defaultdict(list)
    total = 0
    not_compared = 0
    with ThreadPoolExecutor(24) as pool:  # they mostly wait
        for path, job in [(path, pool.submit(compare, path, names)) for path in paths]:
            try:
                line_count, differences = job.result()
            except RuntimeError as problem:
                print(f"{path} was not compared: {problem}")
                not_compared += 1
                continue
            total += line_count
            for number, column, line, theirs, ours in differences:
                counts[theirs, ours] += 1
                examples[theirs, ours].append(f"{path}:{number}:{column + 1}: {line[column:column + 24]!r} in {line.strip()[:100]}")
    serious = 0
    for (theirs, ours), count in counts.most_common():
        is_serious = MUST_MATCH.search(theirs) or MUST_MATCH.search(ours)
        serious += count if is_serious else 0
        if is_serious or show_all:
            print(f"{count:6} helix {theirs}, amix {ours}")
            for example in examples[theirs, ours][:int(os.environ.get("EXAMPLES", 3))]:
                print(f"         {example}")
    print(f"{total} lines, {sum(counts.values())} different, {serious} of them serious")
    sys.exit(1 if serious or not_compared else 0)


main()
