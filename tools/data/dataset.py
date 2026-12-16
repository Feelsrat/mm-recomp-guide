"""Hero's Journal dataset (human-readable). Read by tools/data/generate.py and tools/data/validate.py.

Every symbolic name (SCENE_*, ACTOR_*, WEEKEVENTREG_*, SLOT_*, QUEST_*, GI_*, ITEM00_*) is resolved by the C compiler
against the zeldaret/mm decompilation headers, and validate.py checks that each one exists there.
Where each fact comes from is listed in docs/DATA_SOURCES.md.

Location fields
  name, area (None = scene name), hint, kind (LOC_*), scene (SCENE_* or None),
  check: (CHECK_*, flag expression) -- flag "LEARN" makes a learned CHECK_CUSTOM entry (see `learn`)
  count, persist (1 = still collected after the Song of Time),
  actor (ACTOR_* or None), pmask / pval (actor params match, C expressions),
  mmr: MMR logic Id(s) whose flattened requirement is used (a list means "all of them"),
  req: manual requirement override (list of alternatives, each a list of CAP_*), with req_why explaining it.
  learn: GuideLearnKind for a learned check (scene/actor/pmask/pval identify the ActorEntry).
"""

CT = "Clock Town"

# En_Box params (z_en_box.h): item = (params >> 5) & 0x7F, chest flag = params & 0x1F.
def box_hp(chest_flag):
    return dict(actor="ACTOR_EN_BOX", pmask="0x0FFF", pval="(GI_HEART_PIECE << 5) | 0x%02X" % chest_flag)

def box_flag(chest_flag):
    return dict(actor="ACTOR_EN_BOX", pmask="0x001F", pval="0x%02X" % chest_flag)

# En_Item00 params: type = params & 0xFF, collectible flag = (params & 0x7F00) >> 8 (z64actor.h ENITEM00_GET_7F00).
def item00_hp(flag):
    return dict(actor="ACTOR_EN_ITEM00", pmask="0x7FFF", pval="(0x%02X << 8) | ITEM00_HEART_PIECE" % flag)

def wer(flag):
    return ("CHECK_WEEKEVENTREG", "WEEKEVENTREG_" + flag)

def collect(flag):
    return ("CHECK_SCENE_COLLECT", "0x%02X" % flag)

def slot(s):
    return ("CHECK_INV_SLOT", "SLOT_" + s)

def quest(q):
    return ("CHECK_QUEST_ITEM", "QUEST_" + q)

def custom(c):
    return ("CHECK_CUSTOM", c)

LEARN = ("CHECK_CUSTOM", "LEARN")


def L(name, hint, kind, scene, check, persist, mmr=None, area=None, actor=None, pmask="0", pval="0", count=0,
      req=None, req_why=None, learn=None, **kw):
    d = dict(name=name, hint=hint, kind=kind, scene=scene, check=check, persist=persist, mmr=mmr, area=area,
             actor=actor, pmask=pmask, pval=pval, count=count, req=req, req_why=req_why, learn=learn)
    d.update(kw)
    return d


LOCATIONS = []
add = LOCATIONS.append

# ---------------------------------------------------------------------------------------------------------------
# Masks (24). Inventory slots are never cleared by the Song of Time (z_sram_NES.c Sram_SaveEndOfCycle).
# ---------------------------------------------------------------------------------------------------------------
M = "LOC_MASK"
add(L("Deku Mask", "Get your ocarina back from Skull Kid at the end of the first cycle, then return to the Happy Mask Salesman inside the Clock Tower; he teaches the Song of Healing and restores you.",
      M, "SCENE_INSIDETOWER", slot("MASK_DEKU"), 1, "MaskDeku", actor="ACTOR_EN_OSN",
      req=[["CAP_SONG_TIME"]], req_why="MMR treats the Deku Mask as a starting item; in the unmodified game it comes right after the Song of Time is recovered."))
add(L("Goron Mask", "In the Goron Graveyard behind Mountain Village, use the Lens of Truth to follow Darmani's ghost and play the Song of Healing for him.",
      M, "SCENE_GORON_HAKA", slot("MASK_GORON"), 1, "MaskGoron", actor="ACTOR_EN_GG"))
add(L("Zora Mask", "Push the dying Zora Mikau to the shore of Great Bay Coast (swim out to him) and play the Song of Healing.",
      M, "SCENE_30GYOSON", slot("MASK_ZORA"), 1, "MaskZora", actor="ACTOR_EN_ZOG"))
add(L("Fierce Deity's Mask", "On the Moon, give away all 20 non-transformation masks to the children playing hide-and-seek, then talk to the child under the tree.",
      M, "SCENE_SOUGEN", slot("MASK_FIERCE_DEITY"), 1, "MaskFierceDeity", actor="ACTOR_EN_JS"))
add(L("Postman's Hat", "After the Postman delivers Kafei's Express Mail to Mama (Night 3), talk to him in the Post Office and let him flee town; he gives you his hat.",
      M, "SCENE_POSTHOUSE", slot("MASK_POSTMAN"), 1, "MaskPostmanHat", actor="ACTOR_EN_PM"))
add(L("All-Night Mask", "Save the Bomb Shop lady from Sakon in North Clock Town at midnight on Night 1; on Night 3 the Curiosity Shop sells the All-Night Mask for 500 rupees (needs the Giant Wallet).",
      M, "SCENE_AYASHIISHOP", slot("MASK_ALL_NIGHT"), 1, "MaskAllNight", actor="ACTOR_EN_FSN"))
add(L("Blast Mask", "Night 1 at midnight in North Clock Town: stop Sakon from robbing the Bomb Shop lady (hit him). She gives you the mask.",
      M, "SCENE_BACKTOWN", slot("MASK_BLAST"), 1, "MaskBlast", actor="ACTOR_EN_BABA",
      req=[["CAP_SWORD"], ["CAP_GORON"]],
      req_why="MMR casual logic also asks for the Letter to Kafei and the Pendant (a randomizer restriction); in the unmodified game you only need to hit Sakon on Night 1."))
add(L("Stone Mask", "On the Road to Ikana, use the Lens of Truth to find the invisible soldier Shiro and give him a red potion.",
      M, "SCENE_IKANAMAE", slot("MASK_STONE"), 1, "MaskStone", actor="ACTOR_EN_STONE_HEISHI"))
add(L("Great Fairy's Mask", "Return the Clock Town stray fairy to the Great Fairy in North Clock Town while in human form (after she already gave you magic as a Deku).",
      M, "SCENE_YOUSEI_IZUMI", slot("MASK_GREAT_FAIRY"), 1, "MaskGreatFairy", actor="ACTOR_BG_DY_YOSEIZO"))
add(L("Keaton Mask", "After meeting Kafei, come back to his hideout behind the Curiosity Shop (Laundry Pool) on Day 3 afternoon; Kafei's partner gives you the Keaton Mask.",
      M, "SCENE_AYASHIISHOP", slot("MASK_KEATON"), 1, "MaskKeaton", actor="ACTOR_EN_FSN"))
add(L("Bremen Mask", "Talk to Guru-Guru, the musician in the Laundry Pool, at night (Night 1 or 2) and listen to his story.",
      M, "SCENE_ALLEY", slot("MASK_BREMEN"), 1, "MaskBremen", actor="ACTOR_EN_GURUGURU"))
add(L("Bunny Hood", "In the Cucco Shack at Romani Ranch, wear the Bremen Mask and march the baby cuccos so they grow into roosters.",
      M, "SCENE_F01C", slot("MASK_BUNNY"), 1, "MaskBunnyHood", actor="ACTOR_EN_HS"))
add(L("Don Gero's Mask", "In winter Mountain Village, the hungry Goron on the cliff wants food: as Goron, bring him the Rock Sirloin from the Goron Shrine.",
      M, "SCENE_10YUKIYAMANOMURA", slot("MASK_DON_GERO"), 1, "MaskDonGero", actor="ACTOR_EN_GEG"))
add(L("Mask of Scents", "Win the Deku Butler's race through the Deku Shrine (after clearing Woodfall Temple and rescuing the princess).",
      M, "SCENE_DANPEI", slot("MASK_SCENTS"), 1, "MaskScents", actor="ACTOR_EN_DNO"))
add(L("Romani's Mask", "Day 2 evening: escort Cremia's milk cart to town (defend it from the Gorman brothers) after protecting the ranch from the aliens on Night 1.",
      M, "SCENE_F01", slot("MASK_ROMANI"), 1, "MaskRomani", actor="ACTOR_EN_MA_YTO"))
add(L("Circus Leader's Mask", "In the Milk Bar (wear Romani's Mask to enter), play the Ballad of the Wind Fish on stage with all forms for Gorman and Toto.",
      M, "SCENE_MILK_BAR", slot("MASK_CIRCUS_LEADER"), 1, "MaskCircusLeader", actor="ACTOR_EN_TOTO"))
