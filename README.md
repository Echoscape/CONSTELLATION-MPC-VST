# ECHOSCAPE Constellation

**One-shot randomiser for the Akai MPC, now also as VST3 and CLAP.** Every note you play can pick a different one-shot, and whichever sound plays, it lands in key.

![Constellation on the MPC, PERFORM page](docs/images/perform.png)

<img src="docs/images/tile.png" width="270" alt="Constellation tile for the MPC Instruments browser">

By **ECHOSCAPE** · [www.thumpermusic.us](https://www.thumpermusic.us)

---

## What it does

- **Eight slots ("planets")**, each holding a one-shot: one of the 32 built-in sounds, your own WAVs, or a sample from a saved MPC project's pool.
- **Sorted by sound type.** Every slot has a Category (Bass, Lead, Pluck, Pad, Keys, Bell, Chord, Arp, Brass, Strings, Guitar, Vocal, Synth, FX, Other). Pick "Pluck" and that slot only ever plays plucks.
- **Always in key.** The pitch of every one-shot is measured, and the key in its file name is used as a cross-check. Every note is played from that measured pitch, so a C is a C whichever sound plays it.
- **Pick modes, variation and dice.** Pick a new sound per note, per beat or per bar. Add random pitch, octave, level, pan, start, reverse, filter, timing, ratchets, delay throws and more. Dice buttons re-roll slots, variation and effects.
- **16-step arpeggiator**, including chiptune trills and pattern lanes.
- **Filter, motion and a full FX chain:** drive and bitcrusher, chorus, phaser, delay, reverb, width and a limiter.
- **12 factory presets:** Galaxy Bells, Chiptune Rush, Hyperpop Sparkle, Slushwave Dream, PlugnB Keys, Future R&B Pluck, K-pop Bright Arp, Velocity Zones, Bar by Bar, Lo-fi Toybox, Stacked Nebula and Glitch Ratchets.

Demos, rendered by the plugin itself: [Chiptune arp](docs/audio/demo_chiptune_arp.mp3) · [Galaxy bells](docs/audio/demo_galaxy_bells.mp3) · [Hyperpop](docs/audio/demo_hyperpop.mp3)

## Downloads

| Platform | Formats | File |
|---|---|---|
| Windows 10/11 (64-bit) | VST3 + CLAP | [Constellation-1.1.1-Windows-VST3-CLAP.zip](dist/Constellation-1.1.1-Windows-VST3-CLAP.zip) |
| Linux x86-64 (glibc 2.38+: Ubuntu 24.04, Fedora 39, Arch…) | CLAP + VST3 | [Constellation-1.1.1-Linux-CLAP-VST3.zip](dist/Constellation-1.1.1-Linux-CLAP-VST3.zip) |
| Akai MPC (standalone) | MPC plugin | build from [`mpc/`](mpc/) with the MPC Plugin Builder SDK (see below) |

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
- **Your DAW's own controls.** The desktop version uses your DAW's built-in plugin controls. The custom touch-screen skin is MPC-only for now. All 228 musical parameters are there and can be automated. The 32 display-only values that drive the MPC screen are hidden.
- **Tempo and transport** come from your DAW, so the arp, synced LFO and delay follow the song.
- **The dice buttons** work as parameters. When they re-roll sounds, your DAW sees every change, so undo and automation pick them up.

## Store images

| File | Size | For |
|---|---|---|
| [`thumbnails/plugin-manager-1280x628.png`](thumbnails/plugin-manager-1280x628.png) | 1280 × 628 | Plugin Manager catalog screenshot |
| [`thumbnails/mpc-tile-270x110.png`](thumbnails/mpc-tile-270x110.png) | 270 × 110 | MPC Instruments browser tile |

The catalog screenshot is drawn from the plugin's real skin (`mpc/skins/TUI.json`), with every value filled in by the plugin itself (Chiptune Rush preset). To redraw both images after a skin change, run [`tools/render_screens.py`](tools/render_screens.py) on a dump from the test host (`clap-host-test Constellation.clap --dump 2 Cutoff=0.74 Space=0.42`).

## Building

### MPC

With the [MPC Plugin Builder SDK](https://github.com/Echoscape/mpc-plugin-builder-sdk):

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
cmake -S desktop -B build-win -DCMAKE_TOOLCHAIN_FILE=desktop/cmake/mingw-w64-x86_64.cmake
cmake --build build-win
```

### Tests

- **`build/clap-host-test build/out/Constellation.clap`** loads the plugin like a DAW would. It checks all 260 parameters and plays every built-in sound to confirm it lands on the played note. It also round-trips the saved state and checks that dice changes reach the host.
- **Results for 1.1.1:**
  - the test host passes;
  - 57 of 60 pitched notes are in key (the misses are chord and laser sounds the pitch detector can't read);
  - Steinberg's VST3 validator: 47 of 47 tests pass;
  - the MPC build passes the SDK's `host_sim` on 20 of 20 seeds.

## Changelog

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
