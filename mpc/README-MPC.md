# CONSTELLATION for the MPC (standalone) by ECHOSCAPE

Constellation is a one-shot randomiser instrument. You load up to 8 one-shots into its slots (the "planets") and play melodies. Each note, or each beat, bar or chord, can switch to a different one-shot, and each hit gets its own small variations. There is also a 16-step arpeggiator and a full FX chain. All sounds and artwork are original ECHOSCAPE work.

## Build for the MPC Live III

Run this from the SDK folder (`mpc-plugin-builder-sdk-main`):

```
python tools/build.py plugins/constellation
```

* The command builds the arm32 and arm64 binaries and puts them in the folder **`ECHOSCAPE - VST - Constellation`**.
* Copy that folder into **`VST2 Plugins`** at the root of the MPC drive.
* On the MPC, load Constellation as a plugin instrument on a track.
* The touch UI in `skins/` is already built. Only re-run `python plugins/constellation/skin/build_skins.py --sdk .` if you change the parameters, and run `python tools/build.py plugins/constellation --target native` first.

## v1.2: step sequencer, mod matrix, FX presets, new sounds and presets

* **F5 STEPS** (2nd tab; PATTERN is now the 3rd): the 16 arp steps as two lanes of 8 blocks. Each block shows its step type, lights up while it plays, and dims past Arp Steps.
  * **Tap Mode On / Off:** a tap mutes or unmutes the step.
  * **Tap Mode Cycle:** each tap moves to the next step type.
  * A tap turns the arp on. Q1-Q16 also turn the steps.
* **F4 MOD / MOD 2:** 8 routes (Source, Dest, Amount) and two LFOs (Shape, Sync, Rate).
* **F6 FX pages:** each has an FX Preset knob. "Manual" leaves the knobs alone.
* **Sounds 33-48** are new: 808 Boom / Punch / Dirty, Sub, Reese, Acid and Chip Bass, Grand, Lo-fi and Toy Piano, Tubular and Crystal Bell, Bright Pluck, Chip Lead, Chip Arp Major and Chip Bell.
* **Presets 14-40** are new, named by instrument type (Bass:, 808:, Piano:, Keys:, Bell:, Pluck:, Lead:, Pad:, Chip:).

## v1.1: your own one-shot library, sorted by sound, always in key

### Folders

Constellation reads one-shots (.wav) from these places:

* **The plugin's own folder:** `VST2 Plugins/ECHOSCAPE - VST - Constellation/Content/Samples/`. It comes with empty category folders: Bass, Lead, Pluck, Pad, Keys, Bell, Chord, Arp, Brass, Strings, Guitar, Vocal, Synth, FX and Other.
* **`Constellation Samples/`** at the root of an MPC drive, laid out the same way.
* **`One Shots/`** and **`Samples/`** at the drive root, plus saved projects' sample pools, as in v1.0.

### How sounds get a category

1. **The sorting tool's index:** if the folder holds the `constellation_index.txt` file that the sorting tool writes, Constellation uses the categories in it.
2. **The top folder's name**, for example `Pluck/My Pack/sound.wav`.
3. **Keywords in the file and folder names**, for example "PAD Heaven - C" or "BUBBLE BASS".

### Playing by category

* **S1–S8 Category** (on F2 SLOT pages) limits a slot to one category. **Sound** then steps only through that category, and picking a new category drops in a random sound from it. With **Any**, Sound steps through every sound, as in v1.0.
* **Dice:** **Dice Slots** rolls each slot inside its own category.
* **Dice Category** (on the F3 DICE page) limits the dice for slots that are set to Any.

### Always in key

Each one-shot's pitch is measured, fine tuning included, and every note is transposed from that pitch. Whichever sound a note picks, it plays the note you pressed.

* **How the pitch is measured:** several analysis windows after the attack, with a guard against octave errors. It is cross-checked against any key in the file name, such as `(C)`, `- F#`, `(G6)` or `Amin`.
* **The slot's info line** shows the result, for example "C#3 1.2s Pluck". A `?` means no pitch was found.
* **Root:** on the SLOT page, sets the pitch yourself.
* **Fine Tune** (on the DICE page):
  * **Exact** corrects each sample's cents.
  * **Semitone** ignores the cents.
* **Test result:** in my test, every sound in every category came out at the right note when played on MIDI note 60.

### The sorting tool (on your computer)

The `tools/organize_one_shots.py` script sorts a whole sample collection in one go. It copies your originals and never moves or changes them.

1. Double-click `Organize One Shots.bat` inside your one-shot folder, or run:
   `python organize_one_shots.py "C:\path\to\one shots" "C:\path\to\Constellation Samples"`
2. The tool leaves out drums and loops, sorts everything else into the category folders, and measures each sound's pitch on your computer. It then writes `constellation_index.txt` so the MPC doesn't have to analyse anything.
3. Copy the resulting `Constellation Samples` folder to the root of the MPC drive, or into the plugin's `Content/Samples/` folder.

The tool works without numpy and is faster with it (`pip install numpy`).

## Sounds

Each slot's **Sound** knob runs through three lists in this order:

1. **48 built-in one-shots.** They are synthesised when the plugin opens. Most are rooted at C3; the basses and 808s at C1 (Acid Bass at C2):
   * Star Pluck, Glass Bell and Kalimba;
   * Chip Square, Chip Pulse 25 / 12 and Chip Triangle, for chiptune arps;
   * Comet EP, Dream Piano, Vapor Stab, Quasar Chord, Laser Zap, Pixel Arp, Orbit Blip and more.