add(L("Kafei's Mask", "Talk to Madame Aroma in the Mayor's Residence (Day 1 or 2) and agree to look for her son Kafei.",
      M, "SCENE_SONCHONOIE", slot("MASK_KAFEIS_MASK"), 1, "MaskKafei", actor="ACTOR_EN_AL"))
add(L("Couple's Mask", "Complete the Anju and Kafei quest: on Night 3 Kafei arrives at the Stock Pot Inn to reunite with Anju before dawn.",
      M, "SCENE_YADOYA", slot("MASK_COUPLE"), 1, "MaskCouple", actor="ACTOR_EN_AN"))
add(L("Mask of Truth", "Destroy all 30 Gold Skulltulas in the Swamp Spider House, then talk to the cursed man at its entrance.",
      M, "SCENE_KINSTA1", slot("MASK_TRUTH"), 1, "MaskTruth", actor="ACTOR_EN_STH"))
add(L("Kamaro's Mask", "At night, find Kamaro's ghost dancing on a rock in north Termina Field and play the Song of Healing.",
      M, "SCENE_00KEIKOKU", slot("MASK_KAMARO"), 1, "MaskKamaro", actor="ACTOR_EN_YB"))
add(L("Gibdo Mask", "In Ikana Canyon's Music Box House, heal Pamela's father with the Song of Healing.",
      M, "SCENE_MUSICHOUSE", slot("MASK_GIBDO"), 1, "MaskGibdo", actor="ACTOR_EN_HGO"))
add(L("Garo's Mask", "Ride Epona and beat the Gorman brothers' horse race at Gorman Track (Day 1 or 2).",
      M, "SCENE_KOEPONARACE", slot("MASK_GARO"), 1, "MaskGaro", actor="ACTOR_EN_IN"))
add(L("Captain's Hat", "In Ikana Graveyard at night, play Sonata of Awakening at the big grave, beat Captain Keeta in the race and open the chest he leaves.",
      M, "SCENE_BOTI", slot("MASK_CAPTAIN"), 1, "MaskCaptainHat", **box_flag(0x00)))
add(L("Giant's Mask", "In the Inverted Stone Tower Temple, defeat the Eyegore guarding the chest.",
      M, "SCENE_INISIE_R", slot("MASK_GIANT"), 1, "MaskGiant", **box_flag(0x1A)))

# ---------------------------------------------------------------------------------------------------------------
# Heart Containers (4): Item_B_Heart uses collectible flag 0x1F (z_item_b_heart.c), persistent in all four lairs.
# ---------------------------------------------------------------------------------------------------------------
HC = "LOC_HEART_CONTAINER"
for nm, sc, mmr in (("Odolwa", "SCENE_MITURIN_BS", "HeartContainerWoodfall"), ("Goht", "SCENE_HAKUGIN_BS", "HeartContainerSnowhead"),
                    ("Gyorg", "SCENE_SEA_BS", "HeartContainerGreatBay"), ("Twinmold", "SCENE_INISIE_BS", "HeartContainerStoneTower")):
    add(L("Heart Container: %s" % nm, "Defeat %s at the end of the temple and pick up the Heart Container it drops." % nm,
          HC, sc, ("CHECK_SCENE_COLLECT", "0x1F"), 1, mmr, actor="ACTOR_ITEM_B_HEART"))

# ---------------------------------------------------------------------------------------------------------------
# Pieces of Heart (52)
# ---------------------------------------------------------------------------------------------------------------
H = "LOC_HEART_PIECE"
def hp(where, hint, scene, check, persist, mmr, **kw):
    add(L("Piece of Heart: " + where, hint, H, scene, check, persist, mmr, **kw))

# NPC / minigame rewards tracked by their own week event flag.
hp("Mayor Dotour", "Wear the Couple's Mask in the Mayor's Residence meeting room to end the argument.",
   "SCENE_SONCHONOIE", wer("RECEIVED_MAYOR_HEART_PIECE"), 1, "HeartPieceNotebookMayor", actor="ACTOR_EN_DT")
hp("Postman's counting game", "In the Post Office at night, wear the Bunny Hood and stop the count at exactly 10.00 seconds.",
   "SCENE_POSTHOUSE", wer("RECEIVED_POSTMAN_COUNTING_GAME_HEART_PIECE"), 1, "HeartPieceNotebookPostman", actor="ACTOR_EN_PM")
hp("Rosa Sisters", "At night in West Clock Town, wear Kamaro's Mask and dance for the Rosa Sisters.",
   "SCENE_ICHIBA", wer("RECEIVED_ROSA_SISTERS_HEART_PIECE"), 1, "HeartPieceNotebookRosa", actor="ACTOR_EN_RZ")
hp("Hand in the toilet", "At midnight, give any paper (title deed, letter or Express Mail) to the hand in the Stock Pot Inn toilet.",
   "SCENE_YADOYA", wer("73_08"), 1, "HeartPieceNotebookHand", actor="ACTOR_EN_BJT")
hp("Anju's grandmother (short story)", "Wear the All-Night Mask in the Stock Pot Inn and listen to Grandma's short story, then answer her question correctly.",
   "SCENE_YADOYA", wer("BOMBERS_NOTEBOOK_EVENT_RECEIVED_GRANDMA_SHORT_STORY_HP"), 1, "HeartPieceNotebookGran1", actor="ACTOR_EN_NB")
hp("Anju's grandmother (long story)", "Wear the All-Night Mask and listen to Grandma's long story (Carnival of Time), then answer correctly.",
   "SCENE_YADOYA", wer("BOMBERS_NOTEBOOK_EVENT_RECEIVED_GRANDMA_LONG_STORY_HP"), 1, "HeartPieceNotebookGran2", actor="ACTOR_EN_NB")
hp("Keaton quiz", "Wear the Keaton Mask and cut the moving grass circles (North Clock Town, Milk Road or Mountain Village) to make Keaton appear, then answer his 5 questions.",
   None, wer("RECEIVED_KEATON_HEART_PIECE"), 1, "HeartPieceKeatonQuiz", area="North Clock Town / Milk Road / Mountain Village", actor="ACTOR_EN_KITAN")
hp("Deku Scrub Playground", "As Deku Link, win the Deku Scrub Playground in North Clock Town on all three days in one cycle.",
   "SCENE_DEKUTES", wer("RECEIVED_DEKU_PLAYGROUND_HEART_PIECE"), 1, "HeartPieceDekuPlayground", actor="ACTOR_EN_LIFT_NUTS")
hp("Town Shooting Gallery", "Get a perfect score in the East Clock Town shooting gallery (after the quiver upgrade).",
   "SCENE_SYATEKI_MIZU", wer("RECEIVED_TOWN_SHOOTING_GALLERY_HEART_PIECE"), 1, "HeartPieceTownArchery", actor="ACTOR_EN_SYATEKI_MAN")
hp("Honey & Darling", "Win Honey & Darling's game in East Clock Town on all three days in one cycle.",
   "SCENE_BOWLING", wer("RECEIVED_HONEY_AND_DARLING_HEART_PIECE"), 1, "HeartPieceHoneyAndDarling", actor="ACTOR_EN_FU")
hp("Swordsman's School", "Score 30 points in the expert course of the Swordsman's School in West Clock Town.",
   "SCENE_DOUJOU", wer("RECEIVED_SWORDSMANS_SCHOOL_HEART_PIECE"), 1, "HeartPieceSwordsmanSchool", actor="ACTOR_EN_KENDO_JS")
hp("Postbox", "Wear the Postman's Hat and look into a Clock Town postbox.",
   None, wer("81_08"), 1, "HeartPiecePostBox", area=CT, actor="ACTOR_EN_PST")
hp("Gossip Stones grotto", "In a Gossip Stone grotto in Termina Field, play a transformation song in front of each stone (Deku: Sonata, Goron: Goron Lullaby, Zora: New Wave Bossa Nova) until all of them light up.",
   "SCENE_KAKUSIANA", wer("RECEIVED_GOSSIP_STONE_GROTTO_HEART_PIECE"), 1, "HeartPieceTerminaGossipStones", actor="ACTOR_EN_GS")
hp("Termina Field business scrub", "The Deku scrub you can spot through the Astral Observatory telescope lives in a Termina Field grotto near the Observatory; buy its Piece of Heart (150 rupees).",
   "SCENE_KAKUSIANA", wer("RECEIVED_BUSINESS_SCRUB_HEART_PIECE"), 1, "HeartPieceTerminaBusinessScrub", actor="ACTOR_EN_SCOPENUTS")
