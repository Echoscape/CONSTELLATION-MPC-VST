#!/usr/bin/env python3
"""build_skins.py - Constellation (MPC) touch UI -> ../skins/

  F1 PERFORM  hand-made galaxy screen:
              * 8 PLANETS (the slots): sound name, root / length, On toggle, the planet lights up when it plays
              * ORBIT: a comet circles the system on every hit; the number of the slot playing now sits in the core
              * PICK readouts (mode, change every, stack, chance), FREEZE and ARP ON
              * ARP lane: the 16 step types with a playhead
              * DICE: roll slots / variation / FX / everything
              * XY pad: X = Cutoff, Y = Space; XY Strip (Q-Link 3 / touch strip) moves both along a path
  F2 SLOT 1-8      F3 PICK / VARY / VARY 2 / DICE      F4 VOICE / FILTER / MOTION
  F5 ARP / STEPS / PATTERN      F6 DRIVE / CHORUS / PHASER / DELAY / REVERB / MASTER      F4 also MOD / MOD 2 (v1.2)
  F5 STEPS (v1.2)  hand-made step sequencer: two lanes of 8 blocks for Arp Step 1-16. Each block shows its step type,
              the playhead and whether it is past Arp Steps. Tap = on / off, or (Tap Mode Cycle) the next step type.

Usage (after a native build so build/params.json exists):
    python3 skin/build_skins.py --sdk /path/to/mpc-plugin-builder-sdk [--preview perform.png]
"""
import argparse
import math
import os
import random
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
PROJECT = os.path.dirname(HERE)
sys.path.insert(0, HERE)
import neonkit as nk  # noqa: E402

VIOLET, MAGENTA, CYAN, GOLD = (138, 92, 255), (236, 72, 196), (72, 200, 255), (255, 206, 92)
PLANET = [(255, 112, 168), (255, 170, 72), (255, 226, 96), (130, 236, 140), (72, 220, 230), (96, 150, 255), (168, 112, 255), (236, 120, 236)]
STARWHITE = (236, 236, 255)

