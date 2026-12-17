#!/usr/bin/env python3
"""apply_v12.py - adds the v1.2 screens to the finished skin in ../skins without re-running gen_ui:

  F4  MOD, MOD 2   mod matrix (8 routes) and the two mod LFOs, laid out like the generated pages
  F5  STEPS        hand-made step sequencer, now the 2nd ARP tab; PATTERN moves to the 3rd
  F6  DRIVE / CHORUS / PHASER / DELAY / REVERB   each gets its FX Preset knob

build_skins.py makes the same screens when the whole skin is regenerated with the SDK; this script is for
updating the shipped skin in place. It is safe to run more than once.

Usage:  python3 skin/apply_v12.py params.json        (params.json: index + name of every parameter,
                                                       e.g. from tests/dump_params.cpp)
"""
import json
import os
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
import build_skins as bs  # noqa: E402
import neonkit as nk  # noqa: E402
from skinlib import O, dump_pairs, get, load_pairs, setk  # noqa: E402

SKINS = os.path.join(os.path.dirname(HERE), "skins")
ROW_Y = [45, 196, 346, 497]
QB_Y = [35, 186, 336, 487]
FX_TABS = {"DRIVE": "Drive Preset", "CHORUS": "Chorus Preset", "PHASER": "Phaser Preset", "DELAY": "Delay Preset", "REVERB": "Reverb Preset"}
NEW_TABS = ("STEPS", "MOD", "MOD 2")


def kind(name):
    if name.endswith(("Preset", "Source", "Dest", "Shape", "Sync")):
        return "knobUniMenu"
    if name.endswith("Amount"):
        return "knobBi"
    return "knobUni"


def slot_xy(k):
    r, c = divmod(k, 4)
    return 23 + 320 * c, ROW_Y[r]


def qlink_of(k):
    r, c = divmod(k, 4)
    return 13 - 4 * r + c          # RowTopDown: Q13-16 are the top row


def qbounds(names):
    out = []
    for r in range(4):
        cols = [c for c in range(4) if r * 4 + c < len(names) and names[r * 4 + c] is not None]
        if cols:
            out.append("13 %d %d 127" % (QB_Y[r], 298 + 320 * max(cols)))
    return out


def grid_tab(name, names, P):
    comps = [nk.kit_knob(n, kind(n), P(n), *slot_xy(k)) for k, n in enumerate(names) if n is not None]
    t = nk.tab(name, comps, "bg_pages.png")
    setk(t, "qlinkBoundsData", qbounds(names))
    return t


def qmap(tab, sub, names, idx):
    ql = O(*[("Q-Link %d" % q, -1) for q in range(1, 17)])
    for k, n in enumerate(names):
        if n is not None:
            setk(ql, "Q-Link %d" % qlink_of(k), idx[n])
    return O(("Tab", tab), ("SubTab", sub), ("Bank Direction", "RowTopDown"), ("Q-Links", ql))


def main():
    params = json.load(open(sys.argv[1]))["params"]
    idx = {p["name"]: p["index"] for p in params}
    P = lambda n: "Parameter %d" % idx[n]
    tui_path, ql_path = os.path.join(SKINS, "TUI.json"), os.path.join(SKINS, "Q-Links.json")
    tui, ql = load_pairs(tui_path), load_pairs(ql_path)
    tabs = get(get(tui, "pageData"), "tabs")
    tabs[:] = [t for t in tabs if get(t, "tabName") not in NEW_TABS]
    mapping = get(get(ql, "Screen Mode Q-Links"), "map")
    fn = {}
    for t in tabs:
        fn[get(t, "tabName")] = (get(t, "fnKeyIndex"), get(t, "fnKeySubIndex"))

    # FX pages: the preset knob in the next free slot
    for t in tabs:
        nm = get(t, "tabName")
        if nm not in FX_TABS:
            continue
        comps = get(get(t, "componentDefinition"), "componentsData")
        comps[:] = [c for c in comps if get(get(c, "componentData"), "name") != FX_TABS[nm]]
        names = [get(get(c, "componentData"), "name") for c in comps] + [FX_TABS[nm]]
        k = len(names) - 1
        comps.append(nk.kit_knob(FX_TABS[nm], "knobUniMenu", P(FX_TABS[nm]), *slot_xy(k)))
        setk(t, "qlinkBoundsData", qbounds(names))
        key, sub = fn[nm]
        for m in mapping:
            if get(m, "Tab") == key + 1 and get(m, "SubTab") == sub + 1:
                setk(get(m, "Q-Links"), "Q-Link %d" % qlink_of(k), idx[FX_TABS[nm]])

    # PATTERN moves to F5 tab 3; its Q-Link map follows
    for t in tabs:
        if get(t, "tabName") == "PATTERN":
            setk(t, "fnKeySubIndex", 2)
    mapping[:] = [m for m in mapping if not (get(m, "Tab") == 5 and get(m, "SubTab") in (2, 3)) and not (get(m, "Tab") == 4 and get(m, "SubTab") in (4, 5))]
    pat = [n for n, cs in bs.PAGES if n == "PATTERN"]
    assert pat
    pattern_names = dict(bs.PAGES)["PATTERN"]
    mapping.append(qmap(5, 3, pattern_names, idx))

    # F5 STEPS (hand-made), right after ARP
    steps = nk.tab("STEPS", bs.steps(P), "bg_steps.png")
    setk(steps, "fnKeyIndex", 4)
    setk(steps, "fnKeySubIndex", 1)
    at = [get(t, "tabName") for t in tabs].index("ARP") + 1
    tabs.insert(at, steps)
    mapping.append(O(("Tab", 5), ("SubTab", 2), ("Bank Direction", "RowTopDown"),
                     ("Q-Links", O(*[("Q-Link %d" % (i + 1), idx[bs.STEPS_QLINKS[i]]) for i in range(16)]))))

    # F4 MOD and MOD 2, after MOTION
    at = [get(t, "tabName") for t in tabs].index("MOTION") + 1
    for k, nm in enumerate(("MOD", "MOD 2")):
        names = dict(bs.PAGES)[nm]
        t = grid_tab(nm, names, P)
        setk(t, "fnKeyIndex", 3)
        setk(t, "fnKeySubIndex", 3 + k)
        tabs.insert(at + k, t)
        mapping.append(qmap(4, 4 + k, names, idx))

    mapping.sort(key=lambda m: (get(m, "Tab"), get(m, "SubTab")))
    open(tui_path, "w").write(dump_pairs(tui) + "\n")
    open(ql_path, "w").write(dump_pairs(ql) + "\n")
    bs.make_step_images(SKINS)
    print("v1.2 screens added:", [(get(t, "tabName"), get(t, "fnKeyIndex"), get(t, "fnKeySubIndex")) for t in tabs
                                  if get(t, "fnKeyIndex") in (3, 4) or get(t, "tabName") in FX_TABS])


if __name__ == "__main__":
    main()
