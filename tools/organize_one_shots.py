#!/usr/bin/env python3
"""
organize_one_shots.py - sort a folder of one-shots into CONSTELLATION's category folders (by ECHOSCAPE)

  python organize_one_shots.py  "C:\\path\\to\\my one shots"  "E:\\Constellation Samples"

What it does
  * finds every .wav under the source folder (sub-folders included)
  * leaves out drums and loops (kick, snare, hat, clap, perc, "loop", "120bpm" ...)
  * sorts each sound into a category from its file and folder names:
        Bass  Lead  Pluck  Pad  Keys  Bell  Chord  Arp  Brass  Strings  Guitar  Vocal  Synth  FX  Other
  * detects each sound's pitch (YIN on the audio, cross-checked with any key in the file name such as
    "(C)", "- F#", "(G6)", "Amin") and writes it to  constellation_index.txt  so Constellation plays every
    one-shot in tune without analysing it on the MPC
  * COPIES the files (your originals are never moved or changed) into
        <dest>\\<Category>\\<Pack name>\\<file>.wav

Copy the result to the MPC as either
  <MPC drive>\\Constellation Samples\\            (recommended), or
  <MPC drive>\\VST2 Plugins\\ECHOSCAPE - VST - Constellation\\Content\\Samples\\

Options
  --dry-run       only print what would happen
  --move-none     (default) copy files
  --keep-drums    also copy drum hits (into "Other")
  --jobs N        worker processes (default: all cores)

Needs Python 3.8+. Uses numpy if it is installed (much faster); works without it.
"""
import argparse
import math
import os
import re
import shutil
import struct
import sys

try:
    import numpy as np
except Exception:          # numpy is optional
    np = None

CATEGORIES = ["Bass", "Lead", "Pluck", "Pad", "Keys", "Bell", "Chord", "Arp", "Brass", "Strings", "Guitar", "Vocal", "Synth", "FX", "Other"]

# checked in this order: the first category with a keyword hit wins (so "Bass Pluck" is Bass, "Piano Chord" is Chord)
KEYWORDS = [
    ("Vocal", ["vocal", "vox", "voice", "voces", "choir", "chant", "sing", "adlib", "ahh", "ooh"]),
    ("Bass", ["bass", "808", "sub", "reese", "low end"]),
    ("Chord", ["chord", "chords", "stab", "stabs"]),
    ("Arp", ["arp", "arpeggio", "sequence", "seq"]),
    ("Pluck", ["pluck", "plucks", "pizz", "pizzicato", "kalimba", "koto", "harp", "zither", "dulcimer", "mbira"]),
    ("Bell", ["bell", "bells", "chime", "glock", "glockenspiel", "celesta", "music box", "musicbox", "mallet", "marimba", "vibraphone",
              "vibes", "xylo", "xylophone", "steel pan", "tuning fork", "tine"]),
    ("Keys", ["key", "keys", "keyz", "keyboard", "piano", "rhodes", "ep", "e-piano", "epiano", "wurli", "wurlitzer", "organ", "clav", "clavinet", "harpsichord"]),
    ("Pad", ["pad", "pads", "atmos", "atmosphere", "ambient", "ambience", "drone", "texture", "swell", "evolving", "space"]),
    ("Brass", ["brass", "horn", "horns", "trumpet", "sax", "saxophone", "trombone", "tuba", "brassy"]),
    ("Strings", ["string", "strings", "violin", "cello", "viola", "orchestra", "orch", "orchestral", "ensemble"]),
    ("Guitar", ["guitar", "gtr", "nylon", "strum", "acoustic", "banjo", "sitar", "ukulele", "uke"]),
    ("Lead", ["lead", "leads", "solo", "whistle", "flute", "ocarina", "recorder"]),
    ("FX", ["fx", "sfx", "riser", "impact", "sweep", "noise", "laser", "zap", "downlifter", "uplifter", "transition", "whoosh", "foley",
            "alarm", "siren", "glitch", "reverse", "rev"]),
    ("Synth", ["synth", "synths", "saw", "square", "fm", "analog", "analogue", "poly", "juno", "moog", "moogy", "prophet", "ob", "oberheim",
               "jupiter", "dx7", "korg", "roland", "reso", "instr", "tone", "tonal"]),
]
DRUMS = ["kick", "snare", "hat", "hats", "hihat", "hi-hat", "clap", "claps", "rim", "rimshot", "perc", "percussion", "shaker", "tom", "toms",
         "crash", "ride", "cymbal", "snap", "conga", "bongo", "tamb", "tambourine", "cowbell", "drum", "drums", "openhat", "closedhat", "oh", "ch"]
