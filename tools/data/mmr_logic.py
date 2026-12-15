#!/usr/bin/env python3
"""Flatten Majora's Mask Randomizer (MMR) casual logic into small DNF requirements over guide caps.

Usage:  python3 -I tools/data/mmr_logic.py <path to MMR REQ_CASUAL.txt> tools/data/mmr_reqs.json

The MMR file is only READ as data (JSON). Nothing from the MMR repository is executed.
MMR logic: each Id has RequiredItems (all) and ConditionalItems (any of all), plus TimeAvailable.
We expand every Id recursively into OR-of-AND over "leaves":
  * Ids that map to a guide cap (CAP_*) become that cap (we test the player HAS it, not can get it)
  * permanent items with no cap are treated as unavailable (conservative)
  * tricks and non-vanilla settings are unavailable; vanilla settings are true
  * everything else (areas, events, keys, consumables) is expanded
Time: each alternative carries the set of time slots (D1 N1 D2 N2 D3 N3) it can happen in; ANDs intersect,
an alternative with no time left is dropped. A prerequisite done at some time stays usable for the rest of the
cycle (upward closure); the check's own TimeAvailable window is applied exactly.
The result keeps at most GUIDE_REQ_ALTS=3 alternatives of at most GUIDE_REQ_TERMS=6 caps, smallest first.
Dropping alternatives only makes the guide show "not reachable yet" more often, never wrongly "reachable".
"""
import json, sys, os

SLOTS = ["Day1", "Night1", "Day2", "Night2", "Day3", "Night3"]
ALL_T = (1 << 6) - 1
MAX_ALTS_INTERNAL = 40
MAX_TERMS_INTERNAL = 12

