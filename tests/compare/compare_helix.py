#!/usr/bin/env python3
"""Play the same keys in amix and in the real Helix, and show where they differ.

compare_helix.py [cases] [seed]     random texts and keys
compare_helix.py --keys TEXT KEYS   one case; TEXT may use \\n and \\t

Each case ends with keys that write marks into the text: @ and ~ round every
selection, ^ at every cursor and ! at the primary cursor.
"""
import fcntl
import os
import pty
import random
import re
import select
import struct
import subprocess
import sys
import tempfile
import termios
import time
from concurrent.futures import ThreadPoolExecutor

PLAY = "build/host/play"
MARKS = "<esc>i@<esc>a~<esc>;i^<esc>,i!<esc>"
CONFIG = """[editor]
auto-format = false
insert-final-newline = false
[editor.lsp]
enable = false
"""
NAMED = {
    "ret": "\r", "esc": "\x1b", "tab": "\t", "space": " ", "lt": "<", "gt": ">",
    "backspace": "\x7f", "minus": "-", "del": "\x1b[3~",
    "left": "\x1b[D", "right": "\x1b[C", "up": "\x1b[A", "down": "\x1b[B",
    "S-tab": "\x1b[Z", "home": "\x1b[H", "end": "\x1b[F",
}
KEYS = """h j k l w b e W B E 2w 3l fa ta Fb Tb f<ret> <A-.> ge gg gh gl gs 2g|
x x X <A-x> ; <A-;> <A-:> % , ) ( C <A-C> <A-s> <A-minus> <A-_> _ v v <esc>
d <A-d> y yp yP p P R rx r<ret> ~ ` <A-`> J <A-J> > <lt> <C-a> <C-x> & <A-)> <A-(>
u u U <A-u> <A-U> . ib<esc> a(<esc> i"<esc> Ac<esc> I{<ret>d<esc> o<esc> oe<esc> O<esc> Of<esc> 2og<esc>
cz<esc> i<C-w><esc> i<C-u><esc> i<C-k><esc> i<del><esc> i<backspace><esc> i<ret><esc> a<ret><esc>
Qlx<esc>Q q 2j 2k "ay "ap "bd "bP "#p ".P 2p 3R 2> 2<lt> 2u 2U iab<esc>. 2.
/a<ret> /b|foo<ret> ?a<ret> ?\\s<ret> /^<ret> /$<ret> n N 2n v/b<ret> vn * <A-*> *n xsa<ret> %s\\w+<ret> %s^<ret> %s$<ret> %s\\n<ret>
%sx*<ret> %S\\s<ret> xSb<ret> %sab|.<ret>K[ab]<ret> %s\\w+<ret><A-K>a<ret> /<ret> /B<ret> /ab<C-w>b<ret> /(<ret> s<ret> /xb<left><backspace><ret>
/a<ret>/b<ret>/<up><up><ret> %s\\d<esc> /b<esc> /<C-r>"<ret>
A(x)<esc> o{<ret>x<esc> a{<ret><esc> ox<C-r>"y<esc> iab<left>c<esc> ia<home>b<end>c<esc> i<S-tab><esc> i<C-d><esc> i<A-d><esc>
mm vmm mi( ma( mim mam 2mam mi" miw maw miW maW mip map 2mip ms( ms" ms<ret> mr([ mrm" md( mdm 2mdm mr(<esc>
]p [p 2]p v]p v[p g. gwaa gwab gwac gwba gwz mif maf mit mat mia maa mic mac miT maT mie mae ]f [f ]t [t ]a [a ]c [c ]T [T ]e [e v]a v[a 2]a 2[a <C-o> <C-i> <C-s> gg<C-o> 2<C-o>""".split()
WINDOW_KEYS = "zz zt zb zj zk 3zj Zjjk<esc> /9<ret> ?1<ret> n N gt gc gb 3gt 99gt 3gb 99gb <C-d> <C-u> <C-f> <C-b> 3<C-d> 2<C-f> 10j 20gg v ge 5k w x C".split()
PIECES = ["a", "b", "ab", "abc", " ", " ", "  ", ".", "(", ")", "12", "-7", "\n", "\n", "\n\n", "\t", "foo_bar", "A.b"]