SLOT_FIELDS = ["Category", "Sound", "On", "Weight", "Level", "Pan", "Tune", "Fine", "Root", "Start", "Reverse", "Lock", "Info"]
PAGES = [("SLOT %d" % n, ["S%d %s" % (n, f) for f in SLOT_FIELDS]) for n in range(1, 9)] + [
    ("PICK", ["Pick Mode", "Change Every", "Stack", "Change Chance", "Freeze", "Preset"] + ["S%d On" % n for n in range(1, 9)]),
    ("VARY", ["Rnd Pitch", "Rnd Octave", "Octave Range", "Rnd Level", "Rnd Pan", "Rnd Start", "Rnd Reverse", "Rnd Filter"]),
    ("VARY 2", ["Rnd Attack", "Rnd Decay", "Rnd Timing", "Ratchet Chance", "Ratchet Rate", "Ratchet Count", "Rnd Delay Throw", "Rnd Crush",
                     "Rnd Glide"]),
    ("DICE", ["Dice Slots", "Dice Variation", "Dice FX", "Dice All", "Dice Amount", "Dice Source", "Dice Category", "Fine Tune"] + ["S%d Lock" % n for n in range(1, 9)]),
    ("VOICE", ["Voice Mode", "Polyphony", "Glide", "Attack", "Decay", "Sustain", "Release", "Velocity", "Transpose", "Bend Range", "Key Track",
               "Start Fade", "Level"]),
    ("FILTER", ["Filter Type", "Cutoff", "Resonance", "Filter Env", "Filter Attack", "Filter Decay", "Filter Key", "Filter Vel", "Filter Drive"]),
    ("MOTION", ["LFO Shape", "LFO Sync", "LFO Rate", "LFO > Cutoff", "Vibrato", "Vib Rate", "Vib Delay", "Tremolo", "Trem Rate", "Auto Pan",
                "Pan Rate"]),
    ("ARP", ["Arp On", "Arp Mode", "Arp Rate", "Arp Octaves", "Arp Gate", "Arp Swing", "Arp Latch", "Arp Steps", "Arp Accent", "Arp Ratchet",
             "Arp New Slot"]),
    ("PATTERN", ["Arp Step %d" % i for i in range(1, 17)]),
    ("DRIVE", ["Drive", "Drive Type", "Drive Tone", "Drive Mix", "Crush Bits", "Crush Rate", "Crush Mix", "Drive Preset"]),
    ("CHORUS", ["Chorus Mode", "Chorus Rate", "Chorus Depth", "Chorus Fdbk", "Chorus Mix", "Chorus Width", "Chorus Preset"]),
    ("PHASER", ["Phaser Rate", "Phaser Depth", "Phaser Fdbk", "Phaser Center", "Phaser Poles", "Phaser Mix", "Phaser Preset"]),
    ("DELAY", ["Delay Sync", "Delay Time", "Delay Ms", "Delay Fdbk", "Delay Tone", "Delay Ping-Pong", "Delay Spread", "Delay Mix", "Delay Preset"]),
    ("REVERB", ["Reverb Size", "Reverb Damp", "Reverb Bright", "Reverb Pre", "Reverb Width", "Reverb Mix", "Reverb Preset"]),
    ("MASTER", ["Space", "Width", "Low Cut", "High Cut", "Limiter", "Output", "XY Strip", "Strip Path", "Preset"]),
    # v1.2 mod matrix: each row is one route (source, destination, amount); the right column holds the two mod LFOs
    ("MOD", ["Mod 1 Source", "Mod 1 Dest", "Mod 1 Amount", "LFO A Shape", "Mod 2 Source", "Mod 2 Dest", "Mod 2 Amount", "LFO A Sync",
             "Mod 3 Source", "Mod 3 Dest", "Mod 3 Amount", "LFO A Rate", "Mod 4 Source", "Mod 4 Dest", "Mod 4 Amount", "LFO B Shape"]),
    ("MOD 2", ["Mod 5 Source", "Mod 5 Dest", "Mod 5 Amount", "LFO B Sync", "Mod 6 Source", "Mod 6 Dest", "Mod 6 Amount", "LFO B Rate",
               "Mod 7 Source", "Mod 7 Dest", "Mod 7 Amount", None, "Mod 8 Source", "Mod 8 Dest", "Mod 8 Amount", None]),
]
FN = {"SLOT %d" % n: (1, n - 1) for n in range(1, 9)}
FN.update({"PICK": (2, 0), "VARY": (2, 1), "VARY 2": (2, 2), "DICE": (2, 3),
           "VOICE": (3, 0), "FILTER": (3, 1), "MOTION": (3, 2), "MOD": (3, 3), "MOD 2": (3, 4),
           "ARP": (4, 0), "PATTERN": (4, 2),
           "DRIVE": (5, 0), "CHORUS": (5, 1), "PHASER": (5, 2), "DELAY": (5, 3), "REVERB": (5, 4), "MASTER": (5, 5)})
DYNAMIC = {"Preset"} | {"S%d %s" % (n, f) for n in range(1, 9) for f in ("Sound", "Root", "Info")}
BIPOLAR = tuple(["Mod %d Amount" % n for n in range(1, 9)] + ["S%d Pan" % n for n in range(1, 9)] + ["S%d Tune" % n for n in range(1, 9)] + ["S%d Fine" % n for n in range(1, 9)]
                + ["Filter Env", "LFO > Cutoff", "Phaser Fdbk", "Transpose"])
QLINKS = ["Cutoff", "Space", "XY Strip", "Preset", "Pick Mode", "Change Every", "Stack", "Change Chance",
          "Rnd Pitch", "Rnd Octave", "Arp Mode", "Arp Rate", "Dice Amount", "Delay Mix", "Reverb Mix", "Output"]
THEME = {"kit": "mpc-red", "accent": "ff8a5cff", "background": "ff0a0818", "text": "fff0f0ff", "muted": "ffa8a0d8"}
COLS = [CYAN, MAGENTA, GOLD]

