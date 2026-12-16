// Hero's Journal: sub-steps of story steps that need an intermediate item or event first.
//
// A step like "Learn the Goron Lullaby" really is: get hot spring water -> thaw the Elder -> play for his
// son. Which part comes next is read from the live save (bottle contents, quest items, week event flags),
// so the marker and the text always point at the next thing to do.
//
// Sources: zeldaret/mm decomp (z_en_jg.c: the Elder teaches QUEST_SONG_LULLABY_INTRO and stands in the
// Goron Shrine only when EN_JG_IS_IN_GORON_SHRINE (params & 1); z64save.h week event flags; z64item.h bottle
// items) and Zelda Dungeon Wiki (the frozen Elder is near the Goron Village entrance on Day 1, at the Twin
// Islands ramp on Day 2 and by the Mountain Village owl statue on Day 3; hot spring water comes from the
// Goron Graveyard after pushing Darmani's grave and cools down if not used quickly).
#include "data_internal.h"

static bool ss_streq(const char* a, const char* b) {
    while ((*a != '\0') && (*a == *b)) {
        a++;
        b++;
    }
    return *a == *b;
}

static bool ss_has_bottled(u8 item) {
    s32 i;

    for (i = SLOT_BOTTLE_1; i <= SLOT_BOTTLE_6; i++) {
        if (gSaveContext.save.saveInfo.inventory.items[i] == item) {
            return true;
        }
    }
    return false;
}

static bool ss_has_powder_keg(void) {
    return (INV_CONTENT(ITEM_POWDER_KEG) == ITEM_POWDER_KEG) && (AMMO(ITEM_POWDER_KEG) > 0);
}

static void ss_set(GuideSubStep* out, const char* title, const char* detail, s16 sceneId, s16 actorId, s16 pmask,
                   s16 pval) {
    out->title = title;
    out->detail = detail;
    out->sceneId = sceneId;
    out->actorId = actorId;
    out->pmask = pmask;
    out->pval = pval;
}

static bool ss_empty_bottle(GuideSubStep* out, const char* forWhat) {
    if (ss_has_bottled(ITEM_BOTTLE)) {
        return false;
    }
    ss_set(out, "Empty a bottle", forWhat, -1, -1, 0, 0);
    return true;
}