# MMR Id -> guide cap name. "Has it" semantics.
CAP_MAP = {
    "MaskDeku": "CAP_DEKU", "MaskGoron": "CAP_GORON", "MaskZora": "CAP_ZORA", "MaskFierceDeity": "CAP_FIERCE_DEITY",
    "StartingSword": "CAP_SWORD", "UpgradeRazorSword": "CAP_SWORD", "UpgradeGildedSword": "CAP_GILDED_SWORD",
    "UpgradeMirrorShield": "CAP_MIRROR_SHIELD",
    "ItemBow": "CAP_BOW", "ItemFireArrow": "CAP_FIRE_ARROW", "ItemIceArrow": "CAP_ICE_ARROW", "ItemLightArrow": "CAP_LIGHT_ARROW",
    "ItemBombBag": "CAP_BOMBS", "ItemMagicBean": "CAP_MAGIC_BEANS", "ItemPowderKeg": "CAP_POWDER_KEG",
    "ItemPictobox": "CAP_PICTOGRAPH", "ItemLens": "CAP_LENS", "ItemHookshot": "CAP_HOOKSHOT",
    "ItemFairySword": "CAP_GREAT_FAIRY_SWORD",
    "ItemBottleWitch": "CAP_BOTTLE", "ItemBottleAliens": "CAP_BOTTLE", "ItemBottleGoronRace": "CAP_BOTTLE",
    "ItemBottleBeavers": "CAP_BOTTLE", "ItemBottleDampe": "CAP_BOTTLE", "ItemBottleMadameAroma": "CAP_BOTTLE",
    "FairyMagic": "CAP_MAGIC", "FairyDoubleMagic": "CAP_DOUBLE_MAGIC", "FairyDoubleDefense": "CAP_DOUBLE_DEFENSE",
    "ItemNotebook": "CAP_BOMBERS_NOTEBOOK", "UpgradeAdultWallet": "CAP_ADULT_WALLET", "UpgradeGiantWallet": "CAP_GIANT_WALLET",
    "TradeItemMoonTear": "CAP_MOON_TEAR", "TradeItemLandDeed": "CAP_LAND_DEED", "TradeItemSwampDeed": "CAP_SWAMP_DEED",
    "TradeItemMountainDeed": "CAP_MOUNTAIN_DEED", "TradeItemOceanDeed": "CAP_OCEAN_DEED", "TradeItemRoomKey": "CAP_ROOM_KEY",
    "TradeItemKafeiLetter": "CAP_LETTER_TO_KAFEI", "TradeItemPendant": "CAP_PENDANT",
    # The Ocarina and the Song of Time are taken back from Skull Kid together (night 3, first cycle).
    "ItemOcarina": "CAP_SONG_TIME", "SongTime": "CAP_SONG_TIME",
    "SongHealing": "CAP_SONG_HEALING", "SongEpona": "CAP_SONG_EPONA", "SongSoaring": "CAP_SONG_SOARING",
    "SongStorms": "CAP_SONG_STORMS", "SongSonata": "CAP_SONATA", "SongLullaby": "CAP_LULLABY",
    "SongNewWaveBossaNova": "CAP_BOSSA_NOVA", "SongElegy": "CAP_ELEGY", "SongOath": "CAP_OATH",
    "MaskBunnyHood": "CAP_MASK_BUNNY", "MaskBlast": "CAP_MASK_BLAST", "MaskStone": "CAP_MASK_STONE",
    "MaskGreatFairy": "CAP_MASK_GREAT_FAIRY", "MaskKeaton": "CAP_MASK_KEATON", "MaskBremen": "CAP_MASK_BREMEN",
    "MaskDonGero": "CAP_MASK_DON_GERO", "MaskScents": "CAP_MASK_SCENTS", "MaskRomani": "CAP_MASK_ROMANI",
    "MaskCircusLeader": "CAP_MASK_CIRCUS_LEADER", "MaskKafei": "CAP_MASK_KAFEI", "MaskCouple": "CAP_MASK_COUPLE",
    "MaskTruth": "CAP_MASK_TRUTH", "MaskKamaro": "CAP_MASK_KAMARO", "MaskGibdo": "CAP_MASK_GIBDO", "MaskGaro": "CAP_MASK_GARO",
    "MaskCaptainHat": "CAP_MASK_CAPTAIN", "MaskGiant": "CAP_MASK_GIANT", "MaskPostmanHat": "CAP_MASK_POSTMAN",
    "MaskAllNight": "CAP_MASK_ALL_NIGHT",
    # Milestones: the guide's caps mean "done in the CURRENT cycle", stricter than MMR's "can do". Conservative.
    "AreaWoodFallTempleClear": "CAP_WOODFALL_CLEARED", "AreaSnowheadTempleClear": "CAP_SNOWHEAD_CLEARED",
    "AreaGreatBayTempleClear": "CAP_GREAT_BAY_CLEARED", "AreaStoneTowerClear": "CAP_STONE_TOWER_CLEARED",
    # Boss remains are permanent quest items (added to guide.h as CAP_REMAINS_*).
    "RemainsOdolwa": "CAP_REMAINS_ODOLWA", "RemainsGoht": "CAP_REMAINS_GOHT", "RemainsGyorg": "CAP_REMAINS_GYORG",
    "RemainsTwinmold": "CAP_REMAINS_TWINMOLD",
    # Derived caps: computed in C from the full expansion of these same Ids (see DERIVED below).
    "AreaIkanaCanyonAccess": "CAP_IKANA_CANYON_ACCESS",
    "AreaInvertedStoneTowerTempleAccess": "CAP_STONE_TOWER_INVERTED_ACCESS",
    "AreaGreatBayTempleAccess": "CAP_GREAT_BAY_TEMPLE_ACCESS",
    "AreaStoneTowerTempleAccess": "CAP_STONE_TOWER_TEMPLE_ACCESS",
    "AreaMoonAccess": "CAP_MOON_ACCESS",
    "All Masks": "CAP_ALL_MASKS",
}
# Caps the C code derives from other caps, using the expansion of these MMR Ids.
# CAP_ALL_MASKS is computed directly in C (all 20 non-transformation masks), not from logic.
DERIVED = {"CAP_IKANA_CANYON_ACCESS": "AreaIkanaCanyonAccess",
           "CAP_STONE_TOWER_INVERTED_ACCESS": "AreaInvertedStoneTowerTempleAccess",
           "CAP_GREAT_BAY_TEMPLE_ACCESS": "AreaGreatBayTempleAccess",
           "CAP_STONE_TOWER_TEMPLE_ACCESS": "AreaStoneTowerTempleAccess",
           "CAP_MOON_ACCESS": "AreaMoonAccess"}
