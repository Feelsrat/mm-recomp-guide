// Hero's Journal: when time-gated steps and locations can be done.
//
// Sources (zeldaret/mm decomp, CC0): NPC schedule scripts (src/overlays/actors/*/scheduleScripts.schl) and
// message scripts. En_An (Anju): front desk Day 1 13:50-19:50, the Goron claims the reservation at 16:10
// (ANJU_SCH_ATTEND_GORON), midnight kitchen meeting 00:00-06:00 on Night 1. En_Al (Madame Aroma): Mayor's
// Residence Day 1/2 08:00-20:00, Milk Bar Night 3 18:00-06:00. En_Test3 (Kafei): Curiosity Shop back room
// Day 2 16:10-22:10 once the letter is delivered; arrives at the Inn on Night 3 at 04:10. En_Suttari (Sakon):
// waits in North Clock Town Night 1 until 00:20, at Ikana 18:00-19:00 on Day 3 then opens his hideout.
// En_Bjt (toilet hand): 00:00-06:00. Where the decomp was not checked, windows follow the location hints
// (data team: OoTMM / MMR) and are kept permissive.
#include "data_internal.h"

#define NIGHTS_ALL { { T(1, 18, 0), T(2, 6, 0) }, { T(2, 18, 0), T(3, 6, 0) }, { T(3, 18, 0), T_END } }, 3
#define LATE_NIGHTS_ALL { { T(1, 0, 0), T(2, 6, 0) }, { T(2, 0, 0), T(3, 6, 0) }, { T(3, 0, 0), T_END } }, 3
#define NIGHT_3_MIDNIGHT { { T(3, 0, 0), T_END } }, 1
#define NIGHT(n) { { T(n, 18, 0), T((n) + 1, 6, 0) } }, 1
#define DAY_1_ONLY { { T(1, 6, 0), T(1, 18, 0) } }, 1
#define DAYS_1_2 { { T(1, 6, 0), T(1, 18, 0) }, { T(2, 6, 0), T(2, 18, 0) } }, 2
#define AROMA_DAYS { { T(1, 8, 0), T(1, 20, 0) }, { T(2, 8, 0), T(2, 20, 0) } }, 2
#define ROOM_KEY_W { { T(1, 13, 50), T(1, 16, 10) } }, 1
#define ANJU_DESK_D1 { { T(1, 13, 50), T(1, 19, 50) } }, 1
#define KITCHEN_W { { T(1, 0, 0), T(2, 6, 0) } }, 1
#define KAFEI_D2 { { T(2, 16, 10), T(2, 22, 10) } }, 1
#define SAKON_IKANA { { T(3, 18, 0), T(3, 19, 0) } }, 1
#define COUPLE_W { { T(3, 4, 0), T_END } }, 1
#define ALIENS_W { { T(1, 6, 0), T(1, 2, 30) } }, 1
#define CREMIA_W { { T(2, 6, 0), T(2, 18, 0) } }, 1
#define SAKON_N1 { { T(1, 18, 0), T(1, 0, 20) } }, 1
#define CURIOSITY_N3 { { T(3, 22, 0), T(3, 5, 0) } }, 1
#define NIGHTS_1_2 { { T(1, 18, 0), T(2, 6, 0) }, { T(2, 18, 0), T(3, 6, 0) } }, 2
#define DAY_1_FULL { { T(1, 6, 0), T(2, 6, 0) } }, 1