# layout (left half; the XY block owns x >= 790)
SYSTEM = (14, 66, 780, 304)
TILE_W, TILE_H, TILE_X0, TILE_Y0, GAP = 184, 108, 24, 78, 6
ORBIT = (14, 312, 780, 452)
OC_X, OC_Y, OC_R = 96, 382, 52
ARP = (14, 460, 780, 576)
STEP_X, STEP_Y, STEP_W, STEP_H = 26, 488, 46, 40
DICE = [("Dice Slots", "SLOTS"), ("Dice Variation", "VARY"), ("Dice FX", "FX"), ("Dice All", "ALL")]


def tile(s):
    r, c = divmod(s, 4)
    return TILE_X0 + c * (TILE_W + GAP), TILE_Y0 + r * (TILE_H + GAP)


def orbit_boxes():
    out = []
    for k in range(24):
        a = 2 * math.pi * k / 24 - math.pi / 2
        out.append((int(OC_X + OC_R * math.cos(a)) - 9, int(OC_Y + OC_R * math.sin(a)) - 9, 18, 18))
    return out


def perform(P):
    c = [nk.value("preset", P("Preset"), 330, 40, 220, 22, 15, GOLD, "left verticallyCentred")]
    for k, (name, lab) in enumerate(DICE):
        c.append(nk.toggle("dice %d" % k, P(name), "dice%d_on.png" % k, "dice%d_off.png" % k, 556 + k * 56, 8, 56, 50))
    for s in range(8):
        x, y = tile(s)
        c += nk.film_strip("planet %d" % s, "planet%d_" % s, P("Vis Slot %d" % (s + 1)), 8, x + 4, y + 4, 48, 48, first=1)
        c.append(nk.toggle("son %d" % s, P("S%d On" % (s + 1)), "son%d.png" % s, "soff%d.png" % s, x + 128, y + 6, 52, 32))
        c.append(nk.value("ssnd %d" % s, P("S%d Sound" % (s + 1)), x + 6, y + 54, TILE_W - 12, 26, 15, nk.WHITE, "left verticallyCentred"))
        c.append(nk.value("sinf %d" % s, P("S%d Info" % (s + 1)), x + 6, y + 80, TILE_W - 12, 22, 11, PLANET[s], "left verticallyCentred"))
    # orbit: a comet steps round on every hit; the core shows the slot playing now
    c += nk.marker_strip("comet", "comet.png", P("Vis Orbit"), 24, orbit_boxes()[1:] + [orbit_boxes()[0]])
    c += nk.film_strip("now", "now", P("Vis Now"), 9, OC_X - 24, OC_Y - 24, 48, 48, first=1)
    fields = [("PICK MODE", "Pick Mode", 200, 156), ("CHANGE EVERY", "Change Every", 370, 140), ("STACK", "Stack", 524, 70),
              ("CHANCE", "Change Chance", 600, 90)]
    for cap, name, x, w in fields:
        c.append(nk.text("cap %s" % name, cap, x, 326, w, 18, 12, CYAN))
        c.append(nk.value("val %s" % name, P(name), x, 344, w, 32, 20, nk.WHITE, "left verticallyCentred"))
    c.append(nk.toggle("freeze", P("Freeze"), "freeze_on.png", "freeze_off.png", 200, 392, 104, 46))
    c.append(nk.toggle("arpon", P("Arp On"), "arp_on.png", "arp_off.png", 310, 392, 104, 46))
    c.append(nk.toggle("latch", P("Arp Latch"), "latch_on.png", "latch_off.png", 420, 392, 104, 46))
    c.append(nk.text("cap am", "ARP", 534, 392, 60, 18, 12, CYAN))
    c.append(nk.value("arpmode", P("Arp Mode"), 534, 410, 120, 28, 18, nk.WHITE, "left verticallyCentred"))
    c.append(nk.value("arprate", P("Arp Rate"), 660, 410, 110, 28, 18, GOLD, "left verticallyCentred"))
    # arp lane
    for i in range(16):
        x = STEP_X + i * STEP_W
        c.append(nk.value("step %d" % i, P("Arp Step %d" % (i + 1)), x, STEP_Y, STEP_W - 2, STEP_H, 10, nk.WHITE))
    c += nk.marker_strip("arphead", "arphead.png", P("Vis Arp"), 17,
                         [(STEP_X + i * STEP_W, STEP_Y + STEP_H + 2, STEP_W - 2, 12) for i in range(16)])
    c.append(nk.text("hint2", "PLAY PADS / KEYS - EVERY NOTE CAN PICK A NEW PLANET.  F2 SLOTS  F3 PICK + VARY + DICE  F5 ARP + PATTERN",
                     14, 584, 770, 30, 12, (220, 214, 255)))
    c += nk.xy_block(P, COLS, "Cutoff", "Space", "X  CUTOFF", "Y  SPACE", meters="out", envs=False,
                     hint="Q1 CUTOFF   Q2 SPACE   Q3 XY STRIP   Q4 PRESET   Q13 DICE AMT")
    return c


