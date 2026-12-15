#!/usr/bin/env python3
"""Generate the C data tables of Hero's Journal from tools/data/dataset.py and tools/data/mmr_reqs.json.

Usage (from the repository root):   python3 -I tools/data/generate.py
Writes src/data/locations_gen.c, src/data/quests_gen.c and src/data/tables_gen.c.

Scene names come from the comments of mm-decomp/include/tables/scene_table.h (with a few readability overrides).
Requirements come from the flattened MMR logic (tools/data/mmr_logic.py -> tools/data/mmr_reqs.json) unless the
dataset gives a manual override (each one is explained in the dataset and in docs/DATA_SOURCES.md).
"""
import json
import os
import re
import sys

ROOT = os.path.abspath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(ROOT, "tools", "data"))
import dataset  # noqa: E402

REQ_ALTS, REQ_TERMS = 3, 6
DERIVED_ALTS, DERIVED_TERMS = 8, 12

# Readability overrides for the decomp's scene comments (same places, friendlier names).
SCENE_NAME_OVERRIDES = {
    "SCENE_KAKUSIANA": "Grottos",
    "SCENE_OMOYA": "Romani Ranch House & Barn",
    "SCENE_DANPEI2TEST": "Dampe's House",
    "SCENE_20SICHITAI": "Southern Swamp",
    "SCENE_20SICHITAI2": "Southern Swamp (clear)",
    "SCENE_17SETUGEN": "Twin Islands (winter)",
    "SCENE_17SETUGEN2": "Twin Islands (spring)",
    "SCENE_11GORONNOSATO": "Goron Village",
    "SCENE_11GORONNOSATO2": "Goron Village (spring)",
    "SCENE_10YUKIYAMANOMURA": "Mountain Village",
    "SCENE_10YUKIYAMANOMURA2": "Mountain Village (spring)",
    "SCENE_SPOT00": "Cutscene",
    "SCENE_YOUSEI_IZUMI": "Fairy's Fountain",
    "SCENE_KONPEKI_ENT": "Great Bay (cutscene)",
    "SCENE_SOUGEN": "The Moon",
}


def load_scene_names():
    path = os.path.join(ROOT, "mm-decomp", "include", "tables", "scene_table.h")
    names = {}
    comment = None
    with open(path) as f:
        for line in f:
            line = line.strip()
            if line.startswith("// "):
                comment = line[3:].strip()
                continue
            m = re.search(r"DEFINE_SCENE\(\s*\w+\s*,\s*(SCENE_\w+)", line)
            if m:
                names[m.group(1)] = comment
                comment = None
    out = {}
    for s, c in names.items():
        n = SCENE_NAME_OVERRIDES.get(s, c)
        if n:
            out[s] = n
    return out


def cstr(s):
    if s is None:
        return "NULL"
    if any(ord(ch) > 126 for ch in s):
        raise SystemExit("non-ASCII text: %r" % s)
    return json.dumps(s)


class Reqs:
    def __init__(self):
        with open(os.path.join(ROOT, "tools", "data", "mmr_reqs.json")) as f:
            self.j = json.load(f)
        self.implied = {k: set(v) for k, v in self.j["implied"].items()}

    def closure(self, caps):
        out = set(caps)
        for c in caps:
            out |= self.implied.get(c, set())
        return out

    def reduce(self, caps):
        caps = set(caps)
        for x in sorted(caps):
            if x in caps and any(x in self.implied.get(y, ()) for y in caps if y != x):
                caps.discard(x)
        return frozenset(caps)

    def minimize(self, alts):
        alts = sorted({self.reduce(a) for a in alts}, key=lambda a: (len(a), sorted(a)))
        out = []
        for a in alts:
            cl = self.closure(a)
            if any(o <= cl for o in out):
                continue
            out.append(a)
        return out

    def mmr_alts(self, mid):
        r = self.j["reqs"].get(mid)
        if r is None:
            raise SystemExit("unknown MMR id %s" % mid)
        return [frozenset(a) for a in r["alts"]]

    def resolve(self, entry, label):
        """Returns (alternatives, source string)."""
        if entry.get("req") is not None:
            return [frozenset(a) for a in entry["req"]], "manual"
        mmr = entry.get("mmr")
        if mmr is None:
            return [frozenset()], "none"
        if isinstance(mmr, str):
            alts = self.mmr_alts(mmr)
            src = "MMR " + mmr
        else:
            alts = [frozenset()]
            for mid in mmr:
                nxt = self.mmr_alts(mid)
                alts = self.minimize([a | b for a in alts for b in nxt])
                alts = [a for a in alts if len(a) <= REQ_TERMS * 2]
            src = "MMR all of %s..%s" % (mmr[0], mmr[-1])
        alts = [a for a in self.minimize(alts) if len(a) <= REQ_TERMS][:REQ_ALTS]
        if not alts:
            raise SystemExit("%s: no requirement alternative of <= %d caps; add a manual override" % (label, REQ_TERMS))
        return alts, src


def req_init(alts):
    if alts == [frozenset()]:
        return "{ { { 0 } } }"
    rows = []
    for a in alts:
        rows.append("{ " + ", ".join("R(%s)" % c for c in sorted(a)) + " }")
    return "{ { " + ", ".join(rows) + " } }"


def s16(expr):
    return "(s16)(%s)" % expr