hp("Swamp Shooting Gallery", "Score 2180 or more in the Swamp Shooting Gallery on the Road to Southern Swamp.",
   "SCENE_SYATEKI_MORI", wer("RECEIVED_SWAMP_SHOOTING_GALLERY_HEART_PIECE"), 1, "HeartPieceSwampArchery", actor="ACTOR_EN_SYATEKI_MAN")
hp("Pictograph contest", "Show the man at the Southern Swamp Tourist Information a pictograph of Tingle or the Deku King (pictograph contest).",
   "SCENE_MAP_SHOP", wer("87_04"), 1, "HeartPiecePictobox", actor="ACTOR_EN_SHN")
hp("Boat cruise archery", "After the swamp is purified, ride Koume's boat tour from the Tourist Information and hit enough targets in her archery game.",
   "SCENE_MAP_SHOP", wer("26_40"), 1, "HeartPieceBoatArchery", actor="ACTOR_EN_DNH")
hp("Frog Choir", "Wear Don Gero's Mask, find all four frogs (Woodfall Temple, Great Bay Temple, Laundry Pool, Southern Swamp) and conduct the choir in spring Mountain Village.",
   "SCENE_10YUKIYAMANOMURA2", wer("RECEIVED_FROG_CHOIR_HEART_PIECE"), 1, "HeartPieceChoir", actor="ACTOR_EN_MINIFROG",
   req=[["CAP_SNOWHEAD_CLEARED", "CAP_MASK_DON_GERO", "CAP_SONATA", "CAP_FIRE_ARROW", "CAP_ICE_ARROW", "CAP_BOW"]],
   req_why="MMR's only path needs 9 caps (Bow, Deku, Fire/Ice Arrows, Magic, Don Gero's Mask, Sonata, Snowhead cleared, Great Bay Temple access). Kept 6; Deku is implied by the Sonata, Magic by the Fire Arrows (Snowhead Temple needs the Goron Mask, which needs the Lens of Truth) and Great Bay Temple access by the Ice Arrows.")
hp("Beaver race", "As Zora, beat the two beaver brothers' ring race at the Waterfall Rapids twice (second race).",
   "SCENE_35TAKI", wer("RECEIVED_BEAVER_BROS_HEART_PIECE"), 1, "HeartPieceBeaverRace", actor="ACTOR_EN_AZ")
hp("Seahorse", "Show the fisherman at Great Bay Coast a pictograph of a Gerudo pirate to get a seahorse in a bottle; release it at Pinnacle Rock and defeat the eels.",
   "SCENE_SINKAI", wer("RECEIVED_SEAHORSE_HEART_PIECE"), 1, "HeartPieceSeaHorse", actor="ACTOR_EN_OT")
hp("Fisherman's jumping game", "Clear Great Bay Temple, then win the fisherman's torch jumping game on the islands off Great Bay Coast.",
   "SCENE_30GYOSON", wer("RECEIVED_FISHERMANS_JUMPING_GAME_HEART_PIECE"), 1, "HeartPieceFishermanGame", actor="ACTOR_EN_JGAME_TSN")
hp("Evan", "As Zora, play the song Evan is composing (New Wave Bossa Nova) for him in his room in Zora Hall.",
   "SCENE_BANDROOM", wer("RECEIVED_EVAN_HEART_PIECE"), 1, "HeartPieceEvan", actor="ACTOR_EN_ZOS")
hp("Doggy Racetrack", "At the Doggy Racetrack (Romani Ranch), wear the Mask of Truth to read the dogs' minds, bet on a fast one and win first place.",
   "SCENE_F01_B", wer("RECEIVED_DOGGY_RACETRACK_HEART_PIECE"), 1, "HeartPieceDogRace", actor="ACTOR_EN_AOB_01")
hp("Ghost Hut (Poe Sisters)", "In the Ghost Hut at Ikana Canyon, defeat the four Poe sisters within the time limit.",
   "SCENE_TOUGITES", wer("RECEIVED_SPIRIT_HOUSE_HEART_PIECE"), 1, "HeartPiecePoeHut", actor="ACTOR_EN_GB2")
hp("Clock Town Bank (5000 rupees)", "Deposit a total of 5000 rupees in the West Clock Town bank.",
   "SCENE_ICHIBA", wer("RECEIVED_BANK_HEART_PIECE"), 1, "HeartPieceBank", actor="ACTOR_EN_GINKO_MAN")
hp("Marine Research Lab fish", "Feed the fish in the Marine Research Lab's big tank until the biggest one has eaten the others.",
   "SCENE_LABO", wer("RECEIVED_MARINE_RESEARCH_LAB_FISH_HEART_PIECE"), 1, "HeartPieceLabFish", actor="ACTOR_EN_COL_MAN")

# Freestanding pieces: collectible flags (OoTMM data, confirmed by the scene's persistent collectible bits in the decomp).
hp("South Clock Town platform", "On a ledge of the Clock Tower in South Clock Town, reached from the platforms around the tower.",
   "SCENE_CLOCKTOWER", collect(0x0A), 1, "HeartPieceSouthClockTown", **item00_hp(0x0A))
hp("North Clock Town tree", "At the top of the big tree in North Clock Town.",
   "SCENE_BACKTOWN", collect(0x0A), 1, "HeartPieceNorthClockTown", **item00_hp(0x0A))
hp("Road to Southern Swamp tree", "High in a tree on the Road to Southern Swamp.",
   "SCENE_24KEMONOMITI", collect(0x01), 1, "HeartPieceToSwamp", **item00_hp(0x01))
hp("Southern Swamp Tourist Information roof", "Trade the Land Title Deed to the swamp scrub, then use its Deku flower to fly onto the Tourist Information roof.",
   "SCENE_20SICHITAI", collect(0x1E), 1, "HeartPieceSwampScrub", **item00_hp(0x1E))
hp("Deku Palace garden", "In the Deku Palace's west garden, sneak past the guards as Deku Link and hop to the piece.",
   "SCENE_22DEKUCITY", collect(0x1E), 1, "HeartPieceDekuPalace", **item00_hp(0x1E))
hp("Goron Village ledge", "Trade the Swamp Title Deed to the scrub in Goron Village and use its Deku flower to reach the ledge.",
   "SCENE_11GORONNOSATO", collect(0x1E), 1, "HeartPieceGoronVillageScrub", **item00_hp(0x1E))
hp("Bio Baba grotto beehive", "In the Termina Field grotto under the boulder near the Milk Road, swim down as Zora and break the beehive.",
   "SCENE_KAKUSIANA", collect(0x02), 1, "HeartPieceZoraGrotto")
hp("Zora Cape Like Like", "Underwater near the Zora Cape waterfall, defeat the Like Like that holds the piece.",
   "SCENE_31MISAKI", collect(0x07), 1, "HeartPieceGreatBayCapeLikeLike")
hp("Pirates' Fortress sewer cage", "In the sewers under the Pirates' Fortress, swim as Zora to the cage and take the piece.",
   "SCENE_PIRATE", collect(0x0C), 1, "HeartPiecePiratesFortress", **item00_hp(0x0C))
hp("Lulu's room ledge", "Trade the Mountain Title Deed to the scrub in Zora Hall and fly from its flower to the ledge in Lulu's room.",
   "SCENE_BANDROOM", collect(0x1E), 1, "HeartPieceZoraHallScrub", **item00_hp(0x1E))
hp("Path to Snowhead pillar", "On top of a pillar along the Path to Snowhead; the Lens of Truth shows the hidden platforms that lead to it.",
   "SCENE_14YUKIDAMANOMITI", collect(0x08), 1, "HeartPieceToSnowhead", **item00_hp(0x08))
hp("Great Bay Coast ledge", "On a high ledge on Great Bay Coast, near the Marine Research Lab.",
   "SCENE_30GYOSON", collect(0x05), 1, "HeartPieceGreatBayCoast", **item00_hp(0x05))
hp("Ikana Canyon ledge", "Trade the Ocean Title Deed to the scrub in Ikana Canyon and fly from its flower to the ledge.",
   "SCENE_IKANA", collect(0x1E), 1, "HeartPieceIkana", **item00_hp(0x1E))
hp("Ancient Castle of Ikana", "On top of a pillar inside the Ancient Castle of Ikana.",
   "SCENE_CASTLE", collect(0x0A), 1, "HeartPieceCastle", **item00_hp(0x0A))
hp("Moon: Deku trial", "On the Moon, give a child one mask, enter the Deku trial and hop across to the end.",
   "SCENE_LAST_DEKU", collect(0x01), 1, "HeartPieceDekuTrial", **item00_hp(0x01))
hp("Moon: Goron trial", "On the Moon, give a child two masks and roll through the Goron trial.",
   "SCENE_LAST_GORON", collect(0x01), 1, "HeartPieceGoronTrial", **item00_hp(0x01))
