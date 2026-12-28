#!/usr/bin/env python3
"""Splits the folder tools/package_mpc.sh built into one zip per MPC generation:  python3 tools/make_zips.py [out folder, default dist]"""
import json
import os
import sys
import zipfile

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
NAME = "ECHOSCAPE - VST - Constellation"
BUILD = os.path.join(ROOT, "build-mpc", NAME)
OUT = sys.argv[1] if len(sys.argv) > 1 else os.path.join(ROOT, "dist")
GENERATIONS = {
    "Gen1": ("arm32", "file64", "MPC Live, Live II, One, One+, X, X SE, Key 61, Key 37 and Force (32-bit)"),
    "Gen2": ("arm64", "file32", "MPC Live III, MPC XL and later 64-bit MPCs"),
}
INSTALL = """ECHOSCAPE Constellation {version} - MPC standalone, {gen}
============================================================

For: {models}

Needs MPC OS 3.10.1 or later with External Plugin Support turned on:
  Preferences > Enhancements (Beta) > Enable Enhancements and External Plugin Support.

Install
  1. Unzip.
  2. On your MPC's drive, delete the old "{name}" folder
     inside "VST2 Plugins", if there is one. Put any samples of your own from its Content folder somewhere safe first.
  3. Copy the new "{name}" folder into "VST2 Plugins"
     (at the top of the internal drive, SD card or USB stick; create the folder if needed).
  4. Restart the MPC, then load Constellation as a plugin instrument.

The pages
  F1 SKY     Tap a star to switch it on or off. New sky rolls everything. The arrows step through the presets.
     ROLL    Roll only the sounds, the drift or the effects, and keep the stars you like.
  F2 STAR    Change one star: its sound, tuning, level and how often it plays.
     PADS    Let the four corners of every MPCe pad play their own star. Switch MPE on in the track's settings too.
  F3 PICK    How the next star is picked.
     DRIFT   How much each note varies.
  F4 STEPS   The arpeggiator. Tap a step to switch it.
  F5 TONE    Drag the star to change tone and space. Filter, envelope and voices.
     FINE    Settings you rarely need.
     MOTION  Tie an LFO, a pad or your playing to any of 49 knobs.
  F6 SPACE   Each effect is a planet that grows as you turn it up. Tap one to change it.

ECHOSCAPE - https://www.thumpermusic.us
"""

os.makedirs(OUT, exist_ok=True)
version = json.load(open(os.path.join(BUILD, "plugin.json")))["version"]
for gen, (arch, drop, models) in GENERATIONS.items():
    path = os.path.join(OUT, "Constellation-%s-MPC-%s.zip" % (version, gen))
    with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as z:
        for folder, _, files in os.walk(BUILD):
            for f in sorted(files):
                full = os.path.join(folder, f)
                rel = os.path.join(NAME, os.path.relpath(full, BUILD))
                if f.endswith(".so") and arch not in f:
                    continue
                if rel == os.path.join(NAME, "plugin.json"):
                    info = json.load(open(full))
                    info.pop(drop)
                    z.writestr(rel, json.dumps(info, indent=2))
                else:
                    z.write(full, rel)
        z.writestr("INSTALL.txt", INSTALL.format(version=version, gen=gen, models=models, name=NAME))
    print(path, "%.1f MB" % (os.path.getsize(path) / 1e6))
