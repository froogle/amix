# amix

The [Helix](https://helix-editor.com) editor for the Amiga (AmigaOS 3.x), written from scratch in C.

It has Helix's modes and keys, many cursors at once, lists to pick files and functions from, splits, soft wrap, undo that keeps every branch while there is memory for it, search with patterns, typed commands, a tutor, and Helix's own theme and settings files. C, C++ and Python are coloured. It is an ordinary window on Workbench, sharing its colours.

It needs AmigaOS 3.0 or later and 1 MB of memory. One program runs on every processor from the 68000 up.

## Install

Copy `amix.lha` to the Amiga, to its hard disk or, with 2 MB or more, to `RAM:`. In a Shell, go to the drawer it is in with `cd`, and type:

```
lha x amix.lha
cd amix
Execute Install-amix
```

This puts the program in `C:`, the guide in `HELP:` and first settings in `ENVARC:amix/`. Do the same to put in a newer amix: your settings are kept. When a step fails, it says so. With 1 MB, leave amix before you unpack a newer one: LhA can crash when memory is short. Afterwards the drawer can go: `cd /`, then `Delete amix ALL`.

Then type `amix`, or `amix <file>`. `:tutor` teaches the keys, and `SYS:Utilities/MultiView HELP:amix.guide` has everything else.

To remove it, delete `C:amix`, `HELP:amix.guide` and the drawer `ENVARC:amix`.

## Not there

Language servers, a debugger, git, other languages, keys of your own, the keys that walk through a syntax tree (`A-o` `A-i` `A-n` `A-p` `A-a` `A-I` `A-e` `A-b`), and `=`. Text is shown as Latin-1; UTF-8 files show odd letters but are saved as they were. Saving a file that has a hard link cuts it loose from its other name. The guide lists the main differences from Helix.

## Build and test

`make lha` needs `m68k-amigaos-gcc` and `lha` on the PATH, and makes `dist/amix.lha`.

`make -j16 check` runs the tests of the core here and again on emulated Amigas, and the window and install tests on those only: an A1200 with 3.1 and with 3.2, and an A600 with 3.1. It needs fs-uae, xvfb-run, ffmpeg, and your own Kickstart ROMs, Workbench disks and `lha.run`; `tests/amiga/emulator.py` and `tests/amiga/test_install.py` say where they are looked for.

`make compare` and `make compare-colours FILES="..."` compare amix with the real Helix.