hp("Moon: Zora trial", "On the Moon, give a child three masks and swim through the Zora trial.",
   "SCENE_LAST_ZORA", collect(0x01), 1, "HeartPieceZoraTrial", **item00_hp(0x01))
hp("Moon: Link trial", "On the Moon, give a child four masks and clear Link's trial.",
   "SCENE_LAST_LINK", collect(0x01), 1, "HeartPieceLinkTrial")

# Chests: flag read at runtime from the room's actor list (learned checks).
hp("Treasure Chest Shop (Goron)", "As Goron Link, find the chest in the Treasure Chest Shop maze in East Clock Town.",
   "SCENE_TAKARAYA", LEARN, 1, "HeartPieceTreasureChestGame", actor="ACTOR_EN_TAKARAYA", learn="LEARN_TAKARAYA_GORON")
hp("Peahat grotto", "In the Termina Field grotto guarded by a Peahat; defeat it and open the chest.",
   "SCENE_KAKUSIANA", LEARN, 1, "HeartPiecePeahat", learn="LEARN_CHEST_COLLECTIBLE", **box_hp(0x04))
hp("Dodongo grotto", "In the Termina Field grotto with Dodongos; defeat them and open the chest.",
   "SCENE_KAKUSIANA", LEARN, 1, "HeartPieceDodong", learn="LEARN_CHEST_COLLECTIBLE", **box_hp(0x00))
hp("Woodfall chest", "On a platform in Woodfall (outside the temple), reached with the Deku flowers.",
   "SCENE_21MITURINMAE", LEARN, 1, "HeartPieceWoodFallChest", learn="LEARN_CHEST_COLLECTIBLE", **box_hp(0x01))
hp("Twin Islands underwater chest", "After Snowhead Temple, dive as Zora in the Twin Islands spring water to find the chest.",
   "SCENE_17SETUGEN2", LEARN, 1, "HeartPieceTwinIslandsChest", learn="LEARN_CHEST_COLLECTIBLE", **box_hp(0x06))
hp("Oceanside Spider House chest", "A chest inside the Oceanside Spider House.",
   "SCENE_KINDAN2", LEARN, 1, "HeartPieceOceanSpiderHouse", learn="LEARN_CHEST_COLLECTIBLE", **box_hp(0x00))
hp("Beneath the Graveyard (Iron Knuckle)", "On Night 2 under Ikana Graveyard, defeat the Iron Knuckle and open the chest.",
   "SCENE_HAKASHITA", LEARN, 1, "HeartPieceKnuckle", learn="LEARN_CHEST_COLLECTIBLE", **box_hp(0x00))
hp("Secret Shrine", "In the Secret Shrine at Ikana Canyon (light the sun block with Light Arrows), beat all four mini-bosses and open the final chest.",
   "SCENE_RANDOM", LEARN, 1, "ChestSecretShrineHeartPiece", learn="LEARN_CHEST_COLLECTIBLE", **box_hp(0x0A))

# ---------------------------------------------------------------------------------------------------------------
# Songs (10). Quest items are permanent.
# ---------------------------------------------------------------------------------------------------------------
S = "LOC_SONG"
add(L("Song of Time", "Night 3 on the Clock Tower rooftop: knock the Ocarina out of Skull Kid's hand (Deku bubble) and recall the Song of Time.",
      S, "SCENE_OKUJOU", quest("SONG_TIME"), 1, "SongTime", actor="ACTOR_DM_STK"))
add(L("Song of Healing", "The Happy Mask Salesman teaches it inside the Clock Tower once you have your ocarina back.",
      S, "SCENE_INSIDETOWER", quest("SONG_HEALING"), 1, "SongHealing", actor="ACTOR_EN_OSN",
      req=[["CAP_SONG_TIME"]], req_why="MMR treats it as a starting song; in the unmodified game it follows the Song of Time."))
add(L("Epona's Song", "Day 1 at Romani Ranch (after blowing up the boulder on Milk Road with a Powder Keg), pass Romani's balloon archery lesson.",
      S, "SCENE_F01", quest("SONG_EPONA"), 1, "SongEpona", actor="ACTOR_EN_MA4"))
add(L("Song of Soaring", "Read the music stone tablet in the Southern Swamp (reached as Deku Link).",
      S, "SCENE_20SICHITAI", quest("SONG_SOARING"), 1, "SongSoaring"))
add(L("Song of Storms", "Wear the Captain's Hat at night in Ikana Graveyard so the Stalchildren open the first night's grave; Flat's ghost teaches the song at its end.",
      S, "SCENE_HAKASHITA", quest("SONG_STORMS"), 1, "SongStorms"))
add(L("Sonata of Awakening", "As Deku Link, reach the monkey tied up in the Deku King's chamber; he teaches you the Sonata.",
      S, "SCENE_DEKU_KING", quest("SONG_SONATA"), 1, "SongSonata", actor="ACTOR_EN_MNK"))
add(L("Goron Lullaby", "As Goron, learn the intro from the frozen Goron Elder (thaw him first), then play it to his crying son in the Goron Shrine.",
      S, "SCENE_16GORON_HOUSE", quest("SONG_LULLABY"), 1, "SongLullaby", actor="ACTOR_EN_GK"))
add(L("New Wave Bossa Nova", "Return all seven Zora eggs to the Marine Research Lab tank, then play your guitar as Zora.",
      S, "SCENE_LABO", quest("SONG_BOSSA_NOVA"), 1, "SongNewWaveBossaNova"))
add(L("Elegy of Emptiness", "Defeat Igos du Ikana in the Ancient Castle of Ikana throne room.",
      S, "SCENE_IKNINSIDE", quest("SONG_ELEGY"), 1, "SongElegy"))
add(L("Oath to Order", "Defeat the first temple boss; the Giants teach it to you in their chamber.",
      S, "SCENE_KYOJINNOMA", quest("SONG_OATH"), 1, "SongOath"))

# ---------------------------------------------------------------------------------------------------------------
# Major items
# ---------------------------------------------------------------------------------------------------------------
I = "LOC_MAJOR_ITEM"
add(L("Ocarina of Time", "Night 3 on the Clock Tower rooftop: hit Skull Kid with a Deku bubble to drop the Ocarina.",
      I, "SCENE_OKUJOU", slot("OCARINA"), 1, "ItemOcarina", actor="ACTOR_DM_STK"))
add(L("Hero's Bow", "Woodfall Temple: defeat the Dinolfos miniboss and open the chest.",
      I, "SCENE_MITURIN", slot("BOW"), 1, "ItemBow", **box_flag(0x1B)))
add(L("Fire Arrow", "Snowhead Temple: defeat the Wizzrobe miniboss and open the chest.",
      I, "SCENE_HAKUGIN", slot("ARROW_FIRE"), 1, "ItemFireArrow", **box_flag(0x1B)))
add(L("Ice Arrow", "Great Bay Temple: defeat the Wart miniboss and open the chest.",
      I, "SCENE_SEA", slot("ARROW_ICE"), 1, "ItemIceArrow", **box_flag(0x1B)))
add(L("Light Arrow", "Stone Tower Temple: defeat the Garo Master and open the chest.",
      I, "SCENE_INISIE_N", slot("ARROW_LIGHT"), 1, "ItemLightArrow", **box_flag(0x1B)))
add(L("Hookshot", "Inside the Pirates' Fortress, defeat the guard in the room with the Hookshot chest (sneak in with the Stone Mask or swim in as Zora).",
      I, "SCENE_PIRATE", slot("HOOKSHOT"), 1, "ItemHookshot", **box_flag(0x02)))
add(L("Lens of Truth", "Open the chest in the Lone Peak Shrine, a grotto reached from winter Goron Village.",
      I, "SCENE_KAKUSIANA", slot("LENS_OF_TRUTH"), 1, "ItemLens", **box_flag(0x01)))
add(L("Pictograph Box", "After rescuing Koume in the Woods of Mystery (bring her a red potion), Koume gives it at the Tourist Information in the Southern Swamp.",
      I, "SCENE_MAP_SHOP", slot("PICTOGRAPH_BOX"), 1, "ItemPictobox", actor="ACTOR_EN_DNH"))
add(L("Powder Keg", "As Goron Link, take Medigoron's test in Goron Village: carry a Powder Keg to blow up the boulder blocking the Goron Racetrack.",
      I, "SCENE_11GORONNOSATO", slot("POWDER_KEG"), 1, "ItemPowderKeg"))
add(L("Bombers' Notebook", "As human, catch all five Bombers in Clock Town (hide and seek); the leader in North Clock Town gives the notebook.",
      I, "SCENE_BACKTOWN", quest("BOMBERS_NOTEBOOK"), 1, "ItemNotebook", actor="ACTOR_EN_BOM_BOWL_MAN"))