2. **Your WAVs.** Constellation lists the WAVs in these folders at the root of an MPC drive. Sub-folders are fine.
   * `Constellation Samples/`
   * `One Shots/`
   * `Samples/`
3. **Sample pools.** Constellation also lists the WAVs inside every saved project's `<project>_[ProjectData]` folder, labelled "Pool: <project>". The SDK gives plugins no live access to the MPC's sample pool, so save the project first; after that, its samples show up here.

More about samples:
* **Length:** WAVs are used up to 8 seconds.
* **Root note:** each WAV's root note is detected automatically. The slot's info line shows the note and the length; a `?` means no clear pitch was found and C3 was assumed. To set the note yourself, use **Root** on the SLOT page.
* **Background work:** loading and pitch detection run on a background thread, never in the audio thread.
* **Projects:** a project saves the file behind each slot, so the slots come back even if you add more WAVs later.

## Picking: which planet plays

**Pick Mode** options:

| Mode | What it does |
|---|---|
| Random | Any slot |
| No Repeat | Random, but never the same slot twice in a row |
| Shuffle | Every slot once, then a new order |
| Cycle Up / Cycle Down / Ping-Pong | Steps through the slots in order |
| Weighted | Random, using each slot's **Weight** |
| Velocity Zones | Soft notes play the low slots, hard notes the high ones |
| Key Zones | The keyboard is split across the slots |
| Drunk Walk | Moves one slot up or down |
| Bar Shuffle | A new shuffle every bar |

Other pick controls:
* **Change Every:** how often a new slot is picked. Choose Note, every 2/3/4/8 notes, Beat, 2 Beats, Bar, 2 Bars, Chord (all notes struck together share one slot) or Hold.
* **Stack:** 1–4 slots play at once, for layered hits.
* **Change Chance:** how likely a change is when one is due.
* **Freeze:** keeps the current slot.

## Variation (F3 VARY / VARY 2)

Each hit can get random amounts of:
* pitch drift, octave jumps (choose the range), level and pan;
* start point, reverse chance, filter, attack and decay;
* timing humanise;
* ratchets (chance, rate and count);
* delay throws, crush spikes and glide.

## Arpeggiator (F5 ARP / PATTERN)

* **Modes:** Up, Down, Up-Down, Down-Up, Random, As Played, Chord, Converge, Diverge, Pinky, Thumb and **Chip Trill** (root, octave, fifth, octave on each held note, in the style of game music).
* **Rate:** 1/2 to 1/32T, with swing, gate and 1–4 octaves.
* **Latch:** keeps the arp running after you let go of the keys.
* **Pattern:** a 16-step lane. Each step can be Rest, On, Accent, Tie, Oct +, Oct -, Ratchet or Fifth.
* **Arp New Slot:** picks a new planet on every arp step.
* **Sync:** the arp follows the MPC tempo when the transport runs, and runs on its own clock when it doesn't.

## Dice (F1, or F3 DICE)

* **SLOTS** rolls new sounds for the unlocked slots, from the source set by **Dice Source**: everything, built-in only, your samples or project pools.
* **VARY** rolls the variation amounts.
* **FX** rolls the effects.
* **ALL** rolls all three and also the pick behaviour.
* **Dice Amount** sets how wild the rolls are. **Lock** a slot on the DICE page to keep it.

## PERFORM page (F1)

* **8 planets:** each shows its sound, root note and length, with an On switch. A planet lights up when it plays.
* **Orbit:** a comet steps around the orbit on every hit, and the number of the slot playing now sits in the middle.
* **Controls:** Pick Mode, Change Every, Stack and Chance readouts, plus Freeze, Arp, Latch, and the arp mode and rate.
* **Arp lane:** the 16 step types, with a playhead.
* **XY pad:** X = Cutoff (Q-Link 1), Y = Space (Q-Link 2), where Space adds delay and reverb.
  * **Q-Link 3 = XY Strip** moves both along a path set by **Strip Path**: Diagonal, Cutoff, Space or Orbit.
  * To use it from the touch strip, press TOUCH STRIP until it shows Q-LINK, touch Q-Link 3, then slide.

## Other pages

| Key | Pages |
|---|---|
| F2 | SLOT 1–8: sound, on, weight, level, pan, tune, fine, root, start, reverse, lock, info |
| F3 | PICK, VARY, VARY 2, DICE |
| F4 | VOICE (poly/mono/legato/one-shot, glide, ADSR, velocity, transpose, bend), FILTER (LP 12/24, band pass, high pass, notch, vowel; envelope, key/velocity, drive), MOTION (LFO to cutoff, vibrato, tremolo, auto-pan) |
| F5 | ARP, PATTERN |
| F6 | DRIVE (4 types + bitcrusher), CHORUS (5 modes), PHASER, DELAY (sync/ms, ping-pong), REVERB, MASTER (space, width, low/high cut, limiter, output) |

## Factory presets

Galaxy Bells, Chiptune Rush, Hyperpop Sparkle, Slushwave Dream, PlugnB Keys, Future R&B Pluck, K-pop Bright Arp, Velocity Zones, Bar by Bar, Lo-fi Toybox, Stacked Nebula, Glitch Ratchets and Init. All of them use the built-in sounds, so they work on any MPC.

## MIDI

* **Pitch bend:** range set by Bend Range.
* **Mod wheel (CC1):** opens the filter and adds vibrato.
* **All-notes-off:** stops every voice and the arp.

## v1.1.1

* **Fix:** a new instance or a newly picked preset no longer pulls Cutoff down to 184 Hz and Space to 0%. Before, the XY strip fired once at start-up.
* The same source now also builds the desktop VST3 and CLAP versions (see `../desktop`).