LOOP_RE = re.compile(r"(\bloop\b|\d{2,3}\s*bpm\b|\bbpm\s*\d{2,3})", re.I)

NOTE_PC = {"c": 0, "d": 2, "e": 4, "f": 5, "g": 7, "a": 9, "b": 11}
NOTE_NAMES = ["C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"]


def words(s):
    return re.findall(r"[a-z0-9#\-]+", s.lower().replace("_", " "))


def has_kw(text, kws):
    t = " " + " ".join(words(text)) + " "
    for k in kws:
        if (" " + k + " ") in t:
            return True
        # also catch run-together names like LEADSYNTH or "PADS3"
        if len(k) >= 4 and re.search(r"(?<![a-z])" + re.escape(k) + r"[a-z]{0,2}\d*(?![a-z])", t):
            return True
    return False


def categorize(stem, rel_dirs):
    """File name first (most specific), then folders from nearest to the pack folder."""
    for text in [stem] + list(reversed(rel_dirs)):
        for cat, kws in KEYWORDS:
            if has_kw(text, kws):
                return cat
    return "Other"


def is_drum(stem, rel_dirs):
    return has_kw(stem, DRUMS) or any(has_kw(d, ["drums", "drum kit", "drum one shots"]) for d in rel_dirs)


def key_from_name(stem):
    """Pitch class (0-11) and optional octave from tokens like (C), - F#, (G6), Amin, Bb_maj; None if absent."""
    s = stem.replace("\u266f", "#").replace("\u266d", "b").replace("_", " ")
    tail = len(s.rstrip(" )]}"))
    cands = []
    for m in re.finditer(r"(?<![A-Za-z0-9])([A-G])([#b]?)(-?\d)?(m|min|minor|maj|major)?(?![A-Za-z0-9#])", s):
        letter, acc, octv, qual = m.groups()
        before = s[max(0, m.start() - 2):m.start()]
        strong = bool(acc or octv or qual) or m.end() >= tail or before.endswith("(") or before.endswith("[") or before == "- "
        if strong:
            cands.append((letter, acc, octv))
    if not cands:
        return None
    letter, acc, octv = cands[-1]                      # the key is usually at the end of the name
    pc = (NOTE_PC[letter.lower()] + (1 if acc == "#" else -1 if acc == "b" else 0)) % 12
    return pc, (int(octv) if octv not in (None, "") else None)