add(L("Moon's Tear", "Look at the Moon through the Astral Observatory telescope to see the Moon's Tear fall, then pick it up in Termina Field. Lost on a Song of Time reset.",
      I, "SCENE_00KEIKOKU", wer("74_40"), 0, "TradeItemMoonTear", actor="ACTOR_OBJ_MOON_STONE"))
add(L("Land Title Deed", "Trade the Moon's Tear to the business scrub in South Clock Town.",
      I, "SCENE_CLOCKTOWER", wer("RECEIVED_LAND_TITLE_DEED"), 0, "TradeItemLandDeed", actor="ACTOR_EN_SELLNUTS"))
add(L("Swamp Title Deed", "Trade the Land Title Deed to the business scrub in the Southern Swamp.",
      I, "SCENE_20SICHITAI", custom("CUSTOM_DEED_SWAMP"), 0, "TradeItemSwampDeed", actor="ACTOR_EN_AKINDONUTS"))
add(L("Mountain Title Deed", "As Goron Link, trade the Swamp Title Deed to the business scrub in Goron Village.",
      I, "SCENE_11GORONNOSATO", custom("CUSTOM_DEED_MOUNTAIN"), 0, "TradeItemMountainDeed", actor="ACTOR_EN_AKINDONUTS"))
add(L("Ocean Title Deed", "As Zora Link, trade the Mountain Title Deed to the business scrub in Zora Hall.",
      I, "SCENE_BANDROOM", custom("CUSTOM_DEED_OCEAN"), 0, "TradeItemOceanDeed", actor="ACTOR_EN_AKINDONUTS"))
add(L("Room Key", "Day 1 afternoon (13:00-20:00), as human, tell Anju at the Stock Pot Inn front desk that you have a reservation (under the name Goron).",
      I, "SCENE_YADOYA", wer("RECEIVED_ROOM_KEY"), 0, "TradeItemRoomKey", actor="ACTOR_EN_AN"))
add(L("Letter to Kafei", "Wear Kafei's Mask and talk to Anju at the Inn (Day 1 afternoon), then meet her at 23:30 in the Inn's kitchen; she gives you the letter.",
      I, "SCENE_YADOYA", custom("CUSTOM_LETTER_TO_KAFEI"), 0, "TradeItemKafeiLetter", actor="ACTOR_EN_AN"))
add(L("Pendant of Memories", "Post the Letter to Kafei, then on Day 2 afternoon ring the bell at the Laundry Pool's Curiosity Shop back door and talk to Kafei.",
      I, "SCENE_AYASHIISHOP", custom("CUSTOM_PENDANT"), 0, "TradeItemPendant", actor="ACTOR_EN_TEST3"))

# Great Fairy rewards
add(L("Magic Power", "Bring the Clock Town stray fairy to the Great Fairy's fountain in North Clock Town (as Deku Link on the first cycle).",
      I, "SCENE_YOUSEI_IZUMI", custom("CUSTOM_MAGIC"), 1, "FairyMagic", actor="ACTOR_BG_DY_YOSEIZO"))
add(L("Great Spin Attack", "Return all 15 Woodfall Temple stray fairies to the Great Fairy near Woodfall.",
      I, "SCENE_YOUSEI_IZUMI", wer("RECEIVED_GREAT_SPIN_ATTACK"), 1, ["CollectibleStrayFairyWoodfall%d" % n for n in range(1, 16)],
      actor="ACTOR_BG_DY_YOSEIZO"))
add(L("Extended Magic Power", "Return all 15 Snowhead Temple stray fairies to the Great Fairy in the Snowhead area.",
      I, "SCENE_YOUSEI_IZUMI", custom("CUSTOM_DOUBLE_MAGIC"), 1, "FairyDoubleMagic", actor="ACTOR_BG_DY_YOSEIZO",
      req=[["CAP_FIRE_ARROW", "CAP_LENS", "CAP_LULLABY", "CAP_BOW", "CAP_MASK_GREAT_FAIRY", "CAP_MAGIC"]],
      req_why="MMR's only path needs 8 caps (adds Goron and Song of Time). Goron is implied by the Goron Lullaby (only Goron Link can play it) and the Song of Time by anything outside Clock Town."))
add(L("Double Defense", "Return all 15 Great Bay Temple stray fairies to the Great Fairy at Zora Cape.",
      I, "SCENE_YOUSEI_IZUMI", custom("CUSTOM_DOUBLE_DEFENSE"), 1, "FairyDoubleDefense", actor="ACTOR_BG_DY_YOSEIZO"))
add(L("Great Fairy's Sword", "Return all 15 Stone Tower Temple stray fairies to the Great Fairy in Ikana Canyon.",
      I, "SCENE_YOUSEI_IZUMI", slot("SWORD_GREAT_FAIRY"), 1, "ItemFairySword", actor="ACTOR_BG_DY_YOSEIZO"))

# ---------------------------------------------------------------------------------------------------------------
# Upgrades
# ---------------------------------------------------------------------------------------------------------------
U = "LOC_UPGRADE"
add(L("Razor Sword", "Bring 100 rupees to the Mountain Smithy (after Snowhead is cleared or the forge is thawed with hot spring water) and collect the sword the next day. Lost on a Song of Time reset.",
      U, "SCENE_KAJIYA", custom("CUSTOM_SWORD_RAZOR"), 0, "UpgradeRazorSword", actor="ACTOR_EN_KGY"))
add(L("Gilded Sword", "Give the Mountain Smithy the Razor Sword and a bottle of Gold Dust (Goron race prize) in the same cycle.",
      U, "SCENE_KAJIYA", custom("CUSTOM_SWORD_GILDED"), 1, "UpgradeGildedSword", actor="ACTOR_EN_KGY"))
add(L("Mirror Shield", "Beneath the Well (Ikana Canyon), wear the Gibdo Mask and trade items with the Gibdos to reach the chest at the end.",
      U, "SCENE_REDEAD", custom("CUSTOM_SHIELD_MIRROR"), 1, "UpgradeMirrorShield", **box_flag(0x1B)))
add(L("Adult Wallet", "Deposit 200 rupees in total at the West Clock Town bank.",
      U, "SCENE_ICHIBA", wer("RECEIVED_BANK_WALLET_UPGRADE"), 1, "UpgradeAdultWallet", actor="ACTOR_EN_GINKO_MAN"))
add(L("Giant Wallet", "Destroy all 30 Gold Skulltulas in the Oceanside Spider House and talk to the man there on Day 1 (other days give rupees).",
      U, "SCENE_KINDAN2", wer("RECEIVED_OCEANSIDE_WALLET_UPGRADE"), 1, "UpgradeGiantWallet", actor="ACTOR_EN_STH"))
add(L("Quiver (40 arrows)", "Score 40 or more in the East Clock Town shooting gallery.",
      U, "SCENE_SYATEKI_MIZU", wer("RECEIVED_TOWN_SHOOTING_GALLERY_QUIVER_UPGRADE"), 1, "UpgradeBigQuiver", actor="ACTOR_EN_SYATEKI_MAN"))
add(L("Quiver (50 arrows)", "Score 2000 or more in the Swamp Shooting Gallery.",
      U, "SCENE_SYATEKI_MORI", wer("RECEIVED_SWAMP_SHOOTING_GALLERY_QUIVER_UPGRADE"), 1, "UpgradeBiggestQuiver", actor="ACTOR_EN_SYATEKI_MAN"))
add(L("Bomb Bag", "Buy it in the West Clock Town Bomb Shop (as human).",
      U, "SCENE_BOMYA", custom("CUSTOM_BOMB_BAG_20"), 1, "ItemBombBag"))
add(L("Big Bomb Bag (30)", "Save the Bomb Shop lady from Sakon on Night 1; the Bomb Shop then sells the big bomb bag (or buy it in the Curiosity Shop on Night 3).",
      U, "SCENE_BOMYA", custom("CUSTOM_BOMB_BAG_30"), 1, "UpgradeBigBombBag"))
add(L("Biggest Bomb Bag (40)", "As Goron Link, buy it from the business scrub in Goron Village (it can also be bought from the swamp scrub as Goron).",
      U, "SCENE_11GORONNOSATO", custom("CUSTOM_BOMB_BAG_40"), 1, "UpgradeBiggestBombBag", actor="ACTOR_EN_AKINDONUTS"))

# ---------------------------------------------------------------------------------------------------------------
# Bottles (6)
# ---------------------------------------------------------------------------------------------------------------
B = "LOC_BOTTLE"
add(L("Bottle: Kotake (Red Potion)", "Find Koume hurt in the Woods of Mystery and tell Kotake; she gives a bottle of Red Potion (in the woods, or at the Potion Shop).",
      B, "SCENE_26SARUNOMORI", wer("RECEIVED_KOTAKE_BOTTLE"), 1, "ItemBottleWitch", actor="ACTOR_EN_TRT2"))