def build():
    scenes = load_scene_names()
    reqs = Reqs()
    learn = []

    def area_of(e):
        if e.get("area"):
            return e["area"]
        if e.get("scene"):
            return scenes[e["scene"]]
        return "Termina"

    loc_lines = []
    report = []
    for e in dataset.LOCATIONS:
        ctype, flag = e["check"]
        if flag == "LEARN":
            learn.append((e["scene"], e["actor"], e["pmask"], e["pval"], e["learn"]))
            flag = "CUSTOM_LEARN_BASE + %d" % (len(learn) - 1)
        alts, src = reqs.resolve(e, e["name"])
        report.append((e["name"], src, [sorted(a) for a in alts]))
        loc_lines.append(
            "    { %s, %s,\n      %s,\n      %s, %s, %s, %s, %d, %d, %s, %s, %s,\n      %s }, // req: %s" % (
                cstr(e["name"]), cstr(area_of(e)), cstr(e["hint"]), e["kind"], ctype,
                e["scene"] or "-1", "(u16)(%s)" % flag, e["count"], e["persist"], e["actor"] or "-1",
                s16(e["pmask"]), s16(e["pval"]), req_init(alts), src))

    out = []
    out.append("// GENERATED by tools/data/generate.py from tools/data/dataset.py. Do not edit by hand.\n")
    out.append('#include "data_internal.h"\n\n')
    out.append("const GuideLocation gGuideLocations[] = {\n")
    out.append("\n".join(loc_lines))
    out.append("\n};\nconst s32 gGuideLocationCount = ARRAY_COUNT(gGuideLocations);\n\n")
    out.append("// Learned checks (CHECK_CUSTOM ids from CUSTOM_LEARN_BASE): the flag is read from the matching ActorEntry.\n")
    out.append("const GuideCustomLearn gGuideCustomLearn[] = {\n")
    for sc, ac, pm, pv, kind in learn:
        out.append("    { %s, %s, %s, %s, %s },\n" % (sc, ac, s16(pm), s16(pv), kind))
    out.append("};\nconst s32 gGuideCustomLearnCount = ARRAY_COUNT(gGuideCustomLearn);\n")
    write("src/data/locations_gen.c", "".join(out))

    # Quests
    out = ["// GENERATED by tools/data/generate.py from tools/data/dataset.py. Do not edit by hand.\n",
           '#include "data_internal.h"\n\n']
    qnames = []
    for qi, (qname, steps) in enumerate(dataset.QUESTS):
        out.append("static const GuideQuestStep sQuest%dSteps[] = {\n" % qi)
        for st in steps:
            ctype, flag = st["check"]
            alts, src = reqs.resolve(st, qname + ": " + st["title"])
            report.append((qname + ": " + st["title"], src, [sorted(a) for a in alts]))
            out.append("    { %s,\n      %s,\n      %s, %s, %s, %s, %s, %s,\n      %s }, // req: %s\n" % (
                cstr(st["title"]), cstr(st["detail"]), st["scene"] or "-1", st["actor"] or "-1",
                s16(st["pmask"]), s16(st["pval"]), ctype, "(u16)(%s)" % flag, req_init(alts), src))
        out.append("};\n\n")
        qnames.append((qname, qi))
    out.append("const GuideQuest gGuideQuests[] = {\n")
    for qname, qi in qnames:
        out.append("    { %s, sQuest%dSteps, ARRAY_COUNT(sQuest%dSteps) },\n" % (cstr(qname), qi, qi))
    out.append("};\nconst s32 gGuideQuestCount = ARRAY_COUNT(gGuideQuests);\n")
    write("src/data/quests_gen.c", "".join(out))

    # Tables: scene names and derived caps
    out = ["// GENERATED by tools/data/generate.py. Do not edit by hand.\n",
           "// Scene names: comments of mm-decomp/include/tables/scene_table.h (readability overrides in generate.py).\n",
           "// Derived caps: flattened MMR logic (tools/data/mmr_reqs.json, see docs/DATA_SOURCES.md).\n",
           '#include "data_internal.h"\n\n',
           "const char* const gGuideSceneNames[SCENE_MAX] = {\n"]
    for s in sorted(scenes):
        out.append("    [%s] = %s,\n" % (s, cstr(scenes[s])))
    out.append("};\nconst s32 gGuideSceneNameCount = SCENE_MAX;\n\n")
    out.append("const GuideDerivedCap gGuideDerivedCaps[] = {\n")
    for cap, d in sorted(reqs.j["derived"].items()):
        alts = d["alts"]
        if not alts or len(alts) > DERIVED_ALTS or any(len(a) > DERIVED_TERMS for a in alts):
            raise SystemExit("derived cap %s does not fit" % cap)
        rows = ", ".join("{ " + ", ".join("R(%s)" % c for c in a) + " }" for a in alts)
        out.append("    { %s, { %s } }, // MMR %s\n" % (cap, rows, d["mmrId"]))
    out.append("};\nconst s32 gGuideDerivedCapCount = ARRAY_COUNT(gGuideDerivedCaps);\n")
    write("src/data/tables_gen.c", "".join(out))
    return report


def write(rel, text):
    with open(os.path.join(ROOT, rel), "w") as f:
        f.write(text)
    print("wrote", rel)


if __name__ == "__main__":
    rep = build()
    if "-v" in sys.argv:
        for name, src, alts in rep:
            print("%-55s %-40s %s" % (name[:55], src[:40], alts))