# ---------------------------------------------------------------- F5 STEPS (v1.2)
STEP_TYPES = [("REST", (90, 84, 120)), ("ON", CYAN), ("ACCENT", MAGENTA), ("TIE", VIOLET), ("OCT +", GOLD), ("OCT -", (255, 140, 72)),
              ("RATCHET", (130, 236, 140)), ("FIFTH", (255, 120, 190))]
BLK_W, BLK_H, BLK_X0, BLK_GAP = 146, 168, 24, 10
LANE_Y = (174, 392)
STEPS_QLINKS = ["Arp Step %d" % i for i in (13, 14, 15, 16, 9, 10, 11, 12, 5, 6, 7, 8, 1, 2, 3, 4)]   # Q13-16 = top row on the MPC


def block_xy(i):
    lane, k = divmod(i, 8)
    return BLK_X0 + k * (BLK_W + BLK_GAP), LANE_Y[lane]


def steps(P):
    c = [nk.toggle("s arp", P("Arp On"), "arp_on.png", "arp_off.png", 22, 62, 104, 46),
         nk.text("s tapcap", "TAP MODE", 140, 30, 240, 30, 22, CYAN),
         nk.button("s mode0", "mode0_on.png", "mode0_off.png", P("Step Tap Mode"), 0, 2, 136, 62, 150, 46),
         nk.button("s mode1", "mode1_on.png", "mode1_off.png", P("Step Tap Mode"), 1, 2, 290, 62, 150, 46)]
    c.append(nk.kit_knob("Arp Rate", "knobUniMenu", P("Arp Rate"), 690, 26))
    c.append(nk.kit_knob("Arp Steps", "knobUni", P("Arp Steps"), 985, 26))
    for i in range(16):
        x, y = block_xy(i)
        c += nk.film_strip("blk %d" % i, "blk_", P("Vis Step %d" % (i + 1)), 24, x, y, BLK_W, BLK_H)
    # on top of the blocks: an invisible toggle, whose every change is one tap (not a ResetOnGestureEnd button: the MPC
    # presses those twice per touch, see stepTapped in Constellation.cpp)
    for i in range(16):
        x, y = block_xy(i)
        c.append(nk.button("tap %d" % i, "blank.png", "blank.png", P("Step Tap %d" % (i + 1)), 1, 1, x, y, BLK_W, BLK_H))
    c.append(nk.text("s hint", "ON / OFF: A TAP MUTES OR UNMUTES A STEP     CYCLE: EACH TAP = NEXT STEP TYPE     Q1-Q16 TURN THE STEPS",
                     22, 586, 1240, 34, 22, (220, 214, 255)))
    return c