add(L("Bottle: Romani Ranch aliens (Milk)", "Night 1 at Romani Ranch, defend the barn from the aliens with the bow from 2:30 until dawn; Romani gives a bottle of milk.",
      B, "SCENE_F01", wer("RECEIVED_ALIENS_BOTTLE"), 1, "ItemBottleAliens", actor="ACTOR_EN_MA4"))
add(L("Bottle: Goron race (Gold Dust)", "After Snowhead is cleared, win the Goron race at the Goron Racetrack.",
      B, "SCENE_GORONRACE", wer("RECEIVED_GORON_RACE_BOTTLE"), 1, "ItemBottleGoronRace", actor="ACTOR_EN_GK"))
add(L("Bottle: Beaver race", "As Zora, beat the younger beaver's ring race at the Waterfall Rapids.",
      B, "SCENE_35TAKI", wer("RECEIVED_BEAVER_RACE_BOTTLE"), 1, "ItemBottleBeavers", actor="ACTOR_EN_AZ"))
add(L("Bottle: Dampe (Big Poe)", "On Night 3 in Dampe's house at Ikana Graveyard, guide Dampe's digging to free the Big Poe, defeat it, and open the chest.",
      B, "SCENE_DANPEI2TEST", LEARN, 1, "ItemBottleDampe", learn="LEARN_CHEST_COLLECTIBLE",
      actor="ACTOR_EN_BOX", pmask="0x0FFF", pval="(GI_BOTTLE << 5) | 0x00"))
add(L("Bottle: Madame Aroma (Chateau Romani)", "Night 3 in the Milk Bar, give Madame Aroma the Letter to Mama (Kafei's Express Mail).",
      B, "SCENE_MILK_BAR", wer("57_08"), 1, "ItemBottleMadameAroma", actor="ACTOR_EN_AL"))

# ---------------------------------------------------------------------------------------------------------------
# Stray fairies and Gold Skulltulas (summaries). inventory.strayFairies[] and skullTokenCount reset each cycle.
# ---------------------------------------------------------------------------------------------------------------
F = "LOC_STRAY_FAIRY"
SNOWHEAD_FAIRY_REQ = dict(
    req=[["CAP_FIRE_ARROW", "CAP_LENS", "CAP_LULLABY", "CAP_BOW", "CAP_MASK_GREAT_FAIRY", "CAP_MAGIC"]],
    req_why="Same as Extended Magic Power (MMR FairyDoubleMagic needs all 15 fairies; its smallest path is these caps plus Goron and Song of Time, both implied).")
add(L("Stray Fairy: Clock Town", "It floats in the Laundry Pool (or East Clock Town, depending on the time); catch it and take it to the Great Fairy's fountain in North Clock Town.",
      F, "SCENE_ALLEY", wer("08_80"), 0, "CollectibleStrayFairyClockTown", actor="ACTOR_EN_ELFORG"))
for idx, (nm, sc, mid) in enumerate((("Woodfall Temple", "SCENE_MITURIN", "Woodfall"), ("Snowhead Temple", "SCENE_HAKUGIN", "Snowhead"),
                                      ("Great Bay Temple", "SCENE_SEA", "GreatBay"), ("Stone Tower Temple", "SCENE_INISIE_N", "StoneTower"))):
    add(L("Stray Fairies: %s (15)" % nm, "Collect all 15 stray fairies of %s in one cycle (chests, bubbles, pots); the Great Fairy's Mask shows where they are. The count resets with the Song of Time." % nm,
          F, sc, ("CHECK_STRAY_FAIRY", str(idx)), 0, ["CollectibleStrayFairy%s%d" % (mid, n) for n in range(1, 16)], count=15,
          **(SNOWHEAD_FAIRY_REQ if mid == "Snowhead" else {})))

G = "LOC_GOLD_SKULLTULA"
add(L("Swamp Spider House: 30 Gold Skulltulas", "Destroy all 30 Gold Skulltulas in the Swamp Spider House in one cycle (Deku flowers, beehives, pots); reward: Mask of Truth.",
      G, "SCENE_KINSTA1", ("CHECK_SKULL_COUNT", "0"), 0, ["CollectibleSwampSpiderToken%d" % n for n in range(1, 31)], count=30))
add(L("Oceanside Spider House: 30 Gold Skulltulas", "Destroy all 30 Gold Skulltulas in the Oceanside Spider House in one cycle (Captain's Hat for the skull code); reward on Day 1: Giant Wallet.",
      G, "SCENE_KINDAN2", ("CHECK_SKULL_COUNT", "1"), 0, ["CollectibleOceanSpiderToken%d" % n for n in range(1, 31)], count=30))

# ---------------------------------------------------------------------------------------------------------------
# Quests. Steps: title, detail, scene, actor, pmask, pval, check (type, flag), mmr / req (like locations).
# ---------------------------------------------------------------------------------------------------------------
def Q(title, detail, scene, check, actor=None, mmr=None, req=None, pmask="0", pval="0", req_why=None):
    return dict(title=title, detail=detail, scene=scene, check=check, actor=actor, mmr=mmr, req=req, pmask=pmask, pval=pval,
                req_why=req_why)

# Bombers' Notebook events (z_message.c Message_BombersNotebookQueueEvent): MET_* events are recorded only while the
# player has the notebook, other events always. All of them survive the Song of Time (sPersistentCycleWeekEventRegs),
# so side-quest steps that use them read as "done at least once", like the notebook itself.
NB = "BOMBERS_NOTEBOOK_EVENT_"

V = "Vanilla walkthrough order (speedrun.com glitchless beginner route, StrategyWiki, Zelda Dungeon); the randomizer logic assumes shortcuts a first playthrough does not have."

