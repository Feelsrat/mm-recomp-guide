// Hero's Journal: tells the player to wait, play the Song of Double Time, or the Inverted Song of Time,
// from the current day/time (gSaveContext.save.day/time) and the windows in time_rules.c.
//
// Song of Double Time (z_message.c, OCARINA_MODE_PROCESS_DOUBLE_TIME): jumps to 18:00 by day, to the next
// 06:00 by night; refused on Night 3. Inverted Song of Time sets save.timeSpeedOffset to -2 (slow clock);
// playing it again sets 0.
#include "data_internal.h"

static char* ta_str(char* p, char* end, const char* s) {
    while ((s != NULL) && (*s != '\0') && (p < end - 1)) {
        *p++ = *s++;
    }
    *p = '\0';
    return p;
}

static char* ta_2d(char* p, char* end, s32 v) {
    char tmp[3];

    tmp[0] = '0' + (v / 10) % 10;
    tmp[1] = '0' + v % 10;
    tmp[2] = '\0';
    return ta_str(p, end, tmp);
}

// "Day 2 13:50" / "Night 1 00:20" for a cycle minute.
static char* ta_when(char* p, char* end, s32 t) {
    s32 day = t / 1440 + 1;
    s32 mod = (t % 1440 + 360) % 1440;

    if (t >= T_END) {
        return ta_str(p, end, "the end of the cycle");
    }
    p = ta_str(p, end, ((mod >= 360) && (mod < 1080)) ? "Day " : "Night ");
    if (p < end - 2) {
        *p++ = '0' + day;
        *p = '\0';
    }
    p = ta_str(p, end, " ");
    p = ta_2d(p, end, mod / 60);
    p = ta_str(p, end, ":");
    return ta_2d(p, end, mod % 60);
}

static s32 ta_now(void) {
    s32 day = gSaveContext.save.day;
    s32 minutes = (s32)(((u32)(u16)gSaveContext.save.time * 1440) >> 16);

    if (day < 1) {
        day = 1;
    }
    if (day > 3) {
        return T_END;
    }
    return (day - 1) * 1440 + ((minutes + 1440 - 360) % 1440);
}

static bool ta_streq(const char* a, const char* b) {
    while ((*a != '\0') && (*a == *b)) {
        a++;
        b++;
    }
    return *a == *b;
}

const void* guide_time_rule_for(const char* name) {
    s32 i;

    if (name == NULL) {
        return NULL;
    }
    for (i = 0; i < gGuideTimeRuleCount; i++) {
        if (ta_streq(gGuideTimeRules[i].name, name)) {
            return &gGuideTimeRules[i];
        }
    }
    return NULL;
}

// Writes advice for a time-gated step/location. Returns 0 if not time-gated, 1 = right time now,
// 2 = act (wait, Double Time, Inverted Time), 3 = too late this cycle. `shortForm` keeps it to a few words for the HUD.
s32 guide_time_advice(const char* name, char* buf, s32 size, bool shortForm) {
    const GuideTimeRule* r = guide_time_rule_for(name);
    char* p = buf;
    char* end = buf + size;
    s32 now = ta_now();
    bool hasSot = CHECK_QUEST_ITEM(QUEST_SONG_TIME) != 0;
    bool slowed = gSaveContext.save.timeSpeedOffset < 0;
    s32 i;

    buf[0] = '\0';
    if (r == NULL) {
        return 0;
    }
    for (i = 0; i < r->count; i++) {
        if (r->w[i].end > now) {
            break;
        }
    }
    if (i >= r->count) {
        p = ta_str(p, end, shortForm ? "too late: Song of Time" : "Too late this cycle (");
        if (!shortForm) {
            p = ta_str(p, end, r->note);
            p = ta_str(p, end, "). Play the Song of Time and come back from ");
            p = ta_when(p, end, r->w[0].start);
            ta_str(p, end, ".");
        }
        return 3;
    }

    if (now >= r->w[i].start) {
        s32 left = r->w[i].end - now;

        if ((left <= 90) && !slowed && hasSot) {
            p = ta_str(p, end, shortForm ? "hurry: Inverted Time" : "Hurry, this ends at ");
            if (!shortForm) {
                p = ta_when(p, end, r->w[i].end);
                ta_str(p, end, ". Play the Inverted Song of Time to slow the clock.");
            }
            return 2;
        }
        if (shortForm) {
            p = ta_str(p, end, "now, until ");
            ta_when(p, end, r->w[i].end);
        } else {
            p = ta_str(p, end, "Right time now: ");
            p = ta_str(p, end, r->note);
            p = ta_str(p, end, " (until ");
            p = ta_when(p, end, r->w[i].end);
            ta_str(p, end, ").");
        }
        return 1;
    }

    {
        s32 start = r->w[i].start;
        s32 wait = start - now;
        s32 jumps = 0;
        s32 t = now;

        // Each Song of Double Time lands on the next 18:00 (by day) or 06:00 (by night); refused on Night 3.
        while (hasSot && (jumps < 6) && (t < T(3, 18, 0))) {
            s32 mod = t % 1440;
            s32 next = (mod < 720) ? (t - mod + 720) : (t - mod + 1440);

            if (next > start) {
                break;
            }
            t = next;
            jumps++;
        }

        if (jumps > 0) {
            if (shortForm) {
                p = ta_str(p, end, "Double Time");
                if (jumps > 1) {
                    p = ta_str(p, end, " x");
                    *p++ = '0' + jumps;
                    *p = '\0';
                }
                p = ta_str(p, end, ", from ");
                ta_when(p, end, start);
            } else {
                p = ta_str(p, end, "Too early: ");
                p = ta_str(p, end, r->note);
                p = ta_str(p, end, ". Play the Song of Double Time");
                if (jumps > 1) {
                    p = ta_str(p, end, " ");
                    *p++ = '0' + jumps;
                    *p = '\0';
                    p = ta_str(p, end, " times");
                }
                p = ta_str(p, end, " to skip to ");
                p = ta_when(p, end, t);
                if (t < start) {
                    p = ta_str(p, end, ", then wait until ");
                    p = ta_when(p, end, start);
                }
                ta_str(p, end, ".");
            }
            return 2;
        }
        if (shortForm) {
            p = ta_str(p, end, "wait until ");
            ta_when(p, end, start);
        } else {
            p = ta_str(p, end, "Too early: ");
            p = ta_str(p, end, r->note);
            p = ta_str(p, end, ". Wait until ");
            p = ta_when(p, end, start);
            if (slowed && (wait > 60)) {
                ta_str(p, end, ". Play the Inverted Song of Time again to put the clock back to normal speed.");
            } else {
                ta_str(p, end, ".");
            }
        }
        if (slowed && (wait > 60) && shortForm) {
            ta_str(p, end, ", undo Inverted");
        }
        return 2;
    }
}