# Implication pruning is limited to main-progression caps, because MMR logic sometimes demands extra items for
# randomizer safety (e.g. Blast Mask needs the Kafei quest items in MMR, not in the real game).
IMPLICATION_ANTECEDENTS = {
    "CAP_GORON", "CAP_ZORA", "CAP_BOW", "CAP_FIRE_ARROW", "CAP_ICE_ARROW", "CAP_LIGHT_ARROW", "CAP_HOOKSHOT",
    "CAP_SONG_EPONA", "CAP_SONATA", "CAP_LULLABY", "CAP_BOSSA_NOVA", "CAP_ELEGY", "CAP_OATH", "CAP_GREAT_FAIRY_SWORD",
    "CAP_REMAINS_ODOLWA", "CAP_REMAINS_GOHT", "CAP_REMAINS_GYORG", "CAP_REMAINS_TWINMOLD", "CAP_MASK_GIANT",
    "CAP_WOODFALL_CLEARED", "CAP_SNOWHEAD_CLEARED", "CAP_GREAT_BAY_CLEARED", "CAP_STONE_TOWER_CLEARED",
    "CAP_IKANA_CANYON_ACCESS", "CAP_STONE_TOWER_INVERTED_ACCESS", "CAP_GREAT_BAY_TEMPLE_ACCESS",
    "CAP_STONE_TOWER_TEMPLE_ACCESS", "CAP_MOON_ACCESS", "CAP_MASK_GIBDO", "CAP_MASK_CAPTAIN", "CAP_DOUBLE_DEFENSE",
    "CAP_LENS",
}
IMPLICATION_CONSEQUENTS = {
    "CAP_DEKU", "CAP_GORON", "CAP_ZORA", "CAP_BOW", "CAP_FIRE_ARROW", "CAP_ICE_ARROW", "CAP_LIGHT_ARROW", "CAP_HOOKSHOT",
    "CAP_MIRROR_SHIELD", "CAP_POWDER_KEG", "CAP_PICTOGRAPH", "CAP_SONG_TIME", "CAP_SONG_HEALING", "CAP_SONG_EPONA",
    "CAP_SONG_STORMS", "CAP_SONATA", "CAP_LULLABY", "CAP_BOSSA_NOVA", "CAP_ELEGY", "CAP_OATH", "CAP_REMAINS_ODOLWA",
    "CAP_REMAINS_GOHT", "CAP_REMAINS_GYORG", "CAP_REMAINS_TWINMOLD", "CAP_MAGIC",
}
# Facts of guide_compute_caps (src/data/guide_data.c), true for any save: these caps are always set together.
CAPS_ALWAYS_IMPLY = {
    "CAP_DOUBLE_MAGIC": {"CAP_MAGIC"},          # CAP_MAGIC is also set from isDoubleMagicAcquired
    "CAP_GILDED_SWORD": {"CAP_SWORD"},          # CAP_SWORD = any sword
    "CAP_GIANT_WALLET": {"CAP_ADULT_WALLET"},   # wallet upgrade level >= 1
}
# Caps for things that, once obtained, are never lost (used for implication pruning).
# Swords (can be stolen / degrade), bottles and trade items are not in this set; neither are cycle milestones.
PERMANENT_CAPS = {
    "CAP_DEKU", "CAP_GORON", "CAP_ZORA", "CAP_FIERCE_DEITY", "CAP_MIRROR_SHIELD", "CAP_BOW", "CAP_FIRE_ARROW",
    "CAP_ICE_ARROW", "CAP_LIGHT_ARROW", "CAP_BOMBS", "CAP_POWDER_KEG", "CAP_PICTOGRAPH", "CAP_LENS", "CAP_HOOKSHOT",
    "CAP_MAGIC", "CAP_DOUBLE_MAGIC", "CAP_DOUBLE_DEFENSE", "CAP_BOMBERS_NOTEBOOK", "CAP_ADULT_WALLET",
    "CAP_GIANT_WALLET", "CAP_SONG_TIME", "CAP_SONG_HEALING", "CAP_SONG_EPONA", "CAP_SONG_SOARING", "CAP_SONG_STORMS",
    "CAP_SONATA", "CAP_LULLABY", "CAP_BOSSA_NOVA", "CAP_ELEGY", "CAP_OATH",
    "CAP_REMAINS_ODOLWA", "CAP_REMAINS_GOHT", "CAP_REMAINS_GYORG", "CAP_REMAINS_TWINMOLD",
} | {v for k, v in CAP_MAP.items() if k.startswith("Mask") and k != "MaskFierceDeity"}
# Permanent items / rewards that have no guide cap: treat as not owned (conservative).
FALSE_PREFIXES = ("Gossip", "Hint")
FALSE_IDS = {"UpgradeBigQuiver", "UpgradeBiggestQuiver", "UpgradeBigBombBag", "UpgradeBiggestBombBag", "UpgradeRoyalWallet",
             "FairySpinAttack", "OtherInaccessible"}