QUESTS = []
QUESTS.append(("Main quest", [
    Q("Catch the Clock Town fairy", "As Deku Link, catch the stray fairy in the Laundry Pool and take it to the Great Fairy in North Clock Town for magic.",
      "SCENE_YOUSEI_IZUMI", custom("CUSTOM_MAGIC"), "ACTOR_BG_DY_YOSEIZO", "FairyMagic"),
    Q("Learn the Bombers' secret code", "Catch the Bombers kid in North Clock Town (Deku bubble) to learn the code for the Observatory passage.",
      "SCENE_BACKTOWN", wer(NB + "LEARNED_SECRET_CODE"), "ACTOR_EN_BOM_BOWL_MAN"),
    Q("Get your Ocarina back", "Night 3 at midnight, climb the Clock Tower and knock the Ocarina out of Skull Kid's hand with a Deku bubble; play the Song of Time.",
      "SCENE_OKUJOU", quest("SONG_TIME"), "ACTOR_DM_STK", req=[["CAP_MAGIC"]], req_why=V),
    Q("Learn the Song of Healing", "Return to the Happy Mask Salesman inside the Clock Tower to break the Deku curse.",
      "SCENE_INSIDETOWER", quest("SONG_HEALING"), "ACTOR_EN_OSN", req=[["CAP_SONG_TIME"]]),
    Q("Learn the Sonata of Awakening", "In the Southern Swamp, find Koume in the Woods of Mystery, bring her the Red Potion from Kotake (Magic Hags' Potion Shop) and take the boat to the Deku Palace. As Deku Link, sneak through the palace garden and free the monkey in the king's chamber.",
      "SCENE_DEKU_KING", quest("SONG_SONATA"), "ACTOR_EN_MNK", req=[["CAP_DEKU"]], req_why=V),
    Q("Get the Hero's Bow", "Play the Sonata of Awakening on the Woodfall platform to raise the temple; the Hero's Bow is in the chest after the Dinolfos fight.",
      "SCENE_MITURIN", slot("BOW"), None, req=[["CAP_DEKU", "CAP_SONATA"]], req_why=V),
    Q("Clear Woodfall Temple (Odolwa)", "Use the Bow to finish Woodfall Temple and defeat Odolwa.",
      "SCENE_MITURIN_BS", quest("REMAINS_ODOLWA"), None, req=[["CAP_DEKU", "CAP_SONATA", "CAP_BOW"]], req_why=V),
    Q("Learn the Oath to Order", "After the first boss, the Giants teach you the Oath to Order.",
      "SCENE_KYOJINNOMA", quest("SONG_OATH"), None, req=[["CAP_REMAINS_ODOLWA"]], req_why=V),
    Q("Get the Lens of Truth", "Shoot down the icicles on Termina Field's north path with the Bow and go up to Goron Village. The Lens of Truth is in the cave on the ledge near the Goron Village owl statue.",
      "SCENE_11GORONNOSATO", slot("LENS_OF_TRUTH"), None, req=[["CAP_MAGIC"]], req_why=V),
    Q("Get the Goron Mask", "In Mountain Village, use the Lens of Truth to follow Darmani's ghost to the Goron Graveyard and play the Song of Healing.",
      "SCENE_GORON_HAKA", slot("MASK_GORON"), "ACTOR_EN_GG", req=[["CAP_LENS", "CAP_SONG_HEALING"]], req_why=V),
    Q("Learn the Goron Lullaby", "First talk to the Elder's crying son in the Goron Shrine (the Elder teaches nothing until you have). Scoop hot spring water at Darmani's grave, pour it on the frozen Goron Elder (Day 1 near Goron Village, Day 2 Twin Islands ramp, Day 3 Mountain Village owl statue) and talk to him as Goron Link to learn the Lullaby Intro, then play it for the son.",
      "SCENE_16GORON_HOUSE", quest("SONG_LULLABY"), "ACTOR_EN_GK", req=[["CAP_GORON", "CAP_BOTTLE"]], req_why=V),
    Q("Get the Fire Arrows", "Play the Goron Lullaby as Goron Link to put the giant Goron on the Path to Snowhead to sleep, then get the Fire Arrows from Wizzrobe in Snowhead Temple.",
      "SCENE_HAKUGIN", slot("ARROW_FIRE"), None, req=[["CAP_GORON", "CAP_LULLABY"]], req_why=V),
    Q("Clear Snowhead Temple (Goht)", "Melt the ice with Fire Arrows to finish Snowhead Temple and defeat Goht.",
      "SCENE_HAKUGIN_BS", quest("REMAINS_GOHT"), None, req=[["CAP_GORON", "CAP_LULLABY", "CAP_FIRE_ARROW"]], req_why=V),
    Q("Get a Powder Keg", "In Goron Village, melt the ice in front of the Powder Keg Goron's cave with a Fire Arrow, then pass his test as Goron Link.",
      "SCENE_11GORONNOSATO", slot("POWDER_KEG"), None, req=[["CAP_GORON", "CAP_FIRE_ARROW"]], req_why=V),
    Q("Learn Epona's Song", "On Day 1, blow up the boulder on Milk Road with a Powder Keg and pass Romani's lesson at Romani Ranch.",
      "SCENE_F01", quest("SONG_EPONA"), "ACTOR_EN_MA4", req=[["CAP_GORON", "CAP_POWDER_KEG"]], req_why=V),
    Q("Get the Zora Mask", "Jump the fence at Termina Field's west exit on Epona. At Great Bay Coast, push Mikau to the shore and play the Song of Healing.",
      "SCENE_30GYOSON", slot("MASK_ZORA"), "ACTOR_EN_ZOG", req=[["CAP_SONG_EPONA", "CAP_SONG_HEALING"]], req_why=V),
    Q("Get the Hookshot", "Swim as Zora through the Pirates' Fortress sewer, shoot the beehive in the main room to send the guard away and take the Hookshot; recover the Zora eggs there.",
      "SCENE_PIRATE", slot("HOOKSHOT"), "ACTOR_EN_BOX", req=[["CAP_ZORA", "CAP_BOW"]], req_why=V, pmask="0x001F", pval="0x02"),
    Q("Learn the New Wave Bossa Nova", "Bring all seven Zora eggs (four from the Pirates' Fortress, three from Pinnacle Rock with the Seahorse) to the Marine Research Lab and play your guitar as Zora.",
      "SCENE_LABO", quest("SONG_BOSSA_NOVA"), None, req=[["CAP_ZORA", "CAP_HOOKSHOT", "CAP_BOTTLE", "CAP_PICTOGRAPH"]], req_why=V),
    Q("Get the Ice Arrows", "Play the New Wave Bossa Nova for the turtle at Zora Cape, ride to Great Bay Temple and defeat Wart for the Ice Arrows.",
      "SCENE_SEA", slot("ARROW_ICE"), None, req=[["CAP_ZORA", "CAP_BOSSA_NOVA"]], req_why=V),
    Q("Clear Great Bay Temple (Gyorg)", "Use the Ice and Fire Arrows to finish the temple and defeat Gyorg.",
      "SCENE_SEA_BS", quest("REMAINS_GYORG"), None, req=[["CAP_ZORA", "CAP_BOSSA_NOVA", "CAP_ICE_ARROW", "CAP_FIRE_ARROW"]], req_why=V),
    Q("Get the Garo's Mask", "Win the Gorman brothers' horse race on Epona (Gorman Track on Milk Road, Day 1 or 2).",
      "SCENE_KOEPONARACE", slot("MASK_GARO"), "ACTOR_EN_IN", req=[["CAP_SONG_EPONA"]], req_why=V),
    Q("Get the Captain's Hat", "Jump the fence at Termina Field's east exit on Epona. At night in Ikana Graveyard, play the Sonata of Awakening at the big grave, beat Captain Keeta in the race and open his chest.",
      "SCENE_BOTI", slot("MASK_CAPTAIN"), None, req=[["CAP_SONG_EPONA", "CAP_SONATA"]], req_why=V),
    Q("Learn the Song of Storms", "On Night 1, wear the Captain's Hat in Ikana Graveyard so the Stalchildren open the grave; beat the Iron Knuckle below and read Flat's tombstone.",
      "SCENE_HAKASHITA", quest("SONG_STORMS"), None, req=[["CAP_MASK_CAPTAIN"]], req_why=V),
    Q("Get the Gibdo Mask", "Wear Garo's Mask at the cliff on the Road to Ikana and hookshot up the tree into Ikana Canyon. Freeze the Octoroks with Ice Arrows to climb, play the Song of Storms for Sharp in the Spring Water Cave, then heal Pamela's father in the Music Box House.",
      "SCENE_MUSICHOUSE", slot("MASK_GIBDO"), "ACTOR_EN_HGO", req=[["CAP_SONG_STORMS", "CAP_SONG_HEALING", "CAP_ICE_ARROW"]], req_why=V),
    Q("Get the Mirror Shield", "Beneath the Well, wear the Gibdo Mask and give the Gibdos what they ask for, then open the Mirror Shield chest.",
      "SCENE_REDEAD", custom("CUSTOM_SHIELD_MIRROR"), None, req=[["CAP_MASK_GIBDO", "CAP_BOTTLE"]], req_why=V),
    Q("Learn the Elegy of Emptiness", "In the Ancient Castle of Ikana, reflect sunlight with the Mirror Shield onto the sun blocks, burn the curtains with Fire Arrows and defeat Igos du Ikana.",
      "SCENE_IKNINSIDE", quest("SONG_ELEGY"), None, req=[["CAP_MIRROR_SHIELD", "CAP_FIRE_ARROW", "CAP_LENS", "CAP_DEKU"]], req_why=V),
    Q("Get the Light Arrows", "Climb Stone Tower using Elegy statues of your forms, enter the temple and defeat the Garo Master for the Light Arrows.",
      "SCENE_INISIE_N", slot("ARROW_LIGHT"), None, req=[["CAP_ELEGY", "CAP_GORON", "CAP_ZORA", "CAP_DEKU", "CAP_HOOKSHOT"]], req_why=V),
    Q("Clear Stone Tower Temple (Twinmold)", "Shoot the red emblem with a Light Arrow to flip the tower, finish the inverted temple and defeat Twinmold.",
      "SCENE_INISIE_BS", quest("REMAINS_TWINMOLD"), None, req=[["CAP_ELEGY", "CAP_LIGHT_ARROW"]], req_why=V),
    Q("Enter the Moon", "Night 3 at midnight, play the Oath to Order on the Clock Tower rooftop to call the Giants, then enter the Moon.",
      "SCENE_OKUJOU", wer("ENTERED_THE_MOON"), None, req=[["CAP_MOON_ACCESS"]]),
    Q("Defeat Majora's Mask", "Reach the child under the Moon's tree and defeat Majora. (The game does not keep a flag for this.)",
      "SCENE_LAST_BS", ("CHECK_NONE", "0"), None, req=[["CAP_MOON_ACCESS"]]),
]))

