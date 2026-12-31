"""Run programs on an emulated Amiga and collect what they wrote.

Each run gets its own folder under build/amiga/run, with a copy of everything
it needs. That folder is all the emulated machine can see.
"""

import os
import shutil
import subprocess
import time
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
RUNS = ROOT / "build/amiga/run"
ROMS = Path.home() / "data/emulators/bios"

AMIGA = Path.home() / "data/emulators/Amiga"
WORKBENCH = os.environ.get("AMIX_WORKBENCH", AMIGA / "AmigaOS32/OS32ADF/Workbench3.2.adf")
WORKBENCH_31 = os.environ.get("AMIX_WORKBENCH_31", AMIGA / "System Disks/amiga-os-310-workbench.adf")

MACHINES = {
    "a1200-3.1": ("A1200", os.environ.get("AMIX_ROM_31", ROMS / "kick40068.A1200")),
    "a1200-3.2": ("A1200", os.environ.get("AMIX_ROM_32", Path.home() / "Documents/FS-UAE/Kickstarts/kicka1200.rom")),
    "a600-3.1": ("A600", os.environ.get("AMIX_ROM_A600", ROMS / "kick40063.A600")),
}
# amix doesn't run on this one, and says so.
TOO_OLD = {"a600-2.05": ("A600", os.environ.get("AMIX_ROM_205", ROMS / "Kickstart v2.05 r37.350 (1992)(Commodore)(A600HD)[!].rom"))}

# Windows of the emulator open on a screen of their own that nobody sees.
FS_UAE = """
fs-uae --base_dir=base --amiga_model={model} --kickstart_file=kick.rom \
  --hard_drive_0=hd --hard_drive_0_label=System --floppy_drive_0=blank.adf --floppy_drive_volume=0 --floppy_drive_speed=0 \
  --fullscreen=0 --window_width=752 --window_height=572 --automatic_input_grab=0 --volume=0 \
  --warp_mode=1 {options} >emulator.log 2>&1 &
emulator=$!
for i in $(seq {tenths}); do
  [ -e hd/done.txt ] && break
  picture=$(cat hd/picture 2>/dev/null)
  if [ -n "$picture" ] && [ "$picture" != taken ]; then
    ffmpeg -loglevel error -y -f x11grab -video_size 1024x768 -i $DISPLAY -frames:v 1 "$picture.png"
    echo taken >hd/picture
  fi
  sleep .1
done
ffmpeg -loglevel error -y -f x11grab -video_size 1024x768 -i $DISPLAY -frames:v 1 screen.png
kill $emulator
wait $emulator
"""


def run(machine, name, files, script, seconds=60, options="", workbench=False):
    """Boot with `files` ({name on the Amiga: file here}) on the hard drive,
    run the AmigaDOS script, and return the folder that was the hard drive.
    None when it didn't get to the end in time."""
    model, rom = (MACHINES | TOO_OLD)[machine]
    folder = RUNS / f"{name}-{machine}"
    shutil.rmtree(folder, ignore_errors=True)
    drive = folder / "hd"
    (drive / "S").mkdir(parents=True)
    for amiga_name, path in files.items():
        target = drive / amiga_name
        target.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, target)
    shutil.copyfile(rom, folder / "kick.rom")
    (folder / "blank.adf").write_bytes(bytes(880 * 1024))
    if workbench:
        # A copy, in the second drive, for what isn't in the ROM.
        shutil.copyfile(WORKBENCH if machine.endswith("3.2") else WORKBENCH_31, folder / "workbench.adf")
        options += " --floppy_drive_1=workbench.adf"
    lines = "FailAt 1000\nStack 65536\n" + script + "\necho >SYS:done.txt done\n"
    (drive / "S/startup-sequence").write_text(lines, "latin-1")

    env = {k: v for k, v in os.environ.items() if k != "WAYLAND_DISPLAY"}
    env |= {"SDL_VIDEODRIVER": "x11", "SDL_AUDIODRIVER": "dummy", "LP_NUM_THREADS": "1"}
    command = FS_UAE.format(model=model, options=options, tenths=seconds * 10)
    screen = ["xvfb-run", "-a", "-s", "-screen 0 1024x768x24"]
    subprocess.run([*screen, "bash", "-c", command], cwd=folder, env=env, timeout=seconds + 60, stderr=subprocess.DEVNULL)
    return drive if (drive / "done.txt").exists() else None


def output(drive, name):
    path = drive / name
    return path.read_text("latin-1") if path.exists() else ""