TRUE_IDS = {"StartingShield", "StartingHeartContainer1", "StartingHeartContainer2", "Setting Can Shield"}
# Settings that are true in an unmodified game.
VANILLA_TRUE_SETTINGS = {"SettingNotRandomizeEnemies", "SettingNotRandomizedItemGreatBayBossKey",
                         "SettingNotRandomizedBottleCatchHotSpringWater", "SettingDamageModeDefault",
                         "SettingDeathModeDefault", "SettingNotCharacterAdultLink",
                         "SettingNotRandomizedBottleCatchSpringWater", "SettingNotEntranceModeSimpleInteriors"}


def tmask(s):
    if not s or s == "None":
        return ALL_T
    m = 0
    for p in s.split(","):
        m |= 1 << SLOTS.index(p.strip())
    return m


def upward(t):
    """Once something is done/obtained at some time, it stays usable for the rest of the cycle."""
    if t == 0:
        return 0
    first = (t & -t).bit_length() - 1
    return ALL_T & ~((1 << first) - 1)


class DNF:
    """OR of (frozenset caps, time mask). `cut` is True if alternatives were dropped by the size limits."""
    __slots__ = ("alts", "cut")

    def __init__(self, alts, cut=False):
        alts = sorted(set(alts), key=lambda a: (len(a[0]), sorted(a[0])))
        out = []
        for c, t in alts:
            if t == 0:
                continue
            if len(c) > MAX_TERMS_INTERNAL:
                cut = True
                continue
            if any(oc <= c and (ot & t) == t for oc, ot in out):
                continue
            out.append((c, t))
        if len(out) > MAX_ALTS_INTERNAL:
            cut = True
            out = out[:MAX_ALTS_INTERNAL]
        self.alts = out
        self.cut = cut

    def __eq__(self, o):
        return self.alts == o.alts and self.cut == o.cut


TRUE = DNF([(frozenset(), ALL_T)])
FALSE = DNF([])


def AND(a, b):
    return DNF([(c1 | c2, t1 & t2) for c1, t1 in a.alts for c2, t2 in b.alts], a.cut or b.cut)


def OR(parts):
    return DNF([x for p in parts for x in p.alts], any(p.cut for p in parts))