QUESTS.append(("Anju and Kafei", [
    Q("Get Kafei's Mask", "Day 1 or 2, talk to Madame Aroma in the Mayor's Residence.", "SCENE_SONCHONOIE", wer(NB + "RECEIVED_KAFEIS_MASK"), "ACTOR_EN_AL", "MaskKafei"),
    Q("Get the Room Key", "Day 1 afternoon (13:00-20:00), tell Anju at the Stock Pot Inn you have a reservation (Goron).", "SCENE_YADOYA", wer(NB + "RECEIVED_ROOM_KEY"), "ACTOR_EN_AN", "TradeItemRoomKey"),
    Q("Promise to meet Anju", "Day 1 afternoon, wear Kafei's Mask and talk to Anju at the Inn; agree to meet her at 23:30 in the kitchen.", "SCENE_YADOYA", wer(NB + "PROMISED_MIDNIGHT_MEETING"), "ACTOR_EN_AN", req=[["CAP_MASK_KAFEI"]]),
    Q("Get the Letter to Kafei", "Night 1 at 23:30, go to the Inn kitchen (use the Room Key or the window) and receive the letter.", "SCENE_YADOYA", wer(NB + "RECEIVED_LETTER_TO_KAFEI"), "ACTOR_EN_AN", "TradeItemKafeiLetter"),
    Q("Post the Letter to Kafei", "Put the letter in any Clock Town postbox before Day 2 noon.", None, wer(NB + "DEPOSITED_LETTER_TO_KAFEI"), "ACTOR_EN_PST", req=[["CAP_LETTER_TO_KAFEI"]]),
    Q("Meet Kafei", "Day 2 afternoon, ring the bell at the Curiosity Shop back door in the Laundry Pool and talk to Kafei.", "SCENE_AYASHIISHOP", wer(NB + "PROMISED_TO_MEET_KAFEI"), "ACTOR_EN_TEST3", "TradeItemPendant"),
    Q("Get the Pendant of Memories", "Kafei gives you the Pendant of Memories in the hideout.", "SCENE_AYASHIISHOP", wer(NB + "RECEIVED_PENDANT_OF_MEMORIES"), "ACTOR_EN_TEST3", "TradeItemPendant"),
    Q("Deliver the pendant to Anju", "Day 2 or Day 3, give the Pendant of Memories to Anju at the Inn.", "SCENE_YADOYA", wer(NB + "DELIVERED_PENDANT_OF_MEMORIES"), "ACTOR_EN_AN", "NotebookDeliverPendant"),
    Q("Help Kafei at Sakon's Hideout", "Day 3 evening, meet Kafei at Sakon's Hideout in Ikana Canyon and help him recover the Sun's Mask.", "SCENE_SECOM", wer(NB + "ESCAPED_SAKONS_HIDEOUT"), None, "NotebookEscapeFromSakonSHideout"),
    Q("Get the Couple's Mask", "Night 3 just before dawn, wait in Anju's room at the Inn for Kafei to arrive.", "SCENE_YADOYA", wer(NB + "RECEIVED_COUPLES_MASK"), "ACTOR_EN_AN", "MaskCouple"),
]))

QUESTS.append(("Romani Ranch", [
    Q("Open the road to the ranch", "Get a Powder Keg from Medigoron in Goron Village and blow up the boulder on Milk Road.", "SCENE_ROMANYMAE", slot("POWDER_KEG"), None, "ItemPowderKeg"),
    Q("Learn Epona's Song", "Day 1, pass Romani's balloon archery lesson at Romani Ranch.", "SCENE_F01", quest("SONG_EPONA"), "ACTOR_EN_MA4", "SongEpona"),
    Q("Promise to help Romani", "Day 1, agree to help Romani fight 'them' at 2:30 that night.", "SCENE_F01", wer(NB + "PROMISED_TO_HELP_WITH_ALIENS"), "ACTOR_EN_MA4", "NotebookPromiseRomani"),
    Q("Defend the ranch from the aliens", "Night 1, 2:30 until dawn: shoot every alien before it reaches the barn.", "SCENE_F01", wer(NB + "DEFENDED_AGAINST_ALIENS"), "ACTOR_EN_INVADEPOH", "NotebookSaveTheCows"),
    Q("Get the milk bottle", "Romani gives you a bottle of Milk after the night's defense.", "SCENE_F01", wer(NB + "RECEIVED_ALIENS_BOTTLE"), "ACTOR_EN_MA4", "ItemBottleAliens"),
    Q("Escort Cremia", "Day 2, 18:00: ride with Cremia's cart to town and protect it from the Gorman brothers.", "SCENE_ROMANYMAE", wer(NB + "ESCORTED_CREMIA"), "ACTOR_EN_MA_YTO", "NotebookProtectMilkDelivery"),
    Q("Get Romani's Mask", "Cremia gives you Romani's Mask after the escort.", "SCENE_ROMANYMAE", wer(NB + "RECEIVED_ROMANIS_MASK"), "ACTOR_EN_MA_YTO", "MaskRomani"),
]))

QUESTS.append(("Kamaro's dance", [
    Q("Find Kamaro", "At night (00:00-06:00), find the ghost dancing on a rock in north Termina Field. Recorded only if you have the Bombers' Notebook.", "SCENE_00KEIKOKU", wer(NB + "MET_KAMARO"), "ACTOR_EN_YB", "NotebookMeetKamaro"),
    Q("Get Kamaro's Mask", "Play the Song of Healing for Kamaro.", "SCENE_00KEIKOKU", wer(NB + "RECEIVED_KAMAROS_MASK"), "ACTOR_EN_YB", "MaskKamaro"),
    Q("Dance for the Rosa Sisters", "At night in West Clock Town, wear Kamaro's Mask and dance for the Rosa Sisters.", "SCENE_ICHIBA", wer(NB + "RECEIVED_ROSA_SISTERS_HP"), "ACTOR_EN_RZ", "HeartPieceNotebookRosa"),
]))

QUESTS.append(("Gorman Troupe", [
    Q("Meet Gorman", "Talk to the troupe leader Gorman (Milk Bar at night or the Mayor's Residence by day). Recorded only if you have the Bombers' Notebook.", None, wer(NB + "MET_GORMAN"), None, "NotebookMeetGorman"),
    Q("Get the Circus Leader's Mask", "Wear Romani's Mask to enter the Milk Bar at night and play the Ballad of the Wind Fish with all four forms.", "SCENE_MILK_BAR", wer(NB + "RECEIVED_CIRCUS_LEADERS_MASK"), "ACTOR_EN_TOTO", "MaskCircusLeader"),
    Q("Meet the Gorman brothers", "Talk to the brothers at Gorman Track on Milk Road. Recorded only if you have the Bombers' Notebook.", "SCENE_KOEPONARACE", wer(NB + "MET_GORMAN_BROTHERS"), "ACTOR_EN_IN", "NotebookMeetGormanBrothers"),
    Q("Get Garo's Mask", "Beat the Gorman brothers' horse race with Epona (Day 1 or 2).", "SCENE_KOEPONARACE", wer(NB + "RECEIVED_GAROS_MASK"), "ACTOR_EN_IN", "MaskGaro"),
]))

QUESTS.append(("Postman", [
    Q("Get the Bunny Hood", "Wear the Bremen Mask at the Romani Ranch Cucco Shack and march the chicks until they grow.", "SCENE_F01C", wer(NB + "RECEIVED_BUNNY_HOOD"), "ACTOR_EN_HS", "MaskBunnyHood"),
    Q("Win the Postman's counting game", "At night in the Post Office, wear the Bunny Hood and stop the count at exactly 10 seconds.", "SCENE_POSTHOUSE", wer(NB + "RECEIVED_POSTMAN_HP"), "ACTOR_EN_PM", "HeartPieceNotebookPostman"),
    Q("Get the Express Mail to Mama", "Day 3 in the Curiosity Shop back room, Kafei's partner gives you the Express Mail for Madame Aroma.", "SCENE_AYASHIISHOP", wer(NB + "RECEIVED_PRIORITY_MAIL"), "ACTOR_EN_FSN", "TradeItemMamaLetter"),
    Q("Give the Express Mail to the Postman", "Night 3, give the Express Mail to the Postman so he can deliver it.", "SCENE_POSTHOUSE", wer(NB + "DELIVERED_PRIORITY_MAIL"), "ACTOR_EN_PM", "NotebookPostmansFreedom"),
    Q("Get the Postman's Hat", "After the delivery he wants to flee; let him go and receive his hat.", "SCENE_POSTHOUSE", wer(NB + "RECEIVED_POSTMANS_HAT"), "ACTOR_EN_PM", "MaskPostmanHat"),
]))

QUESTS.append(("Bomb Shop lady", [
    Q("Stop Sakon", "Night 1 at midnight in North Clock Town, hit Sakon before he steals the bomb bag.", "SCENE_BACKTOWN", wer(NB + "RECEIVED_BLAST_MASK"), "ACTOR_EN_BABA", "MaskBlast",
      req=[["CAP_SWORD"], ["CAP_GORON"]]),
    Q("Buy the All-Night Mask", "Night 3, the Curiosity Shop sells the All-Night Mask for 500 rupees (needs a Giant Wallet).", "SCENE_AYASHIISHOP", wer(NB + "RECEIVED_ALL_NIGHT_MASK"), "ACTOR_EN_FSN", "MaskAllNight"),
    Q("Grandma's stories", "Wear the All-Night Mask at the Stock Pot Inn and listen to both of Anju's grandmother's stories.", "SCENE_YADOYA", wer(NB + "RECEIVED_GRANDMA_LONG_STORY_HP"), "ACTOR_EN_NB", "HeartPieceNotebookGran2"),
]))