# ---------------------------------------------------------------- WAV reading (PCM 8/16/24/32, float 32/64)
def read_wav_mono(path, max_seconds=4.0):
    with open(path, "rb") as f:
        data = f.read()
    if data[:4] != b"RIFF" or data[8:12] != b"WAVE":
        return None, 0
    pos, fmt, raw = 12, None, None
    while pos + 8 <= len(data):
        cid, size = data[pos:pos + 4], struct.unpack("<I", data[pos + 4:pos + 8])[0]
        body = data[pos + 8:pos + 8 + size]
        if cid == b"fmt ":
            fmt = struct.unpack("<HHIIHH", body[:16])
            if fmt[0] == 0xFFFE and len(body) >= 26:
                fmt = (struct.unpack("<H", body[24:26])[0],) + fmt[1:]
        elif cid == b"data":
            raw = body
        pos += 8 + size + (size & 1)
    if not fmt or raw is None:
        return None, 0
    tag, ch, rate, _, _, bits = fmt
    bps = bits // 8
    if ch < 1 or bps < 1:
        return None, 0
    frames = min(len(raw) // (bps * ch), int(rate * max_seconds))
    raw = raw[:frames * bps * ch]
    if np is not None:
        if tag == 3 and bits == 32:
            x = np.frombuffer(raw, "<f4").astype(np.float64)
        elif tag == 3 and bits == 64:
            x = np.frombuffer(raw, "<f8")
        elif bits == 16:
            x = np.frombuffer(raw, "<i2") / 32768.0
        elif bits == 24:
            b = np.frombuffer(raw, np.uint8).reshape(-1, 3).astype(np.int32)
            x = ((b[:, 0] << 8 | b[:, 1] << 16 | b[:, 2] << 24) >> 8) / 8388608.0
        elif bits == 32:
            x = np.frombuffer(raw, "<i4") / 2147483648.0
        elif bits == 8:
            x = (np.frombuffer(raw, np.uint8).astype(np.float64) - 128) / 128.0
        else:
            return None, 0
        x = x.reshape(-1, ch).mean(axis=1)
        return x, rate
    # pure python
    out = []
    step = bps * ch
    for i in range(frames):
        acc = 0.0
        for c in range(ch):
            o = i * step + c * bps
            if tag == 3 and bits == 32:
                v = struct.unpack("<f", raw[o:o + 4])[0]
            elif tag == 3 and bits == 64:
                v = struct.unpack("<d", raw[o:o + 8])[0]
            elif bits == 16:
                v = struct.unpack("<h", raw[o:o + 2])[0] / 32768.0
            elif bits == 24:
                v = int.from_bytes(raw[o:o + 3], "little", signed=True) / 8388608.0
            elif bits == 32:
                v = struct.unpack("<i", raw[o:o + 4])[0] / 2147483648.0
            else:
                v = (raw[o] - 128) / 128.0
            acc += v
        out.append(acc / ch)
    return out, rate


# ---------------------------------------------------------------- pitch (YIN)
def yin_window(x, rate, start, W, fmin=30.0, fmax=1500.0):
    maxlag = min(int(rate / fmin), W - 1)
    minlag = max(2, int(rate / fmax))
    if np is not None:
        seg = np.asarray(x[start:start + W + maxlag], dtype=np.float64)
        if len(seg) < W + maxlag:
            return None, 1.0
        seg = seg - seg.mean()
        # difference function via cumulative energy and FFT cross-correlation
        n = 1 << int(math.ceil(math.log2(2 * (W + maxlag))))
        fa = np.fft.rfft(seg, n)
        fb = np.fft.rfft(seg[:W], n)
        corr = np.fft.irfft(fa * np.conj(fb), n)[:maxlag + 1]
        e = np.cumsum(seg ** 2)
        e0 = e[W - 1]
        et = np.array([e[t + W - 1] - (e[t - 1] if t > 0 else 0.0) for t in range(maxlag + 1)])
        d = e0 + et - 2 * corr
        d[0] = 0
    else:
        seg = x[start:start + W + maxlag]
        if len(seg) < W + maxlag:
            return None, 1.0
        d = [0.0] * (maxlag + 1)
        for t in range(1, maxlag + 1):
            s = 0.0
            for i in range(0, W, 2):                    # every other sample keeps pure Python bearable
                q = seg[i] - seg[i + t]
                s += q * q
            d[t] = s
    cm = [1.0] * (maxlag + 1)
    run = 0.0
    for t in range(1, maxlag + 1):
        run += float(d[t])
        cm[t] = float(d[t]) * t / run if run > 0 else 1.0
    best = -1
    for t in range(minlag, maxlag):
        if cm[t] < 0.12:
            while t + 1 < maxlag and cm[t + 1] < cm[t]:
                t += 1
            best = t
            break
    if best < 0:
        t = min(range(minlag, maxlag), key=lambda k: cm[k])
        if cm[t] > 0.35:
            return None, cm[t]
        best = t
    # octave-error guard: if a half / third / quarter of the lag is nearly as periodic, that is the real pitch
    for k in (4, 3, 2):
        t2 = int(round(best / k))
        if t2 < minlag + 1:
            continue
        lo, hi = max(minlag, t2 - 2), min(maxlag - 1, t2 + 2)
        tk = min(range(lo, hi + 1), key=lambda q: cm[q])
        if cm[tk] < min(0.2, cm[best] + 0.08):
            best = tk
            break
    tt = float(best)
    if 1 < best < maxlag:
        y0, y1, y2 = cm[best - 1], cm[best], cm[best + 1]
        den = y0 - 2 * y1 + y2
        if abs(den) > 1e-12:
            tt += 0.5 * (y0 - y2) / den
    return rate / tt, cm[best]


def detect_pitch(x, rate):
    """Median of several YIN windows after the attack. Returns (midi float, confidence 0..1) or (None, 0)."""
    n = len(x)
    if n < 4096:
        return None, 0.0
    if np is not None:
        ax = np.abs(np.asarray(x[: min(n, int(rate))]))
        pk = float(ax.max()) if len(ax) else 0.0
        if pk < 1e-3:
            return None, 0.0
        a = int(np.argmax(ax >= pk * 0.3))
        W = 2048
    else:
        # decimate by 2 for speed
        x = [0.5 * (x[i] + x[i + 1]) for i in range(0, n - 1, 2)]
        rate //= 2
        n = len(x)
        pk = max(abs(v) for v in x[: min(n, rate)])
        if pk < 1e-3:
            return None, 0.0
        a = next((i for i, v in enumerate(x) if abs(v) >= pk * 0.3), 0)
        W = 1024
    hops = [0.04, 0.12, 0.25, 0.45]
    res = []
    for h in hops:
        s = a + int(rate * h)
        if s + W + int(rate / 30.0) >= n:
            break
        hz, ap = yin_window(x, rate, s, W)
        if hz:
            res.append((69 + 12 * math.log2(hz / 440.0), ap))
    if not res:
        return None, 0.0
    # cluster by pitch class+octave, keep the largest group
    res.sort()
    groups = []
    for m, ap in res:
        if groups and abs(m - groups[-1][-1][0]) < 0.6:
            groups[-1].append((m, ap))
        else:
            groups.append([(m, ap)])
    g = max(groups, key=len)
    mids = sorted(m for m, _ in g)
    midi = mids[len(mids) // 2]
    conf = max(0.0, 1.0 - min(ap for _, ap in g) * 3) * (len(g) / len(res))
    return midi, conf


def hps_pitch(x, rate):
    """Harmonic product spectrum: a second opinion for chords and noisy sounds (numpy only)."""
    if np is None:
        return None
    x = np.asarray(x)
    pk = np.abs(x[: int(rate)]).max() if len(x) else 0
    if pk < 1e-3:
        return None
    a = int(np.argmax(np.abs(x) >= pk * 0.3)) + int(rate * 0.05)
    seg = x[a:a + 32768]
    if len(seg) < 8192:
        return None
    seg = seg * np.hanning(len(seg))
    n = 1 << 16
    X = np.abs(np.fft.rfft(seg, n))
    h = X.copy()
    for k in (2, 3, 4):
        d = X[::k]
        h[: len(d)] *= d
    fr = np.fft.rfftfreq(n, 1.0 / rate)
    m = (fr > 40) & (fr < 1200)
    i = np.argmax(h * m)
    return 69 + 12 * math.log2(fr[i] / 440.0) if fr[i] > 0 else None


def decide_root(midi, conf, name_key, category="Other"):
    """Combine the detected pitch with any key in the name. Returns (root midi, source tag)."""
    if midi is not None and category != "Bass":
        while midi < 36:                               # sub-octave detections outside Bass: lift into range (same note)
            midi += 12
    sure = midi is not None and conf >= 0.85
    if midi is not None and not sure:
        midi = float(round(midi))                      # unsure: assume the pack is tuned to A440
    if name_key is None:
        return (midi, "audio") if midi is not None else (None, "none")
    pc, octv = name_key
    if midi is None:
        base = 60 + pc if octv is None else max(24, min(96, (octv + 1) * 12 + pc))
        return float(base), "name"
    if round(midi) % 12 == pc:
        return midi, "audio+name"                      # agree: keep the exact (fine-tuned) audio value
    if sure:
        return midi, "audio"                           # a clean, confident pitch beats a label
    best = min((round(midi) + k for k in range(-6, 7)), key=lambda m: (m % 12 != pc, abs(m - midi)))
    return float(best), "name"


def analyse(job):
    src, rel = job
    stem = os.path.splitext(os.path.basename(src))[0]
    try:
        x, rate = read_wav_mono(src)
    except Exception:
        x, rate = None, 0
    midi, conf = (detect_pitch(x, rate) if x is not None and rate else (None, 0.0))
    if x is not None and rate and (midi is None or conf < 0.5):
        h = hps_pitch(x, rate)
        if h is not None:
            midi, conf = h, 0.6
    root, how = decide_root(midi, conf, key_from_name(stem), rel.split(os.sep)[0])
    return src, rel, root, how, conf


def main():
    ap = argparse.ArgumentParser(description="Sort one-shots into Constellation category folders and detect their pitch.")
    ap.add_argument("source")
    ap.add_argument("dest", nargs="?", default=None)
    ap.add_argument("--dry-run", action="store_true")
    ap.add_argument("--keep-drums", action="store_true")
    ap.add_argument("--keep-loops", action="store_true")
    ap.add_argument("--jobs", type=int, default=0)
    a = ap.parse_args()
    src_root = os.path.abspath(a.source)
    dest = os.path.abspath(a.dest or os.path.join(os.path.dirname(src_root), "Constellation Samples"))
    if dest.startswith(src_root + os.sep):
        sys.exit("The destination must not be inside the source folder.")

    jobs, skipped = [], {"drums": 0, "loops": 0, "not wav": 0}
    for dirpath, dirnames, filenames in os.walk(src_root):
        dirnames[:] = [d for d in dirnames if not d.startswith(".") and d != "__MACOSX"]
        rel_dir = os.path.relpath(dirpath, src_root)
        rel_dirs = [] if rel_dir == "." else rel_dir.split(os.sep)
        for fn in filenames:
            if fn.startswith("._"):
                continue
            if not fn.lower().endswith(".wav"):
                if fn.lower().endswith((".aif", ".aiff", ".flac", ".mp3", ".m4a", ".ogg")):
                    skipped["not wav"] += 1
                continue
            stem = os.path.splitext(fn)[0]
            if not a.keep_drums and is_drum(stem, rel_dirs):
                skipped["drums"] += 1
                continue
            if not a.keep_loops and LOOP_RE.search(stem) and not has_kw(stem, ["one shot", "oneshot"]):
                skipped["loops"] += 1
                continue
            cat = categorize(stem, rel_dirs)
            pack = rel_dirs[0] if rel_dirs else "Loose"
            pack = re.sub(r'[<>:"/\\|?*]', "_", pack).strip(" .") or "Pack"
            jobs.append((os.path.join(dirpath, fn), os.path.join(cat, pack, fn)))

    print("Found %d one-shots (left out: %d drums, %d loops, %d non-WAV files)." % (len(jobs), skipped["drums"], skipped["loops"], skipped["not wav"]))
    print("Detecting pitch%s..." % ("" if np is not None else " (numpy not installed: slower)"))
    results = []
    workers = a.jobs or os.cpu_count() or 2
    if workers > 1 and len(jobs) > 8:
        from multiprocessing import Pool
        with Pool(workers) as pool:
            for i, r in enumerate(pool.imap_unordered(analyse, jobs, chunksize=4)):
                results.append(r)
                if (i + 1) % 50 == 0 or i + 1 == len(jobs):
                    print("  %d / %d" % (i + 1, len(jobs)), flush=True)
    else:
        for i, j in enumerate(jobs):
            results.append(analyse(j))
            if (i + 1) % 25 == 0:
                print("  %d / %d" % (i + 1, len(jobs)), flush=True)

    results.sort(key=lambda r: r[1].lower())
    used = set()
    lines = ["# constellation_index v1: relative path <TAB> category <TAB> root (MIDI, 60 = C3) <TAB> how the root was found"]
    counts = {}
    for src, rel, root, how, conf in results:
        base, ext = os.path.splitext(rel)
        k, final = 2, rel
        while final.lower() in used:
            final = "%s (%d)%s" % (base, k, ext)
            k += 1
        used.add(final.lower())
        cat = final.split(os.sep)[0]
        counts[cat] = counts.get(cat, 0) + 1
        lines.append("%s\t%s\t%s\t%s" % (final.replace(os.sep, "/"), cat, "%.2f" % root if root is not None else "-", how))
        if not a.dry_run:
            out = os.path.join(dest, final)
            os.makedirs(os.path.dirname(out), exist_ok=True)
            if not os.path.exists(out):
                shutil.copy2(src, out)
    if not a.dry_run:
        os.makedirs(dest, exist_ok=True)
        with open(os.path.join(dest, "constellation_index.txt"), "w", encoding="utf-8") as f:
            f.write("\n".join(lines) + "\n")
    print("\nCategories:")
    for c in CATEGORIES:
        if counts.get(c):
            print("  %-8s %d" % (c, counts[c]))
    found = sum(1 for r in results if r[2] is not None)
    print("\nPitch found for %d of %d sounds (the rest are analysed on the MPC when loaded)." % (found, len(results)))
    if a.dry_run:
        for ln in lines[1:40]:
            print("   ", ln)
    else:
        print("Done: %s" % dest)


if __name__ == "__main__":
    main()
