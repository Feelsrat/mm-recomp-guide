#!/usr/bin/env python3
"""Validate the Hero's Journal dataset against the zeldaret/mm decompilation.

Usage (from the repository root):   python3 -I tools/data/validate.py
Exit status 0 when every check passes.

Checks
  * coverage counts: 24 masks, 52 Pieces of Heart, 4 Heart Containers, 10 songs, 6 bottles, 5 stray fairy entries,
    2 spider houses; no duplicate names
  * every SCENE_*, ACTOR_*, WEEKEVENTREG_*, SLOT_*, QUEST_*, ITEM_*, ITEM00_*, GI_* and CAP_* name used by the
    dataset, the generated C files and src/data/guide_data.c exists in mm-decomp/include, mm-decomp/src or src/guide.h
  * persistsCycle agrees with the decomp's reset rules:
      - CHECK_WEEKEVENTREG: flag listed in sPersistentCycleWeekEventRegs (src/code/z_sram_NES.c) <=> persist 1
      - CHECK_SCENE_COLLECT: flag bit set in the scene's persistent collectible mask (include/tables/scene_table.h)
        <=> persist 1
      - CHECK_STRAY_FAIRY / CHECK_SKULL_COUNT: persist 0 (counters are cleared on reset)
      - CHECK_QUEST_ITEM: persist 1; CHECK_INV_SLOT: persist 0 for the trade slots, 1 otherwise
  * learned chest checks: the scene must keep at least one persistent collectible bit (where the chest's flag lives)
  * every requirement alternative fits GUIDE_REQ_ALTS x GUIDE_REQ_TERMS
"""
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(ROOT, "tools", "data"))
import dataset  # noqa: E402

DECOMP = os.path.join(ROOT, "mm-decomp")
errors = []


def err(msg):
    errors.append(msg)


def read(path):
    with open(path, encoding="utf-8", errors="replace") as f:
        return f.read()


def decomp_identifiers():
    """All identifiers that appear in decomp headers/sources (defines, enum members, ...)."""
    ids = set()
    for sub in ("include", "src"):
        for dp, dn, fn in os.walk(os.path.join(DECOMP, sub)):
            for f in fn:
                if f.endswith((".h", ".c", ".inc")):
                    ids.update(re.findall(r"\b[A-Z][A-Z0-9_]+\b", read(os.path.join(dp, f))))
    return ids


def defined_names():
    """Names that are really defined (macro or enum member / table entry), not just used."""
    names = set()
    for dp, dn, fn in os.walk(os.path.join(DECOMP, "include")):
        for f in fn:
            if not f.endswith(".h"):
                continue
            t = read(os.path.join(dp, f))
            names.update(re.findall(r"#define\s+([A-Z][A-Z0-9_]+)", t))
            names.update(re.findall(r"^\s*(?:/\*.*?\*/\s*)?([A-Z][A-Z0-9_]+)\s*(?:=[^,\n]*)?,?\s*(?://.*)?$", t, re.M))
            names.update(re.findall(r"DEFINE_\w+\([^,]*,\s*([A-Z][A-Z0-9_]+)", t))
            names.update(re.findall(r"DEFINE_\w+\(\s*([A-Z][A-Z0-9_]+)\s*\)", t))
    return names


def persistent_weekeventregs():
    t = read(os.path.join(DECOMP, "src", "code", "z_sram_NES.c"))
    start = t.index("sPersistentCycleWeekEventRegs[")
    end = t.index("};", start)
    return set(re.findall(r"PERSISTENT_WEEKEVENTREG(?:_ALT)?\((WEEKEVENTREG_\w+)\)", t[start:end]))


def scene_persistent_collectibles():
    out = {}
    for line in read(os.path.join(DECOMP, "include", "tables", "scene_table.h")).splitlines():
        m = re.search(r"DEFINE_SCENE\(\s*\w+\s*,\s*(SCENE_\w+).*PERSISTENT_CYCLE_FLAGS_(SET\((.*)\)|NONE)\)\s*$", line)
        if not m:
            continue
        bits = set()
        if m.group(3):
            args = split_args(m.group(3))
            if len(args) != 4:
                err("cannot parse persistent flags of %s" % m.group(1))
                continue
            expr = args[3].strip()
            if not re.fullmatch(r"[0-9a-fA-Fx()<| ]+", expr):
                err("cannot parse collectible mask of %s: %s" % (m.group(1), expr))
                continue
            value = eval(expr, {"__builtins__": {}})  # digits, shifts and ors only (checked above)
            bits = {b for b in range(32) if (value >> b) & 1}
        out[m.group(1)] = bits
    return out