def make_step_images(out, bg=None):
    from PIL import Image, ImageDraw
    if bg is None:
        bg = galaxy(9, darken=120, spiral=False)
    nk.split_text(bg, (24, 4), "STEP SEQUENCER", 26, MAGENTA, split=2)
    for lane in range(2):
        x0, y0 = BLK_X0 - 10, LANE_Y[lane] - 30
        nk.panel(bg, (x0, y0, x0 + 8 * (BLK_W + BLK_GAP) + 10, y0 + BLK_H + 40), VIOLET if lane == 0 else MAGENTA, fill_alpha=120, radius=14)
        for k in range(8):
            x, _ = block_xy(lane * 8 + k)
            nk.split_text(bg, (x + 6, y0 + 6), "%02d" % (lane * 8 + k + 1), 14, GOLD if k % 4 == 0 else (200, 190, 255), split=0)
    nk.save(bg, out, "bg_steps.png")
    for m, lab in enumerate(["ON / OFF", "CYCLE"]):
        nk.pill(out, "mode%d_on.png" % m, 150, 46, CYAN, lab, True, 15)
        nk.pill(out, "mode%d_off.png" % m, 150, 46, CYAN, lab, False, 15)
    for state in range(3):          # 0 normal, 1 playing now, 2 past the pattern length
        for t, (lab, col) in enumerate(STEP_TYPES):
            im = Image.new("RGBA", (BLK_W, BLK_H), (0, 0, 0, 0))
            d = ImageDraw.Draw(im)
            dim = state == 2
            c = tuple(int(v * (0.32 if dim else 1.0)) for v in col)
            on = t != 0
            fill = c + ((70 if on else 20) if not dim else 30,)
            if state == 1:
                g = Image.new("RGBA", (BLK_W, BLK_H), (0, 0, 0, 0))
                ImageDraw.Draw(g).rounded_rectangle((4, 4, BLK_W - 5, BLK_H - 5), 16, outline=(255, 255, 255, 255), width=6)
                im.alpha_composite(nk.glow(g, 6, 1.2))
            d.rounded_rectangle((6, 6, BLK_W - 7, BLK_H - 7), 14, fill=fill, outline=(255, 255, 255, 255) if state == 1 else c + (255,), width=3 if on else 2)
            # a pictogram of the step type
            cx, cy = BLK_W // 2, BLK_H // 2 - 14
            pc = c + (255,)
            if t == 0:
                d.line((cx - 22, cy, cx + 22, cy), fill=pc, width=4)
            elif t == 1:
                d.rounded_rectangle((cx - 20, cy - 20, cx + 20, cy + 20), 6, fill=pc)
            elif t == 2:
                d.polygon([(cx, cy - 28), (cx + 26, cy + 20), (cx - 26, cy + 20)], fill=pc)
            elif t == 3:
                d.rounded_rectangle((cx - 44, cy - 10, cx + 44, cy + 10), 8, fill=pc)
            elif t in (4, 5):
                up = t == 4
                d.polygon([(cx, cy - 26 if up else cy + 26), (cx + 24, cy + (2 if up else -2)), (cx - 24, cy + (2 if up else -2))], fill=pc)
                d.rectangle((cx - 8, cy + (2 if up else -24), cx + 8, cy + (24 if up else -2)), fill=pc)
            elif t == 6:
                for k in range(3):
                    d.rounded_rectangle((cx - 30 + k * 22, cy - 18, cx - 16 + k * 22, cy + 18), 4, fill=pc)
            else:
                d.ellipse((cx - 24, cy - 24, cx - 2, cy - 2), fill=pc); d.ellipse((cx + 2, cy + 2, cx + 24, cy + 24), fill=pc)
            d.text((BLK_W // 2, BLK_H - 34), lab, fill=(255, 255, 255, 255) if not dim else (120, 116, 140, 255), font=nk.font(20 if len(lab) < 7 else 17), anchor="mm")
            nk.save(im, out, "blk_%02d.png" % (state * 8 + t))


def galaxy(seed, darken=0, spiral=True):
    """Original nebula: soft colour clouds, a faint spiral arm, a star field."""
    from PIL import Image, ImageDraw, ImageFilter
    rnd = random.Random(seed)
    W, H = nk.W, nk.H
    im = Image.new("RGBA", (W, H), (8, 6, 22, 255))
    clouds = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(clouds)
    for _ in range(26):
        col = rnd.choice([VIOLET, MAGENTA, CYAN, (60, 40, 160), (120, 30, 110)])
        x, y, r = rnd.randint(-100, W + 100), rnd.randint(-80, H + 80), rnd.randint(80, 260)
        d.ellipse((x - r, y - int(r * 0.6), x + r, y + int(r * 0.6)), fill=col + (rnd.randint(18, 46),))
    if spiral:
        cx, cy = W * 0.62, H * 0.48
        for arm in range(2):
            pts = []
            for k in range(220):
                t = k / 30.0
                a = t + arm * math.pi
                rr = 18 * math.exp(0.32 * t)
                pts.append((cx + rr * math.cos(a) * 1.6, cy + rr * math.sin(a) * 0.7))
            d.line(pts, fill=(200, 170, 255, 40), width=26)
    im.alpha_composite(clouds.filter(ImageFilter.GaussianBlur(48)))
    stars = Image.new("RGBA", (W, H), (0, 0, 0, 0))
    d = ImageDraw.Draw(stars)
    for _ in range(900):
        x, y = rnd.random() * W, rnd.random() * H
        b = rnd.random() ** 3
        r = 0.5 + 1.6 * b
        d.ellipse((x - r, y - r, x + r, y + r), fill=STARWHITE + (int(90 + 165 * b),))
    im.alpha_composite(nk.glow(stars, 2, 0.8))
    if darken:
        im.alpha_composite(Image.new("RGBA", (W, H), (6, 5, 16, darken)))
    nk.vignette(im, 150)
    return im


def planet_img(size, col, bright):
    """A small ringed planet; bright 0..1 lifts its glow."""
    from PIL import Image, ImageDraw
    im = Image.new("RGBA", (size, size), (0, 0, 0, 0))
    d = ImageDraw.Draw(im)
    r = size * 0.27
    cx = cy = size / 2
    body = tuple(int(c * (0.45 + 0.55 * bright)) for c in col)
    d.ellipse((cx - r, cy - r, cx + r, cy + r), fill=body + (255,))
    d.ellipse((cx - r * 0.6, cy - r * 0.75, cx + r * 0.1, cy - r * 0.1), fill=tuple(min(255, c + 60) for c in body) + (int(120 + 100 * bright),))
    d.ellipse((cx - r * 1.75, cy - r * 0.42, cx + r * 1.75, cy + r * 0.42), outline=STARWHITE + (int(110 + 145 * bright),), width=2)
    d.ellipse((cx - r * 0.98, cy - r * 0.98, cx + r * 0.98, cy + r * 0.2), fill=body + (255,))   # the ring passes behind the top
    return nk.glow(im, 3 + int(6 * bright), 0.4 + 1.2 * bright) if bright > 0 else im


def make_images(out):
    from PIL import Image, ImageDraw
    bg = galaxy(7)
    nk.logo(bg, (18, -4), "CONSTELLATION", 38, (MAGENTA, CYAN))
    nk.split_text(bg, (20, 42), "ONE-SHOT RANDOMISER  BY ECHOSCAPE", 12, (210, 196, 255), split=0)
    nk.panel(bg, SYSTEM, VIOLET, title=None, fill_alpha=150)
    for s in range(8):
        x, y = tile(s)
        nk.panel(bg, (x, y, x + TILE_W, y + TILE_H), PLANET[s], fill_alpha=170, radius=12, width=2)
        bg.alpha_composite(planet_img(48, PLANET[s], 0.0), (x + 4, y + 4))
        nk.split_text(bg, (x + 58, y + 14), "PLANET %d" % (s + 1), 13, PLANET[s], split=0)
    nk.panel(bg, ORBIT, CYAN, title=None, fill_alpha=150)
    ring = Image.new("RGBA", bg.size, (0, 0, 0, 0))
    d = ImageDraw.Draw(ring)
    d.ellipse((OC_X - OC_R, OC_Y - OC_R, OC_X + OC_R, OC_Y + OC_R), outline=(150, 130, 255, 160), width=2)
    d.ellipse((OC_X - 30, OC_Y - 30, OC_X + 30, OC_Y + 30), fill=(40, 24, 80, 220), outline=GOLD + (200,), width=2)
    bg.alpha_composite(nk.glow(ring, 4, 0.8))
    nk.split_text(bg, (OC_X, ORBIT[3] - 12), "ORBIT", 11, CYAN, anchor="mm", split=0)
    nk.panel(bg, ARP, MAGENTA, title="ARP", title_size=14, fill_alpha=150)
    for i in range(16):
        x = STEP_X + i * STEP_W
        nk.panel(bg, (x, STEP_Y, x + STEP_W - 2, STEP_Y + STEP_H), MAGENTA if i % 4 == 0 else VIOLET, fill_alpha=190, radius=6, width=1)
    nk.xy_block_images(out, bg, COLS, "CUTOFF", "SPACE", meters="out", envs=False)
    nk.save(bg, out, "bg_perform.png")
    pages = galaxy(8, darken=110, spiral=False)
    nk.logo(pages, (1000, -4), "CONSTELLATION", 26, (MAGENTA, CYAN))
    nk.save(pages, out, "bg_pages.png")

    for k, (_, lab) in enumerate(DICE):
        nk.pill(out, "dice%d_on.png" % k, 56, 50, GOLD, lab, True, 11)
        nk.pill(out, "dice%d_off.png" % k, 56, 50, GOLD, lab, False, 11)
    for s in range(8):
        nk.pill(out, "son%d.png" % s, 52, 32, PLANET[s], "ON", True, 13)
        nk.pill(out, "soff%d.png" % s, 52, 32, PLANET[s], "OFF", False, 13)
        for k in range(1, 8):
            nk.save(planet_img(48, PLANET[s], k / 7.0), out, "planet%d_%02d.png" % (s, k))
    for name, col, lab in [("freeze", CYAN, "FREEZE"), ("arp", MAGENTA, "ARP"), ("latch", VIOLET, "LATCH")]:
        nk.pill(out, "%s_on.png" % name, 104, 46, col, lab, True, 16)
        nk.pill(out, "%s_off.png" % name, 104, 46, col, lab, False, 16)
    comet = Image.new("RGBA", (18, 18), (0, 0, 0, 0))
    ImageDraw.Draw(comet).ellipse((4, 4, 14, 14), fill=GOLD + (255,))
    nk.save(nk.glow(comet, 4, 1.4), out, "comet.png")
    for s in range(8):
        im = Image.new("RGBA", (48, 48), (0, 0, 0, 0))
        ImageDraw.Draw(im).text((24, 25), str(s + 1), fill=PLANET[s] + (255,), font=nk.font(30, "display"), anchor="mm")
        nk.save(nk.glow(im, 4, 1.0), out, "now%02d.png" % (s + 1))
    head = Image.new("RGBA", (STEP_W - 2, 12), (0, 0, 0, 0))
    ImageDraw.Draw(head).rounded_rectangle((4, 3, STEP_W - 7, 9), 3, fill=GOLD + (255,))
    nk.save(nk.glow(head, 3, 1.0), out, "arphead.png")
    make_step_images(out)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--sdk", required=True)
    ap.add_argument("--basic", action="store_true")
    ap.add_argument("--out", default=None)
    ap.add_argument("--preview", default=None)
    a = ap.parse_args()
    custom = [dict(name="PERFORM", key=0, sub=0, build=perform, qlinks=QLINKS),
              dict(name="STEPS", key=4, sub=1, build=steps, qlinks=STEPS_QLINKS)]
    dest = nk.build(PROJECT, a.sdk, PAGES, FN, custom, THEME, make_images, DYNAMIC, BIPOLAR, out=a.out, basic=a.basic)
    if a.preview and not a.basic:
        nk.preview(dest, "PERFORM", a.preview)


if __name__ == "__main__":
    main()
