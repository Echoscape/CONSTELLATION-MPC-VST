# ECHOSCAPE Constellation

**One-shot randomiser for the Akai MPC, now also as VST3 and CLAP.** Every note you play can pick a different one-shot, and whichever sound plays, it lands in key.

![Constellation on the MPC, SKY page](docs/images/sky.png)

<img src="thumbnails/mpc-tile-270x110.png" width="270" alt="Constellation tile for the MPC Instruments browser">

By **ECHOSCAPE** · [www.thumpermusic.us](https://www.thumpermusic.us)

---

## What it does

- **Eight stars in a night sky.** Each star is a slot holding a one-shot: one of the 48 built-in sounds, your own WAVs, or a sample from a saved MPC project's pool.
- **Sorted by sound type.** Every slot has a Category (Bass, Lead, Pluck, Pad, Keys, Bell, Chord, Arp, Brass, Strings, Guitar, Vocal, Synth, FX, Other). Pick "Pluck" and that slot only ever plays plucks.
- **Always in key.** The pitch of every one-shot is measured, and the key in its file name is used as a cross-check. Every note is played from that measured pitch, so a C is a C whichever sound plays it.
- **Pick modes, variation and dice.** Pick a new sound per note, per beat or per bar. Add random pitch, octave, level, pan, start, reverse, filter, timing, ratchets, delay throws and more. Dice buttons re-roll slots, variation and effects.
- **16-step arpeggiator**, including chiptune trills and pattern lanes, with a **touch step sequencer**: tap a step to turn it on or off, or to cycle through the step types.
- **MPCe pads:** each corner of a pad can play its own star, on MPCs whose pads feel where you touch them.
- **Mod matrix:** 8 routes from two LFOs, velocity, mod wheel, random, arp ramp, note, pitch bend or the pad under your finger (pressure, left-right, up-down) to 49 knobs.
- **Filter, motion and a full FX chain:** drive and bitcrusher, chorus, phaser, delay, reverb, width and a limiter. Every effect has its own presets.
- **40 factory presets**, sorted by instrument type: Bass, 808, Piano, Keys, Bell, Pluck, Lead, Pad and Chip, plus the original 12 (Galaxy Bells, Chiptune Rush, Hyperpop Sparkle, Slushwave Dream, PlugnB Keys, Future R&B Pluck, K-pop Bright Arp, Velocity Zones, Bar by Bar, Lo-fi Toybox, Stacked Nebula, Glitch Ratchets).

Demos, rendered by the plugin itself: [Chiptune arp](docs/audio/demo_chiptune_arp.mp3) · [Galaxy bells](docs/audio/demo_galaxy_bells.mp3) · [Hyperpop](docs/audio/demo_hyperpop.mp3)

## Downloads

### Constellation 1.3.0 for the MPC, 1.2.0 for Windows

| File | For |
|---|---|
| [Constellation-1.3.0-MPC-Gen1.zip](dist/Constellation-1.3.0-MPC-Gen1.zip) | MPC standalone, 32-bit models (Live, Live II, One, X, Key 61, Force) |
| [Constellation-1.3.0-MPC-Gen2.zip](dist/Constellation-1.3.0-MPC-Gen2.zip) | MPC standalone, 64-bit models (Live 3, One gen2 and newer) |
| [Constellation-1.2.0-Windows-VST3.zip](dist/Constellation-1.2.0-Windows-VST3.zip) | Windows 64-bit DAWs, VST3 |
| [Constellation-1.2.0-Windows-CLAP.zip](dist/Constellation-1.2.0-Windows-CLAP.zip) | Windows 64-bit DAWs, CLAP |

Each zip has an INSTALL.txt. Not sure which MPC zip you need? Install from the ECHOSCAPE Plugin Store, which works on every model.
The Windows versions (still 1.2.0, with the earlier pages) open the plugin's own MPC touch-screen skin in their window (75% to 200% size): drag knobs (Shift for fine moves), double-click to reset, right-click a stepped control for its list of values.

### Install on the MPC

1. Unzip and copy the **`ECHOSCAPE - VST - Constellation`** folder into **`VST2 Plugins`** at the root of the MPC drive.
2. Turn on plugins (Preferences > Enhancements) and restart the MPC.
3. Load Constellation as a plugin instrument on a track.

### Install on Windows

1. Unzip.
2. Copy the **`Constellation.vst3`** folder to `C:\Program Files\Common Files\VST3\`.
3. Copy **`Constellation.clap`** to `C:\Program Files\Common Files\CLAP\` if your DAW uses CLAP (Bitwig, REAPER and other CLAP hosts).
4. Rescan plugins in your DAW. Constellation shows up as an instrument from ECHOSCAPE.

### Install on Linux

```sh
mkdir -p ~/.clap ~/.vst3
cp Constellation.clap ~/.clap/
cp -r Constellation.vst3 ~/.vst3/
```

## New in 1.3

A new touch interface. The sounds, the presets and the engine are the same, and projects made with 1.2 open as before.

Every slot is a stained-glass star creature that shows what kind of sound it holds: a whale is a bass, a harp is a pluck, a bell is a bell. Lit glass is on, a dotted outline is off, and the one that plays blazes.

| Key | Page | What it is for |
|---|---|---|
| F1 | **SKY** | Tap a star to switch it. **New sky** rolls everything, the arrows step through the presets, HOLD stays on the star that is playing |
| | **ROLL** | Roll only the sounds, the drift or the effects, and keep the stars you like |
| F2 | **STAR** | One star: its sound, chance, level, pan, tuning, start and root |
| | **PADS** | What the four corners of an MPCe pad play, with one big on/off button |
| F3 | **PICK** | How the next star is picked |
| | **DRIFT** | How much each note varies |
| F4 | **STEPS** | The 16 arp steps as stars: higher steps sit higher |
| F5 | **TONE** | A pad for tone and space, the filter, the envelope and the voices |
| | **FINE** | Settings you rarely need |
| | **MOTION** | The 8 mod routes and the two LFOs |
| F6 | **SPACE** | Six effects as planets that grow as you turn them up |

| | |
|---|---|
| ![STAR page](docs/images/star.png) | ![PADS page](docs/images/pads.png) |
| ![STEPS page](docs/images/steps.png) | ![TONE page](docs/images/tone.png) |
| ![MOTION page](docs/images/motion.png) | ![SPACE page](docs/images/space.png) |

- **MPCe pads.** On PADS, turn the pads on and choose a star for each corner. **Hit** plays the star of the corner you strike; **Slide** adds a star when you roll to its corner. The track's own MPE setting has to be on too. Off by default.
- **Buttons act once per tap**, and the screen follows changes the plugin makes itself.
- The Windows versions are still 1.2.0.

## Your one-shots

| | Where Constellation looks |
|---|---|
| **MPC** | `Content/Samples/<Category>/` inside the plugin folder, and `Constellation Samples/`, `One Shots/` or `Samples/` at the root of the MPC drive. It also reads the sample pools of saved projects. |
| **Desktop** | `Documents/ECHOSCAPE/Constellation/Content/Samples/<Category>/` (created on first load), and `Documents/ECHOSCAPE/Constellation Samples/`. |

A WAV in a category folder (`…/Samples/Pluck/my pluck.wav`) gets that category. Anything else is sorted by its folder and file name.

### Sorting a big folder of one-shots

[`tools/organize_one_shots.py`](tools/organize_one_shots.py) sorts a folder of one-shots by category and measures each one's pitch on your computer. On Windows, double-click [`Organize One Shots.bat`](tools/) next to your one-shots folder.

- It **copies** files and never moves your originals.
- Output goes to `Constellation Samples/<Category>/<Pack>/…`, plus a `constellation_index.txt` so the MPC doesn't have to analyse anything.
- It leaves out drums and loops.
- Python 3 is enough; numpy makes it faster.

Copy the result to the root of your MPC drive, or to `Documents/ECHOSCAPE/` for the desktop plugin.

## Desktop version: good to know

- **The same engine as the MPC.** The desktop plugins compile the MPC source unchanged and run it through a small bridge ([`desktop/bridge/clap_bridge.cpp`](desktop/bridge/clap_bridge.cpp)). Sounds, presets and saved state match the MPC version.
- **Your DAW's own controls.** The desktop version uses your DAW's built-in plugin controls. The custom touch-screen skin is MPC-only for now. All 264 musical parameters are there and can be automated. The 64 display-only values that drive the MPC screen (and the step blocks' tap pads) are hidden.
- **Tempo and transport** come from your DAW, so the arp, synced LFO and delay follow the song.
- **The dice buttons** work as parameters. When they re-roll sounds, your DAW sees every change, so undo and automation pick them up.

## Store images

| File | Size | For |
|---|---|---|
| [`thumbnails/plugin-manager-1280x628.png`](thumbnails/plugin-manager-1280x628.png) | 1280 × 628 | Plugin Manager catalog screenshot |
| [`thumbnails/mpc-tile-270x110.png`](thumbnails/mpc-tile-270x110.png) | 270 × 110 | MPC Instruments browser tile |

The page pictures are drawn from the plugin's real skin (`mpc/skins/TUI.json`), with every value filled in by the plugin itself, by [`tools/preview.py`](tools/preview.py). The tile is drawn by [`mpc/skin/art/render.js`](mpc/skin/art/render.js).

## Building

### MPC

`sh tools/package_mpc.sh` builds both MPC binaries with [zig](https://ziglang.org) (`pip install ziglang`) and packs `dist/Constellation-<version>-MPC.zip`. `python3 tools/make_zips.py` then makes one zip per MPC generation.

The touch pages are described in [`mpc/skin/art/pages.js`](mpc/skin/art/pages.js). After a change, run `node mpc/skin/art/render.js` (needs Playwright) and `python3 mpc/skin/build_skins.py` (needs Pillow).

Or with the [MPC Plugin Builder SDK](https://github.com/Echoscape/mpc-plugin-builder-sdk):

```sh
cp -r mpc <sdk>/plugins/constellation
cd <sdk>
python3 tools/build.py plugins/constellation
```

Then copy the built `ECHOSCAPE - VST - Constellation` folder into `VST2 Plugins/` on the MPC drive.

### Desktop (CLAP + VST3)

Needs CMake 3.21+ and a C++17 compiler. The CLAP SDK, [clap-wrapper](https://github.com/free-audio/clap-wrapper) and the VST3 SDK are downloaded at configure time.

```sh
cmake -S desktop -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build
# build/out/Constellation.clap  and  build/out/Constellation.vst3
```

Windows binaries are built with MinGW-w64. You can build them natively, or cross-compile from Linux:

```sh
cmake -S desktop -B build-win -DCMAKE_TOOLCHAIN_FILE=$PWD/desktop/cmake/mingw-w64-x86_64.cmake
cmake --build build-win
```

### Tests

- **`build/clap-host-test build/out/Constellation.clap`** loads the plugin like a DAW would. It checks all 260 parameters and plays every built-in sound to confirm it lands on the played note. It also round-trips the saved state and checks that dice changes reach the host.
- **`mpc/tests/v12_test.cpp`** plays all 40 presets and checks the FX presets, both tap modes, the step blocks' display and the mod matrix (LFO and velocity routes).
- **`mpc/tests/step_tap_test.cpp`** drives the STEPS boxes the way an MPC does: two presses per tap, and reported values echoed back.
- **Results for 1.2.0:**
  - the test host passes (328 parameters);
  - 86 of 89 pitched notes are in key across all 48 built-ins (the misses are chord and noise sounds the pitch detector can't read);
  - `v12_test`, `engine_test` and `library_test` pass;
  - the MPC binaries export only `VSTPluginMain` and need glibc 2.30 or older.
- The 1.2 touch screens were checked as rendered images, not yet on MPC hardware.

## Changelog

- **1.2.2 (MPC, not yet confirmed on hardware):** the STEPS boxes. An MPC sends one tap as two presses, so a step switched and switched straight back. One tap now counts once, and the boxes report their picture to the MPC so they redraw.
- **1.2:** STEPS touch step sequencer, 8-route mod matrix with two LFOs, an FX Preset knob on every FX page, 16 new built-in sounds (808s, basses, pianos, bells, chip) and 27 presets by instrument type. A ready-made MPC zip.
- **1.1.1:** desktop VST3 and CLAP versions; store images. Fix: a new instance or a newly picked preset no longer pulls Cutoff down to 184 Hz and Space to 0% (the XY strip fired once at start-up).
- **1.1:** sound categories per slot, a one-shot folder, pitch detection so every sound plays in key, and the one-shot organiser.
- **1.0:** first release.

## Licences

Constellation is © ECHOSCAPE, released under the [MIT licence](LICENSE). It builds on other MIT-licensed code: see [THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md). All sounds and artwork are original. No third-party samples or presets are included.

VST is a registered trademark of Steinberg Media Technologies GmbH. MPC is a trademark of inMusic Brands, Inc.

## Support ECHOSCAPE

If you enjoy this, you can support ECHOSCAPE and find more music and plugins here:

- **Website:** [www.thumpermusic.us](https://www.thumpermusic.us)
- **Bandcamp:** [thumper1.bandcamp.com](https://thumper1.bandcamp.com/)
- **Ko-fi:** [ko-fi.com/jamiestarrmusic](https://ko-fi.com/jamiestarrmusic)