class Flattener:
    """Least fixed point over the whole logic graph (handles cycles such as keys <-> rooms)."""

    def __init__(self, logic):
        self.L = {x["Id"]: x for x in logic}
        self.implied = {k: set(v) for k, v in CAPS_ALWAYS_IMPLY.items()}
        self.solve()
        # Further passes: prune implied caps while solving, so long chains fit in the size limits.
        # Implications are only ever added (each pass is sound given the previous ones).
        for _ in range(3):
            new = self.compute_implications()
            merged = {k: set(v) for k, v in self.implied.items()}
            for k, v in CAPS_ALWAYS_IMPLY.items():
                merged.setdefault(k, set()).update(v)
            for k, v in new.items():
                merged.setdefault(k, set()).update(v)
            self.implied = self.close(merged)
            self.solve()

    def red(self, d):
        if not self.implied:
            return d
        return DNF([(self.reduce(c), t) for c, t in d.alts], d.cut)

    def solve(self):
        self.val = {}
        self.expandable = []
        for i in self.L:
            lf = self.leaf(i)
            if lf is None:
                self.expandable.append(i)
                self.val[i] = FALSE
            else:
                self.val[i] = lf
        for _ in range(80):
            changed = False
            for i in self.expandable:
                e = self.expand(i)
                r = self.red(DNF([(c, upward(t)) for c, t in e.alts], e.cut))
                if not (r == self.val[i]):
                    self.val[i] = r
                    changed = True
            if not changed:
                break
        else:
            print("warning: logic fixed point did not settle", file=sys.stderr)

    def leaf(self, i):
        x = self.L[i]
        if i in CAP_MAP:
            return DNF([(frozenset([CAP_MAP[i]]), ALL_T)])
        if i in TRUE_IDS or i in VANILLA_TRUE_SETTINGS:
            return TRUE
        if i in FALSE_IDS or i.startswith(FALSE_PREFIXES) or x.get("IsTrick") or i.startswith("Setting"):
            return FALSE
        return None

    def expand(self, i):
        x = self.L[i]
        cur = DNF([(frozenset(), tmask(x["TimeAvailable"]))])
        for req in x["RequiredItems"]:
            cur = self.red(AND(cur, self.val[req]))
            if not cur.alts:
                return cur
        if x["ConditionalItems"]:
            ors = []
            for conj in x["ConditionalItems"]:
                part = TRUE
                for req in conj:
                    part = self.red(AND(part, self.val[req]))
                    if not part.alts:
                        break
                ors.append(part)
            cur = self.red(AND(cur, OR(ors)))
        return cur

    def location(self, i):
        """Requirements to obtain the check named i (its own logic, even when i maps to a cap)."""
        r = self.expand(i)
        own = CAP_MAP.get(i)
        if own:  # an alternative that needs the item itself is useless for finding it
            r = DNF([a for a in r.alts if own not in a[0]], r.cut)
        return r

    def compute_implications(self):
        """cap X implies cap Y when every way (in this logic) to obtain X needs Y, and Y is never lost.
        Only computed from complete (untruncated) expansions."""
        by_cap = {}
        for i, cap in CAP_MAP.items():
            # Antecedent may be any cap (even a per-cycle milestone or a derived cap); consequents must be permanent.
            if i in self.L and cap in IMPLICATION_ANTECEDENTS:
                by_cap.setdefault(cap, []).append(i)
        implied = {}
        for cap, ids in by_cap.items():
            common = None
            ok = True
            for i in ids:
                r = self.location(i)
                if r.cut or not r.alts:
                    ok = False
                    break
                for c, t in r.alts:
                    cl = self.closure(c)
                    common = cl if common is None else common & cl
            if ok and common:
                implied[cap] = {y for y in common if y in PERMANENT_CAPS and y in IMPLICATION_CONSEQUENTS and y != cap}
        return self.close(implied)

    def closure(self, caps):
        out = set(caps)
        for c in caps:
            out |= self.implied.get(c, set())
        return out

    @staticmethod
    def close(implied):
        changed = True
        while changed:
            changed = False
            for x in implied:
                add = set()
                for y in implied[x]:
                    add |= implied.get(y, set())
                add.discard(x)
                if not add <= implied[x]:
                    implied[x] |= add
                    changed = True
        return implied

    def reduce(self, caps):
        """Drop caps implied by other caps of the same alternative."""
        caps = set(caps)
        for x in sorted(caps):
            if x in caps and any(x in self.implied.get(y, ()) for y in caps if y != x):
                caps.discard(x)
        return frozenset(caps)

    def final(self, i, alts=3, terms=6, exclude=None):
        full = self.location(i)
        red = DNF([(self.reduce(c), t) for c, t in full.alts], full.cut)
        # Drop an alternative when another one is implied by it (it needs at least as much).
        keep = []
        for c, t in red.alts:
            cl = self.closure(c)
            if any(oc != c and oc <= cl and (ot & t) == t for oc, ot in red.alts):
                continue
            keep.append((c, t))
        red = DNF(keep, red.cut)
        r = [a for a in red.alts if len(a[0]) <= terms and not (exclude and exclude in a[0])]
        return r[:alts], len(red.alts), red


def main():
    src, out = sys.argv[1], sys.argv[2]
    with open(src, encoding="utf-8-sig") as f:
        data = json.load(f)
    fl = Flattener(data["Logic"])
    res = {}
    for x in data["Logic"]:
        i = x["Id"]
        if i.startswith(("Collectable", "Gossip", "Hint")):
            continue
        alts, total, red = fl.final(i)
        res[i] = {
            "alts": [sorted(c) for c, t in alts],
            "smallest": sorted(red.alts[0][0]) if red.alts else None,
            "available": x["TimeAvailable"],
            "totalAlts": total,
        }
    derived = {}
    for cap, i in DERIVED.items():
        alts, total, red = fl.final(i, alts=8, terms=12, exclude=cap)
        derived[cap] = {"mmrId": i, "alts": [sorted(c) for c, t in alts], "totalAlts": total}
    implied = {k: sorted(v) for k, v in sorted(fl.implied.items())}
    with open(out, "w") as f:
        json.dump({"derived": derived, "implied": implied,
                   "source": "MMR REQ_CASUAL.txt (logic version %s)" % data.get("Version"), "reqs": res},
                  f, indent=0, sort_keys=True)
    print("flattened %d ids -> %s" % (len(res), out))


if __name__ == "__main__":
    main()