def split_args(s):
    depth, cur, out = 0, "", []
    for ch in s:
        if ch == "(":
            depth += 1
        elif ch == ")":
            depth -= 1
        if ch == "," and depth == 0:
            out.append(cur)
            cur = ""
        else:
            cur += ch
    out.append(cur)
    return out


def guide_caps():
    t = read(os.path.join(ROOT, "src", "guide.h"))
    return set(re.findall(r"\b(CAP_[A-Z0-9_]+)\b", t))


def main():
    ids = decomp_identifiers()
    defs = defined_names()
    caps = guide_caps()
    pers_wer = persistent_weekeventregs()
    pers_coll = scene_persistent_collectibles()
    locs = dataset.LOCATIONS

    # ---- counts ----
    def count(kind):
        return sum(1 for e in locs if e["kind"] == kind)
    expect = {"LOC_MASK": 24, "LOC_HEART_PIECE": 52, "LOC_HEART_CONTAINER": 4, "LOC_SONG": 10, "LOC_BOTTLE": 6,
              "LOC_STRAY_FAIRY": 5, "LOC_GOLD_SKULLTULA": 2}
    for k, n in expect.items():
        if count(k) != n:
            err("%s: %d entries, expected %d" % (k, count(k), n))
    names = [e["name"] for e in locs]
    for n in set(names):
        if names.count(n) > 1:
            err("duplicate location name %s" % n)
    mask_slots = {e["check"][1] for e in locs if e["kind"] == "LOC_MASK"}
    if len(mask_slots) != 24:
        err("mask slots are not 24 distinct slots")

    # ---- names exist ----
    texts = [repr(dataset.LOCATIONS), repr(dataset.QUESTS)]
    for rel in ("src/data/locations_gen.c", "src/data/quests_gen.c", "src/data/tables_gen.c", "src/data/guide_data.c",
                "src/data/data_internal.h"):
        texts.append(read(os.path.join(ROOT, rel)))
    used = set()
    for t in texts:
        used.update(re.findall(r"\b((?:SCENE|ACTOR|WEEKEVENTREG|SLOT|QUEST|ITEM|ITEM00|GI|EQUIP|UPG|PLAYER_FORM)_[A-Z0-9_]+)\b", t))
    nondecomp_ok = {"ITEM_NONE"}
    missing = sorted(n for n in used if n not in defs and n not in nondecomp_ok and not n.endswith("_"))
    for n in missing:
        err("name not defined in mm-decomp/include: %s" % n)
    used_caps = set()
    for t in texts:
        used_caps.update(re.findall(r"\b(CAP_[A-Z0-9_]+)\b", t))
    for c in sorted(used_caps - caps - {"CAP_COUNT"}):
        err("cap not in src/guide.h: %s" % c)

    # ---- persistence ----
    trade_slots = {"SLOT_TRADE_DEED", "SLOT_TRADE_KEY_MAMA", "SLOT_TRADE_COUPLE"}
    custom_persist = {"CUSTOM_SWORD_RAZOR": 0, "CUSTOM_SWORD_GILDED": 1, "CUSTOM_SHIELD_MIRROR": 1, "CUSTOM_MAGIC": 1,
                      "CUSTOM_DOUBLE_MAGIC": 1, "CUSTOM_DOUBLE_DEFENSE": 1, "CUSTOM_WALLET_ADULT": 1,
                      "CUSTOM_WALLET_GIANT": 1, "CUSTOM_QUIVER_40": 1, "CUSTOM_QUIVER_50": 1, "CUSTOM_BOMB_BAG_20": 1,
                      "CUSTOM_BOMB_BAG_30": 1, "CUSTOM_BOMB_BAG_40": 1, "CUSTOM_DEED_LAND": 0, "CUSTOM_DEED_SWAMP": 0,
                      "CUSTOM_DEED_MOUNTAIN": 0, "CUSTOM_DEED_OCEAN": 0, "CUSTOM_LETTER_TO_KAFEI": 0,
                      "CUSTOM_PENDANT": 0}
    for e in locs:
        ctype, flag = e["check"]
        p = e["persist"]
        label = e["name"]
        if ctype == "CHECK_WEEKEVENTREG":
            if flag not in ids:
                err("%s: unknown flag %s" % (label, flag))
            want = 1 if flag in pers_wer else 0
            if p != want:
                err("%s: persist=%d but %s is %spersistent in z_sram_NES.c" % (label, p, flag, "" if want else "not "))
        elif ctype == "CHECK_SCENE_COLLECT":
            bits = pers_coll.get(e["scene"])
            if bits is None:
                err("%s: unknown scene %s" % (label, e["scene"]))
                continue
            want = 1 if int(flag, 0) in bits else 0
            if p != want:
                err("%s: persist=%d but collectible flag %s of %s is %spersistent" % (label, p, flag, e["scene"], "" if want else "not "))
            if p == 0:
                err("%s: collectible flag not persistent; such pieces would be re-collectable every cycle" % label)
        elif ctype in ("CHECK_STRAY_FAIRY", "CHECK_SKULL_COUNT"):
            if p != 0:
                err("%s: counters reset each cycle, persist must be 0" % label)
        elif ctype == "CHECK_QUEST_ITEM":
            if p != 1:
                err("%s: quest items persist" % label)
        elif ctype == "CHECK_INV_SLOT":
            if p != (0 if flag in trade_slots else 1):
                err("%s: wrong persist for %s" % (label, flag))
        elif ctype == "CHECK_CUSTOM":
            if flag == "LEARN":
                if e["learn"] == "LEARN_CHEST_COLLECTIBLE" and not pers_coll.get(e["scene"]):
                    err("%s: %s keeps no persistent collectible flag" % (label, e["scene"]))
                if p != 1:
                    err("%s: learned checks here are all permanent rewards" % label)
            elif custom_persist.get(flag) != p:
                err("%s: persist %d does not match %s" % (label, p, flag))
        elif ctype == "CHECK_NONE":
            pass
        else:
            err("%s: unexpected check type %s" % (label, ctype))
        if e["kind"] in ("LOC_HEART_PIECE", "LOC_HEART_CONTAINER", "LOC_MASK", "LOC_SONG") and p != 1:
            err("%s: hearts, masks and songs are permanent" % label)

    # ---- requirements fit ----
    for e in locs + [s for _, steps in dataset.QUESTS for s in steps]:
        r = e.get("req")
        if r is not None:
            if len(r) > 3 or any(len(a) > 6 for a in r):
                err("%s: manual requirement too large" % (e.get("name") or e.get("title")))
            if e in locs and not e.get("req_why") and e["name"] not in ():
                err("%s: manual requirement without req_why" % e["name"])

    # ---- summary ----
    precise = sum(1 for e in locs if e["check"][0] not in ("CHECK_NONE", "CHECK_CUSTOM"))
    custom = sum(1 for e in locs if e["check"][0] == "CHECK_CUSTOM" and e["check"][1] != "LEARN")
    learned = sum(1 for e in locs if e["check"][1] == "LEARN")
    none = sum(1 for e in locs if e["check"][0] == "CHECK_NONE")
    steps = sum(len(s) for _, s in dataset.QUESTS)
    print("locations: %d (game flag/inventory checks %d, computed custom %d, learned-at-runtime %d, untracked %d)"
          % (len(locs), precise, custom, learned, none))
    print("quests: %d with %d steps" % (len(dataset.QUESTS), steps))
    for k in sorted({e["kind"] for e in locs}):
        print("  %-22s %d" % (k, count(k)))
    if errors:
        print("\n%d problem(s):" % len(errors))
        for m in errors:
            print("  - " + m)
        sys.exit(1)
    print("validation OK")


if __name__ == "__main__":
    main()