def key_bytes(keys):
    for match in re.finditer(r"<([^<>]+)>|(.)", keys, re.S):
        name, prefix, ctrl = match[1] or match[2], "", False
        while match[1] and name not in NAMED and len(name) > 2 and name[1] == "-":
            prefix = "\x1b" if name[0] == "A" else prefix
            ctrl = ctrl or name[0] == "C"
            name = name[2:]
        text = NAMED.get(name, name) if match[1] else name
        yield prefix + (chr(ord(text) & 31) if ctrl else text)


def play_helix(folder, text, keys, ending="txt"):
    path, config = os.path.join(folder, "case." + ending), os.path.join(folder, "config.toml")
    with open(path, "wb") as out:
        out.write(text.encode())
    with open(config, "w") as out:
        out.write(CONFIG)
    pid, screen = pty.fork()
    if pid == 0:
        os.environ["TERM"] = "xterm-256color"
        # Keep it away from the clipboard of whoever runs this.
        os.environ.pop("WAYLAND_DISPLAY", None)
        os.environ.pop("DISPLAY", None)
        os.execvp("helix", ["helix", "-c", config, "--log", os.path.join(folder, "log"), path])
    fcntl.ioctl(screen, termios.TIOCSWINSZ, struct.pack("HHHH", 12, 60, 0, 0))

    def watch(seconds):
        end = time.time() + seconds
        while time.time() < end:
            if select.select([screen], [], [], 0.01)[0]:
                try:
                    if b"\x1b[c" in os.read(screen, 65536):
                        os.write(screen, b"\x1b[?62c")
                except OSError:
                    return
    watch(0.7)
    for key in key_bytes(keys):
        os.write(screen, key.encode())
        watch(0.03 if key != "\x1b" else 0.08)
    os.write(screen, b":wq\r")
    os.waitpid(pid, 0)
    os.close(screen)
    with open(path, "rb") as saved:
        return saved.read()


def play_amix(folder, text, keys, ending="txt"):
    path = os.path.join(folder, "amix." + ending)
    with open(path, "wb") as out:
        out.write(text.encode())
    done = subprocess.run([PLAY, path, keys], capture_output=True, timeout=20)
    return done.stdout if done.returncode == 0 else done.stderr[-600:]


def compare(case):
    text, keys = case
    with tempfile.TemporaryDirectory() as folder:
        return text, keys, play_helix(folder, text, keys + MARKS), play_amix(folder, text, keys + MARKS)


def random_case(rng):
    if rng.random() < 0.2:
        text = "".join(f"{n} {'x' * rng.randint(0, 3)}\n" for n in range(rng.randint(1, 40)))
        return text, "".join(rng.choice(WINDOW_KEYS) for _ in range(rng.randint(1, 5)))
    text = "".join(rng.choice(PIECES) for _ in range(rng.randint(0, 14)))
    if rng.random() < 0.3:
        text = text.replace("\n", "\r\n")
    return text, "".join(rng.choice(KEYS) for _ in range(rng.randint(1, 4)))


def main():
    if sys.argv[1:2] == ["--keys"]:
        cases = [(sys.argv[2].encode().decode("unicode_escape"), sys.argv[3])]
    else:
        rng = random.Random(int(sys.argv[2]) if len(sys.argv) > 2 else 1)
        cases = [random_case(rng) for _ in range(int(sys.argv[1]) if len(sys.argv) > 1 else 300)]
    different = 0
    with ThreadPoolExecutor(32) as pool:
        for text, keys, helix, amix in pool.map(compare, cases):
            if helix != amix:
                different += 1
                print(f"{keys}   on {text!r}\n   helix {helix!r}\n   amix  {amix!r}")
    print(f"{len(cases)} cases, {different} different")
    sys.exit(1 if different else 0)


main()
