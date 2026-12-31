# amix

The [Helix](https://helix-editor.com) editor for the Amiga, written from scratch in C. For AmigaOS 3.x, on every processor from the 68000 up.

![amix on Workbench 3.2, showing a program in 680x0 assembly](docs/amix.png)

*amix on Workbench 3.2 in 64 colours, with [a small program in 680x0 assembly](tests/amiga/hello.s) and the theme `codecraft`.*

In Helix you select first and then act: `w` selects a word and `d` deletes it, `x` selects a line and `>` indents it. You see what a key will work on before you press it. amix has the same modes and keys, except for what is under [Not there](#not-there), and reads Helix's own theme and settings files.

## What it does

- **Many cursors at once.** Put one on the next line with `C`, or select all that matches a pattern with `s`, and type in all those places.
- **Colours** for C, C++, Python and 680x0 assembly.
- **Knows programs.** Select or go to functions, classes, arguments and comments, and jump between brackets. In assembly: comments and brackets.
- **Lists to pick from**: files, open buffers, the functions of a file, or every line in a folder that matches a pattern.
- **Undo that keeps every branch**, for as long as there is memory for it.
- **Search with patterns**, splits, soft wrap, registers, recorded keys, and typed commands that Tab completes.
- **AmigaDOS commands**: put the selection through one, or put in what it says.
- **At home on the Amiga.** An ordinary window on Workbench that shares its colours, with the mouse, the wheel and the Amiga's clipboard.

## What it needs

- AmigaOS 3.0 or later
- 1 MB of memory

amix is tested on an emulated A1200 with 3.1 and with 3.2, and on an emulated A600 with 3.1. A Workbench on a graphics card is not tested.

## Install

Download [amix.lha](https://github.com/froogle/amix/releases/latest/download/amix.lha), or [build](#build) it. Copy it to the Amiga, to its hard disk or, with 2 MB or more, to `RAM:`. In a Shell, go to the drawer it is in with `cd`, and type:

```
lha x amix.lha
cd amix
Execute Install-amix
```

| This goes to | What it is |
|---|---|
| `C:amix` | the program |
| `HELP:amix.guide` | the guide |
| `ENVARC:amix/config.toml` | your settings |

Do the same to put in a newer amix: your settings are kept. When a step fails, it says so. With 1 MB, leave amix before you unpack a newer one: LhA can crash when memory is short. Afterwards the drawer can go: `cd /`, then `Delete amix ALL`.

To remove amix, delete `C:amix`, `HELP:amix.guide` and the drawer `ENVARC:amix`.

## First steps

Type `amix`, or `amix <file>`. Then type `:tutor` and press Return: it teaches the keys while you try them.

| Keys | What they do |
|---|---|
| `h` `j` `k` `l`, or the arrows | left, down, up, right |
| `i`, `Esc` | type text, go back to commands |
| `w` `b` `x` | select a word, a word back, the line |
| `d` `c` `y` `p` | delete, delete and type, copy, put |
| `u` `U` | undo, redo |
| `/` `n` | look for a pattern, the next one |
| `C-c` | make lines a comment, or not |
| `Space f`, `Space /` | pick a file, search in all files |
| `Space ?` | every command, with its keys |
| `:w` `:q` `:q!` | save, leave, leave without saving |

`C-c` is Ctrl and c. After keys such as `g` and `Space`, a box shows what can follow. The guide has the rest: `SYS:Utilities/MultiView HELP:amix.guide`

## Languages

amix knows them by the name of the file. If it guesses wrong, tell it: `:set-language m68k`

| Language | Name | Files, among others |
|---|---|---|
| C | `c` | `.c` |
| C++ | `cpp` | `.cpp` `.cc` `.h` |
| Python | `python` | `.py` |
| 680x0 assembly | `m68k` | `.s` `.asm` `.i` |

Assembly is read in Motorola syntax, as [vasm](http://sun.hasenbraten.de/vasm/) does by default. So what follows a blank after the operands is a comment, with or without a `;`. The instructions are those of the 68000 to 68060, the 68881 and 68882, and the 68851, but for the 68851's own branches, sets and traps on a condition (such as `pbbs` and `psbs`): those are shown as macro calls.

## Settings and themes

`:config-open` opens your settings and `:config-reload` uses what you changed. A `config.toml` of Helix works too: amix tells you when it doesn't know something in it.

```toml
theme = "codecraft"

[editor]
line-number = "relative"

[editor.soft-wrap]
enable = true
```

The themes `default`, `codecraft` and `amix-light` are built in. Put others of Helix in `ENVARC:amix/themes/`. amix never changes the colours of Workbench, so a screen with more of them comes closer to the theme.

## Not there

- Language servers, a debugger and git
- Colours for other languages
- Keys of your own
- The keys that walk through a syntax tree (`A-o` `A-i` `A-n` `A-p` `A-a` `A-I` `A-e` `A-b`), and `=`

Text is shown as Latin-1; UTF-8 files show odd letters but are saved as they were. Saving a file that has a hard link cuts it loose from its other name. The guide lists the main differences from Helix.

## Build

You need a Linux machine with `make`, and `m68k-amigaos-gcc` and `lha` on the PATH.

```
make lha
```

This makes `dist/amix.lha`.

## Test

```
make -j16 check
```

This runs the tests of the core on this machine and again on emulated Amigas, and the window and install tests on those only. It needs gcc, Python 3, fs-uae, xvfb-run, ffmpeg, and your own Kickstart ROMs, Workbench disks and `lha.run`. [`tests/amiga/emulator.py`](tests/amiga/emulator.py) and [`tests/amiga/test_install.py`](tests/amiga/test_install.py) say where they are looked for.

`make test T=tests/test_search.c` runs one file of tests on this machine. `make compare` and `make compare-colours FILES="..."` compare amix with the real Helix. That leaves out assembly, which Helix has no colours for in this syntax.

| Folder | What is in it |
|---|---|
| `src/` | the editor, without anything of the Amiga |
| `src/amiga/` | the window, keyboard, clipboard, files and shell of the Amiga |
| `themes/` | the themes that are built in |
| `package/` | what goes in the archive besides the program |
| `tests/` | the tests; `tests/amiga/` drives the emulator |

## Licence

Copyright 2026 Pete Wright. amix is under the [Apache License 2.0](LICENSE).