const GuideTimeRule gGuideTimeRules[] = {
    // Main quest
    { "Get your Ocarina back", NIGHT_3_MIDNIGHT, "the Clock Tower opens at midnight on Night 3" },
    { "Ocarina of Time", NIGHT_3_MIDNIGHT, "the Clock Tower opens at midnight on Night 3" },
    { "Song of Time", NIGHT_3_MIDNIGHT, "the Clock Tower opens at midnight on Night 3" },
    { "Enter the Moon", NIGHT_3_MIDNIGHT, "the Clock Tower opens at midnight on Night 3" },
    { "Learn the Song of Storms", NIGHT(1), "the grave to Flat opens on Night 1" },
    { "Song of Storms", NIGHT(1), "the grave to Flat opens on Night 1" },
    // Anju and Kafei
    { "Get Kafei's Mask", AROMA_DAYS, "Madame Aroma is in the Mayor's Residence" },
    { "Kafei's Mask", AROMA_DAYS, "Madame Aroma is in the Mayor's Residence" },
    { "Get the Room Key", ROOM_KEY_W, "a Goron takes the room at 16:10" },
    { "Room Key", ROOM_KEY_W, "a Goron takes the room at 16:10" },
    { "Promise to meet Anju", ANJU_DESK_D1, "Anju is at the front desk" },
    { "Get the Letter to Kafei", KITCHEN_W, "Anju waits in the kitchen from midnight" },
    { "Letter to Kafei", KITCHEN_W, "Anju waits in the kitchen from midnight" },
    { "Meet Kafei", KAFEI_D2, "Kafei is in the back room 16:10-22:10" },
    { "Pendant of Memories", KAFEI_D2, "Kafei is in the back room 16:10-22:10" },
    { "Help Kafei at Sakon's Hideout", SAKON_IKANA, "Sakon opens his hideout at 19:00" },
    { "Get the Couple's Mask", COUPLE_W, "Kafei reaches the Inn at about 04:10" },
    { "Couple's Mask", COUPLE_W, "Kafei reaches the Inn at about 04:10" },
    // Romani Ranch
    { "Learn Epona's Song", DAY_1_ONLY, "Romani's lesson is on Day 1" },
    { "Epona's Song", DAY_1_ONLY, "Romani's lesson is on Day 1" },
    { "Promise to help Romani", DAY_1_ONLY, "Romani asks on Day 1" },
    { "Defend the ranch from the aliens", ALIENS_W, "the aliens come at 02:30 on Night 1" },
    { "Bottle: Romani Ranch aliens (Milk)", ALIENS_W, "the aliens come at 02:30 on Night 1" },
    { "Escort Cremia", CREMIA_W, "Cremia leaves at 18:00 on Day 2" },
    { "Romani's Mask", CREMIA_W, "Cremia leaves at 18:00 on Day 2" },
    // Night people
    { "Find Kamaro", LATE_NIGHTS_ALL, "Kamaro dances after midnight" },
    { "Kamaro's Mask", LATE_NIGHTS_ALL, "Kamaro dances after midnight" },
    { "Dance for the Rosa Sisters", NIGHTS_1_2, "the sisters practise at night" },
    { "Piece of Heart: Rosa Sisters", NIGHTS_1_2, "the sisters practise at night" },
    { "Get the Circus Leader's Mask", NIGHTS_ALL, "the Milk Bar is open at night" },
    { "Get Garo's Mask", DAYS_1_2, "the Gorman Track races run by day" },
    { "Garo's Mask", DAYS_1_2, "the Gorman Track races run by day" },
    { "Win the Postman's counting game", NIGHTS_1_2, "the Postman plays at night" },
    { "Piece of Heart: Postman's counting game", NIGHTS_1_2, "the Postman plays at night" },
    { "Bremen Mask", NIGHTS_1_2, "Guru-Guru plays at night" },
    { "Captain's Hat", NIGHTS_ALL, "Keeta's grave opens at night" },
    { "Piece of Heart: Hand in the toilet", LATE_NIGHTS_ALL, "the hand appears at midnight" },
    { "Piece of Heart: Beneath the Graveyard (Iron Knuckle)", NIGHT(2), "that grave opens on Night 2" },
    { "Bottle: Dampe (Big Poe)", NIGHT(3), "Dampe digs on Night 3" },
    // Postman and Bomb Shop
    { "Give the Express Mail to the Postman", NIGHT(3), "the Postman is on duty on Night 3" },
    { "Postman's Hat", NIGHT(3), "the Postman flees on Night 3" },
    { "Bottle: Madame Aroma (Chateau Romani)", NIGHT(3), "Madame Aroma is in the Milk Bar on Night 3" },
    { "Stop Sakon", SAKON_N1, "Sakon robs the old lady at 00:20" },
    { "Blast Mask", SAKON_N1, "Sakon robs the old lady at 00:20" },
    { "Buy the All-Night Mask", CURIOSITY_N3, "the Curiosity Shop sells it on Night 3" },
    { "All-Night Mask", CURIOSITY_N3, "the Curiosity Shop sells it on Night 3" },
    // Ocean
    { "Giant Wallet", DAY_1_FULL, "the reward is the wallet only on Day 1" },
    { "Oceanside Spider House: 30 Gold Skulltulas", DAY_1_FULL, "the reward is the wallet only on Day 1" },
};
const s32 gGuideTimeRuleCount = ARRAY_COUNT(gGuideTimeRules);