bool guide_step_substep(PlayState* play, const GuideQuestStep* step, GuideSubStep* out) {
    if ((step == NULL) || (step->title == NULL)) {
        return false;
    }

    if (ss_streq(step->title, "Learn the Goron Lullaby")) {
        if (CHECK_QUEST_ITEM(QUEST_SONG_LULLABY_INTRO)) {
            ss_set(out, "Play the Lullaby Intro for the Elder's son",
                   "In the Goron Shrine, play the Lullaby Intro as Goron Link for the crying son; he teaches you "
                   "the full Goron Lullaby.",
                   SCENE_16GORON_HOUSE, ACTOR_EN_GK, 0, 0);
            return true;
        }
        // z_en_jg.c: the Elder only teaches the intro once you have talked to his son this cycle
        // (WEEKEVENTREG_24_80, set by En_Gk when you talk to him); otherwise he just ends the conversation.
        if (!CHECK_WEEKEVENTREG(WEEKEVENTREG_24_80)) {
            ss_set(out, "Talk to the Elder's crying son first",
                   "In the Goron Shrine, talk to the crying Goron baby. The Elder will not teach you anything "
                   "until you have done this (once per cycle).",
                   SCENE_16GORON_HOUSE, ACTOR_EN_GK, 0, 0);
            return true;
        }
        if (ss_has_bottled(ITEM_HOT_SPRING_WATER)) {
            s32 day = gSaveContext.save.day;

            ss_set(out, "Thaw the Goron Elder (before the water cools)",
                   (day >= 3) ? "Pour the hot spring water on the frozen snowball next to the Mountain Village owl "
                                "statue, then talk to him as Goron Link before he freezes again to learn the Lullaby Intro."
                   : (day == 2) ? "Pour the hot spring water on the frozen snowball by the ramp in the Twin Islands, "
                                  "then talk to him as Goron Link before he freezes again to learn the Lullaby Intro."
                                : "Pour the hot spring water on the frozen snowball near the Goron Village entrance "
                                  "(Twin Islands side), then talk to him as Goron Link before he freezes "
                                  "again to learn the Lullaby Intro.",
                   (day >= 3) ? SCENE_10YUKIYAMANOMURA : SCENE_17SETUGEN, ACTOR_EN_JG, 0x0001, 0x0000);
            return true;
        }
        if (ss_empty_bottle(out, "You need an empty bottle for the hot spring water: drink or pour out one bottle "
                                 "(use it from the item screen).")) {
            return true;
        }
        ss_set(out, "Scoop hot spring water",
               "In the Goron Graveyard (Mountain Village), push Darmani's grave as Goron Link; hot spring water "
               "fills the cave. Scoop it with an empty bottle and hurry, it cools down.",
               SCENE_GORON_HAKA, -1, 0, 0);
        return true;
    }

    // ---- getting past the big obstacles on the way (state from the "entered" week event flags) ----
    if (ss_streq(step->title, "Get the Hero's Bow") || ss_streq(step->title, "Clear Woodfall Temple (Odolwa)")) {
        if (!CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_WOODFALL) && !CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_WOODFALL_TEMPLE)) {
            ss_set(out, "Reach Woodfall",
                   "The Southern Swamp water is poisoned. As Deku Link, hop across the lily pads and launch from "
                   "the Deku Flowers to cross it; Woodfall is up the passage at the back of the swamp.",
                   SCENE_21MITURINMAE, -1, 0, 0);
            return true;
        }
        if (!CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_WOODFALL_TEMPLE)) {
            ss_set(out, "Raise Woodfall Temple",
                   "In Woodfall, fly with the Deku Flowers to the Deku platform in front of the ruins, stand on it "
                   "as Deku Link and play the Sonata of Awakening. The temple rises out of the poisoned water.",
                   SCENE_21MITURINMAE, -1, 0, 0);
            return true;
        }
        return false;
    }

    if (ss_streq(step->title, "Get the Fire Arrows") || ss_streq(step->title, "Clear Snowhead Temple (Goht)")) {
        // z_en_dai.c: Biggoron falls asleep when Goron Link plays the Goron Lullaby in his scene
        // (OCARINA_SONG_GORON_LULLABY, PLAYER_FORM_GORON); WEEKEVENTREG_30_01 = asleep this cycle.
        if (!CHECK_WEEKEVENTREG(WEEKEVENTREG_30_01) && !CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_SNOWHEAD_TEMPLE) &&
            !CHECK_WEEKEVENTREG(WEEKEVENTREG_CLEARED_SNOWHEAD_TEMPLE)) {
            ss_set(out, "Stop the blizzard: put Biggoron to sleep",
                   "The blizzard on Snowhead is a giant Goron (Biggoron) blowing at you. As Goron Link, take out "
                   "the Goron drums and play the full Goron Lullaby; you do not need to reach him. He falls asleep, "
                   "the wind stops and you can walk on to the temple.",
                   SCENE_12HAKUGINMAE, ACTOR_EN_DAI, 0, 0);
            return true;
        }
        return false;
    }

    if (ss_streq(step->title, "Get the Hookshot") && !CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_PIRATES_FORTRESS)) {
        ss_set(out, "Get into the Pirates' Fortress",
               "As Zora Link, swim from Great Bay Coast to the Pirates' Fortress and dive into the underwater "
               "tunnel at its base (the sewer). Inside, hit the switches to open the gates and climb out into the "
               "fortress.",
               SCENE_TORIDE, -1, 0, 0);
        return true;
    }

    if (ss_streq(step->title, "Get the Gibdo Mask") && !CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_IKANA_CANYON)) {
        ss_set(out, "Get into Ikana Canyon",
               "On the Road to Ikana, past the graveyard turn-off, stand at the big cliff wearing Garo's Mask; a "
               "Garo appears and a tree to hookshot to. Hookshot up and go on into Ikana Canyon.",
               SCENE_IKANAMAE, -1, 0, 0);
        return true;
    }

    if (ss_streq(step->title, "Get the Light Arrows") && !CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_STONE_TOWER_TEMPLE)) {
        ss_set(out, "Climb Stone Tower",
               "Play the Elegy of Emptiness in each form to leave a statue of that form, and use the statues to "
               "hold down the switches that stack the blocks. Climb to the temple door at the top.",
               SCENE_F40, -1, 0, 0);
        return true;
    }

    if (ss_streq(step->title, "Clear Stone Tower Temple (Twinmold)") &&
        !CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_STONE_TOWER_TEMPLE_INVERTED) &&
        !CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_STONE_TOWER_INVERTED)) {
        ss_set(out, "Turn Stone Tower upside down",
               "Outside the temple entrance at the top of Stone Tower, shoot the red emblem with a Light Arrow. "
               "The whole tower flips; enter the inverted temple from there.",
               SCENE_F40, -1, 0, 0);
        return true;
    }

    if (ss_streq(step->title, "Catch the Clock Town fairy")) {
        if (!CHECK_WEEKEVENTREG(WEEKEVENTREG_08_80)) {
            ss_set(out, "Catch the stray fairy in the Laundry Pool",
                   "The Clock Town stray fairy floats in the Laundry Pool (South Clock Town, down the stairs). "
                   "Catch it by touching it.",
                   SCENE_ALLEY, ACTOR_EN_ELFORG, 0, 0);
            return true;
        }
        return false; // bring it to the Great Fairy in North Clock Town
    }

    if (ss_streq(step->title, "Learn the New Wave Bossa Nova")) {
        if (ss_has_bottled(ITEM_ZORA_EGG)) {
            ss_set(out, "Bring the Zora eggs to the Marine Research Lab",
                   "Swim as Zora into the big tank at the Marine Research Lab (Great Bay Coast) and drop the eggs "
                   "from your bottles. When all seven are there, play your guitar for the babies.",
                   SCENE_LABO, -1, 0, 0);
            return true;
        }
        if (ss_has_bottled(ITEM_SEAHORSE)) {
            ss_set(out, "Let the Seahorse out at Pinnacle Rock",
                   "Swim as Zora to Pinnacle Rock (from Great Bay Coast) and release the Seahorse; follow it, "
                   "defeat the Deep Pythons and bottle the three eggs.",
                   SCENE_SINKAI, -1, 0, 0);
            return true;
        }
        if (ss_empty_bottle(out, "Zora eggs are carried in bottles: drink or pour out a bottle first.")) {
            return true;
        }
        ss_set(out, "Collect the Zora eggs",
               "Four eggs are in the Pirates' Fortress (hookshot to them in the inner rooms, one per bottle; take "
               "each to the lab when your bottles are full). The last three are at Pinnacle Rock: take a pictograph "
               "of a pirate, give it to the fisherman in his hut for a Seahorse, then free it at Pinnacle Rock.",
               SCENE_PIRATE, -1, 0, 0);
        return true;
    }

    if (ss_streq(step->title, "Learn the Sonata of Awakening")) {
        if (CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_DEKU_PALACE)) {
            return false; // the step itself: the monkey in the king's chamber
        }
        if (!CHECK_WEEKEVENTREG(WEEKEVENTREG_SAVED_KOUME)) {
            if (!ss_has_bottled(ITEM_POTION_RED) && !CHECK_WEEKEVENTREG(WEEKEVENTREG_RECEIVED_RED_POTION_FOR_KOUME)) {
                ss_set(out, "Get a Red Potion for Koume",
                       "Koume is hurt in the Woods of Mystery. Tell her sister Kotake in the Magic Hags' Potion Shop "
                       "(Southern Swamp) and she gives you a Red Potion for her.",
                       SCENE_WITCH_SHOP, -1, 0, 0);
                return true;
            }
            if (ss_has_bottled(ITEM_POTION_RED)) {
                ss_set(out, "Give the Red Potion to Koume",
                       "Find Koume in the Woods of Mystery (follow the monkey) and give her the Red Potion.",
                       SCENE_26SARUNOMORI, -1, 0, 0);
                return true;
            }
        }
        ss_set(out, "Take the boat to the Deku Palace",
               "Koume runs the boat tour at the Tourist Information in the Southern Swamp; ride it to the Deku "
               "Palace.",
               SCENE_22DEKUCITY, -1, 0, 0);
        return true;
    }

    if (ss_streq(step->title, "Learn Epona's Song")) {
        if (CHECK_WEEKEVENTREG(WEEKEVENTREG_ENTERED_ROMANI_RANCH)) {
            return false; // the boulder is gone this cycle: go to Romani
        }
        if (ss_has_powder_keg()) {
            ss_set(out, "Blow up the boulder on Milk Road",
                   "As Goron Link, put the Powder Keg next to the big boulder on Milk Road and stand back.",
                   SCENE_ROMANYMAE, -1, 0, 0);
            return true;
        }
        ss_set(out, "Get a Powder Keg",
               CHECK_WEEKEVENTREG(WEEKEVENTREG_HAS_POWDERKEG_PRIVILEGES)
                   ? "Buy a Powder Keg from the Powder Keg Goron in Goron Village (or the Bomb Shop) as Goron Link."
                   : "In Goron Village, pass the Powder Keg Goron's test as Goron Link (melt the ice at his cave with "
                     "a Fire Arrow first if it is still winter).",
               SCENE_11GORONNOSATO, -1, 0, 0);
        return true;
    }

    return false;
}

